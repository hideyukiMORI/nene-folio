#include "persistence_adapter.h"
#include "request_file.h"
#include "shell_reveal.h"

#include "bookmark_list.h"
#include "category_contents.h"
#include "category_ledger.h"
#include "data_lock.h"
#include "file_bytes.h"
#include "file_times.h"
#include "folio_settings.h"
#include "json_writer.h"
#include "name_list.h"
#include "note_history.h"
#include "note_ledger.h"
#include "note_store_request.h"
#include "note_store_validation.h"
#include "note_text.h"
#include "recycle_item.h"
#include "recycle_readiness.h"
#include "rename_guards.h"
#include "rename_journal.h"
#include "rename_paths.h"
#include "rename_plan.h"
#include "storage_native_path.h"
#include "utf16_text.h"
#include "utf8_text.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

/* パスの上限（UTF-16 単位・終端込み）。超える場所に置かれた実行ファイルは読めないとして扱う。 */
constexpr size_t path_capacity = storage_native_capacity;

struct persistence_adapter
{
    wchar_t root[path_capacity]; /* 起動時に明示されたroot。終端付き */
    size_t root_length;
    /* data/.nenefolio.lock を共有なしで開いた寿命中のハンドル（ADR 0022 の決定 3）。
     * 取れなかった（読み取り専用・アクセス拒否）ときは nullptr のままで、書込だけが失敗する。 */
    struct data_lock *_Nullable lock;
};

/* 改名の復旧記録（ADR 0022 の決定 5）。`.` 始まりなのでカテゴリの走査には出ない。 */
static const wchar_t journal_leaf[] = L".rename.json";
/* 設定（ADR 0025 の決定 1）。data/ の直下で、無ければ既定値で始める。 */
static const wchar_t settings_leaf[] = L"settings.json";
static const wchar_t bookmarks_leaf[] = L"bookmarks.json";
static const wchar_t note_extension[] = L".md";
constexpr size_t note_extension_length = 3;
/* 履歴の置き場所（ADR 0012 の決定 1）。`.` で始まるのでカテゴリの走査には出ない（決定 4）。 */
static const wchar_t history_folder[] = L".history";
constexpr size_t history_folder_length = 8;
/* 版の葉は `\<番号>.md` の 5 単位（終端を除く）。番号が 1 桁で足りることを言語で確かめる。 */
constexpr size_t history_leaf_length = 5;
/* 書き切ってから 1.md へ改名する控えの葉 `\1.md.tmp`（9 単位・ADR 0012 の決定 3）。 */
constexpr size_t history_pending_length = 9;
static_assert(note_history_depth >= 1 && note_history_depth <= 9,
              "ADR 0012: the history depth must fit one digit");

/* すべての走査・保存・履歴が共有するrootだけを長い絶対パスへ揃える（ADR0020）。 */
static enum persistence_adapter_outcome acquire_lock(struct persistence_adapter *_Nonnull adapter);
static bool writable_data(struct persistence_adapter *_Nonnull adapter);

enum persistence_adapter_outcome
persistence_adapter_create(const struct storage_path *_Nonnull root,
                           struct persistence_adapter *_Nullable *_Nonnull out)
{
    struct persistence_adapter *_Nullable adapter = calloc(1, sizeof *adapter);
    if (adapter == nullptr)
    {
        return PERSISTENCE_ADAPTER_OUT_OF_MEMORY;
    }
    if (!storage_native_path_fill(root, adapter->root, &adapter->root_length))
    {
        free(adapter);
        return PERSISTENCE_ADAPTER_INVALID_PATH;
    }
    enum persistence_adapter_outcome locked = acquire_lock(adapter);
    if (locked != PERSISTENCE_ADAPTER_CREATED)
    {
        free(adapter);
        return locked;
    }
    *out = adapter;
    return PERSISTENCE_ADAPTER_CREATED;
}

/* 終端付きの UTF-16 を out の position から写す。収まらなければ false。 */
static bool append_units(wchar_t *_Nonnull out, size_t *_Nonnull position,
                         const wchar_t *_Nonnull units, size_t count)
{
    if (*position + count + 1 > path_capacity)
    {
        return false;
    }
    memcpy(out + *position, units, count * sizeof *units);
    *position += count;
    out[*position] = L'\0';
    return true;
}

/* 終端付きの UTF-16 の長さ（組み立てた道の上限まで）。 */
static size_t wide_length(const wchar_t *_Nonnull units)
{
    size_t length = 0;
    while (length < path_capacity && units[length] != L'\0')
    {
        length += 1;
    }
    return length;
}

/* ドライブ直下を選んだ場合も、既存の相対配置へ余分な区切りを足さない（ADR0077）。 */
static bool append_separator(wchar_t *_Nonnull out, size_t *_Nonnull position)
{
    return (*position > 0 && out[*position - 1] == L'\\') || append_units(out, position, L"\\", 1);
}

/* UTF-8 の名前を `\<名前>` として out の position から書き足す（C-014 の変換の境界）。 */
static bool append_utf8_name(wchar_t *_Nonnull out, size_t *_Nonnull position,
                             const char *_Nonnull name)
{
    struct utf16_text *_Nullable units = nullptr;
    if (utf16_text_create(name, strlen(name), &units) != UTF16_TEXT_CONVERTED)
    {
        return false;
    }
    bool fits = append_separator(out, position) &&
                append_units(out, position, utf16_text_units(units), utf16_text_length(units));
    utf16_text_destroy(units);
    return fits;
}

/* root[\category][\leaf] を out（path_capacity 単位）へ組み立てる。 */
static bool compose(const struct persistence_adapter *_Nonnull adapter,
                    const char *_Nullable category, const wchar_t *_Nullable leaf,
                    wchar_t *_Nonnull out)
{
    size_t position = 0;
    bool fits = append_units(out, &position, adapter->root, adapter->root_length);
    if (fits && category != nullptr)
    {
        fits = append_utf8_name(out, &position, category);
    }
    if (fits && leaf != nullptr)
    {
        size_t leaf_length = wide_length(leaf);
        fits = append_separator(out, &position) && append_units(out, &position, leaf, leaf_length);
    }
    return fits;
}

static enum persistence_outcome translate_names(enum name_list_outcome outcome)
{
    switch (outcome)
    {
    case NAME_LIST_ACCEPTED:
        return PERSISTENCE_LOADED;
    case NAME_LIST_DUPLICATE:
    case NAME_LIST_INVALID_NAME:
        return PERSISTENCE_MALFORMED;
    case NAME_LIST_OUT_OF_MEMORY:
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    return PERSISTENCE_MALFORMED;
}

static size_t name_length(const wchar_t *_Nonnull name)
{
    size_t length = 0;
    while (length < MAX_PATH && name[length] != L'\0')
    {
        length += 1;
    }
    return length;
}

static bool ends_with_note_extension(const wchar_t *_Nonnull name, size_t length)
{
    if (length <= note_extension_length)
    {
        return false;
    }
    for (size_t index = 0; index < note_extension_length; ++index)
    {
        wchar_t unit = name[length - note_extension_length + index];
        wchar_t lowered = (unit >= L'A' && unit <= L'Z') ? (wchar_t)(unit + 32) : unit;
        if (lowered != note_extension[index])
        {
            return false;
        }
    }
    return true;
}

/* 走査で見つけた 1 件を名前として受け入れるか判定し、受け入れるなら list へ足す。 */
static enum persistence_outcome accept_entry(const WIN32_FIND_DATAW *_Nonnull entry,
                                             bool directories, struct name_list *_Nonnull list)
{
    bool is_directory = (entry->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    size_t length = name_length(entry->cFileName);
    /* `.` で始まるディレクトリはカテゴリにしない（ADR 0012 の決定 4）。`.` / `..` のほか
     * `.history` や `.git` もここで落ちる。ファイル（ノート）の規則は変えない。 */
    if (is_directory != directories || (is_directory && entry->cFileName[0] == L'.'))
    {
        return PERSISTENCE_LOADED;
    }
    if (!directories)
    {
        if (!ends_with_note_extension(entry->cFileName, length))
        {
            return PERSISTENCE_LOADED;
        }
        length -= note_extension_length;
    }
    struct utf8_text *_Nullable name = nullptr;
    if (utf8_text_create(entry->cFileName, length, &name) != UTF8_TEXT_CONVERTED)
    {
        return PERSISTENCE_MALFORMED;
    }
    enum persistence_outcome outcome =
        translate_names(name_list_append(list, utf8_text_bytes(name), utf8_text_length(name)));
    utf8_text_destroy(name);
    return outcome;
}

/* FindFirstFileExW が失敗したときの意味。
 * data/ やカテゴリが無いことと、一致が無いことを区別する。 */
static enum persistence_outcome first_entry_outcome(void)
{
    DWORD error = GetLastError();
    if (error == ERROR_PATH_NOT_FOUND)
    {
        return PERSISTENCE_ABSENT;
    }
    return error == ERROR_FILE_NOT_FOUND ? PERSISTENCE_LOADED : PERSISTENCE_UNREADABLE;
}

/* 最初の 1 件から順に受け入れ、列挙が尽きるまで続ける。 */
static enum persistence_outcome collect(HANDLE search, WIN32_FIND_DATAW *_Nonnull entry,
                                        bool directories, struct name_list *_Nonnull list)
{
    for (;;)
    {
        enum persistence_outcome outcome = accept_entry(entry, directories, list);
        if (outcome != PERSISTENCE_LOADED)
        {
            return outcome;
        }
        if (!FindNextFileW(search, entry))
        {
            return GetLastError() == ERROR_NO_MORE_FILES ? PERSISTENCE_LOADED
                                                         : PERSISTENCE_UNREADABLE;
        }
    }
}

/* pattern に一致する項目を列挙する。directories が真ならディレクトリだけ、偽なら .md だけ。 */
static enum persistence_outcome scan(const wchar_t *_Nonnull pattern, bool directories,
                                     struct name_list *_Nullable *_Nonnull out)
{
    struct name_list *_Nullable list = nullptr;
    if (name_list_create(&list) != NAME_LIST_ACCEPTED)
    {
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    WIN32_FIND_DATAW entry;
    HANDLE search =
        FindFirstFileExW(pattern, FindExInfoBasic, &entry, FindExSearchNameMatch, nullptr, 0);
    enum persistence_outcome outcome = search == INVALID_HANDLE_VALUE
                                           ? first_entry_outcome()
                                           : collect(search, &entry, directories, list);
    if (search != INVALID_HANDLE_VALUE)
    {
        FindClose(search);
    }
    if (outcome != PERSISTENCE_LOADED)
    {
        name_list_destroy(list);
        return outcome;
    }
    *out = list;
    return PERSISTENCE_LOADED;
}

static enum persistence_outcome scan_categories(struct persistence_adapter *_Nonnull adapter,
                                                struct name_list *_Nullable *_Nonnull out)
{
    wchar_t pattern[path_capacity];
    if (!compose(adapter, nullptr, L"*", pattern))
    {
        return PERSISTENCE_UNREADABLE;
    }
    return scan(pattern, true, out);
}

static enum persistence_outcome scan_notes(struct persistence_adapter *_Nonnull adapter,
                                           const char *_Nonnull category,
                                           struct name_list *_Nullable *_Nonnull out)
{
    wchar_t pattern[path_capacity];
    if (!compose(adapter, category, L"*.md", pattern))
    {
        return PERSISTENCE_UNREADABLE;
    }
    return scan(pattern, false, out);
}

static enum persistence_outcome
read_category_ledger(struct persistence_adapter *_Nonnull adapter,
                     struct category_ledger *_Nullable *_Nonnull out)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, nullptr, L"categories.json", path))
    {
        return PERSISTENCE_UNREADABLE;
    }
    struct file_bytes *_Nullable bytes = nullptr;
    enum persistence_outcome outcome = file_bytes_read(path, &bytes);
    if (outcome != PERSISTENCE_LOADED)
    {
        return outcome;
    }
    enum category_ledger_outcome parsed =
        category_ledger_parse(file_bytes_data(bytes), file_bytes_length(bytes), out);
    file_bytes_destroy(bytes);
    switch (parsed)
    {
    case CATEGORY_LEDGER_ACCEPTED:
        return PERSISTENCE_LOADED;
    case CATEGORY_LEDGER_MALFORMED:
    case CATEGORY_LEDGER_UNSUPPORTED_VERSION:
        return PERSISTENCE_MALFORMED;
    case CATEGORY_LEDGER_OUT_OF_MEMORY:
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    return PERSISTENCE_MALFORMED;
}

static enum persistence_outcome read_note_ledger(struct persistence_adapter *_Nonnull adapter,
                                                 const char *_Nonnull category,
                                                 struct note_ledger *_Nullable *_Nonnull out)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, category, L"index.json", path))
    {
        return PERSISTENCE_UNREADABLE;
    }
    struct file_bytes *_Nullable bytes = nullptr;
    enum persistence_outcome outcome = file_bytes_read(path, &bytes);
    if (outcome != PERSISTENCE_LOADED)
    {
        return outcome;
    }
    enum note_ledger_outcome parsed =
        note_ledger_parse(file_bytes_data(bytes), file_bytes_length(bytes), out);
    file_bytes_destroy(bytes);
    switch (parsed)
    {
    case NOTE_LEDGER_ACCEPTED:
        return PERSISTENCE_LOADED;
    case NOTE_LEDGER_MALFORMED:
    case NOTE_LEDGER_UNSUPPORTED_VERSION:
        return PERSISTENCE_MALFORMED;
    case NOTE_LEDGER_OUT_OF_MEMORY:
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    return PERSISTENCE_MALFORMED;
}

/* <note>.md を UTF-16 の葉として組み立てる。名前は name_list の規則で 255 バイト以下。 */
static bool note_leaf(const char *_Nonnull note, wchar_t *_Nonnull out, size_t capacity)
{
    struct utf16_text *_Nullable name = nullptr;
    if (utf16_text_create(note, strlen(note), &name) != UTF16_TEXT_CONVERTED)
    {
        return false;
    }
    size_t length = utf16_text_length(name);
    bool fits = length + note_extension_length + 1 <= capacity;
    if (fits)
    {
        memcpy(out, utf16_text_units(name), length * sizeof *out);
        memcpy(out + length, note_extension, (note_extension_length + 1) * sizeof *out);
    }
    utf16_text_destroy(name);
    return fits;
}

/* path の本文を UTF-8 として検証して所有する。ノートと履歴の版が同じ検証を通る。 */
static enum persistence_outcome read_text(const wchar_t *_Nonnull path,
                                          struct note_text *_Nullable *_Nonnull out)
{
    struct file_bytes *_Nullable bytes = nullptr;
    enum persistence_outcome outcome = file_bytes_read(path, &bytes);
    if (outcome != PERSISTENCE_LOADED)
    {
        return outcome;
    }
    enum note_text_outcome accepted =
        note_text_create(file_bytes_data(bytes), file_bytes_length(bytes), out);
    file_bytes_destroy(bytes);
    switch (accepted)
    {
    case NOTE_TEXT_ACCEPTED:
        return PERSISTENCE_LOADED;
    case NOTE_TEXT_INVALID_UTF8:
    case NOTE_TEXT_EMBEDDED_NUL:
        return PERSISTENCE_MALFORMED;
    case NOTE_TEXT_TOO_LARGE:
        return PERSISTENCE_UNREADABLE;
    case NOTE_TEXT_OUT_OF_MEMORY:
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    return PERSISTENCE_MALFORMED;
}

static enum persistence_outcome read_note(struct persistence_adapter *_Nonnull adapter,
                                          const char *_Nonnull category, const char *_Nonnull note,
                                          struct note_text *_Nullable *_Nonnull out)
{
    wchar_t leaf[MAX_PATH];
    wchar_t path[path_capacity];
    if (!note_leaf(note, leaf, MAX_PATH) || !compose(adapter, category, leaf, path))
    {
        return PERSISTENCE_UNREADABLE;
    }
    return read_text(path, out);
}

static enum persistence_outcome read_note_times(struct persistence_adapter *_Nonnull adapter,
                                                const char *_Nonnull category,
                                                const char *_Nonnull note,
                                                struct note_file_times *_Nullable *_Nonnull out)
{
    wchar_t leaf[MAX_PATH];
    wchar_t path[path_capacity];
    if (!note_leaf(note, leaf, MAX_PATH) || !compose(adapter, category, leaf, path))
        return PERSISTENCE_UNREADABLE;
    return file_times_read(path, out);
}

/* 無ければ作る。既にあれば作れたものとして扱う。 */
static bool ensure_directory(const wchar_t *_Nonnull path)
{
    return CreateDirectoryW(path, nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

/* 組み立てた途中の段を、書く側なら作る。読む側（create が偽）は作らずに通す。 */
static bool prepared(const wchar_t *_Nonnull path, bool create)
{
    return !create || ensure_directory(path);
}

/* data\.history\<category>\<note> を out へ組み立てる。書く側（create）は段階的に作りながら、
 * 読む側は作らずに組み立てる。パスの組み方は書く側と読む側で 1 か所（ADR 0038 の決定 2）。
 * which->version はここでは使わない。 */
static bool history_directory(const struct persistence_adapter *_Nonnull adapter,
                              const struct history_version *_Nonnull which, bool create,
                              wchar_t *_Nonnull out)
{
    size_t length = 0;
    if (!append_units(out, &length, adapter->root, adapter->root_length) ||
        !append_separator(out, &length) ||
        !append_units(out, &length, history_folder, history_folder_length) ||
        !prepared(out, create))
    {
        return false;
    }
    if (!append_utf8_name(out, &length, which->category) || !prepared(out, create))
    {
        return false;
    }
    return append_utf8_name(out, &length, which->note) && prepared(out, create);
}

/* <履歴のディレクトリ>\<version>.md を out へ組み立てる。version は 1〜note_history_depth。 */
static bool compose_version(const wchar_t *_Nonnull directory, size_t length, size_t version,
                            wchar_t *_Nonnull out)
{
    const wchar_t leaf[] = {L'\\', (wchar_t)(L'0' + version), L'.', L'm', L'd', L'\0'};
    size_t position = 0;
    return append_units(out, &position, directory, length) &&
           append_units(out, &position, leaf, history_leaf_length);
}

/* <履歴のディレクトリ>\1.md.tmp を out へ組み立てる。新しい版はここへ書き切ってから 1.md にする。
 */
static bool compose_pending(const wchar_t *_Nonnull directory, size_t length, wchar_t *_Nonnull out)
{
    size_t position = 0;
    return append_units(out, &position, directory, length) &&
           append_units(out, &position, L"\\1.md.tmp", history_pending_length);
}

/* 最古の版を消し、残りを 1 つずつ後ろへずらす（ADR 0012 の決定 3）。無い版だけ飛ばす。
 * パス生成・削除・改名が失敗したら止め、1.md.tmp の公開も本文保存も行わせない。
 * 原子的ではないので、途中で止まれば番号が欠けた履歴が残りうる。md はまだ無傷。 */
[[nodiscard]] static enum persistence_outcome rotate_history(const wchar_t *_Nonnull directory,
                                                             size_t length)
{
    wchar_t older[path_capacity];
    wchar_t newer[path_capacity];
    if (!compose_version(directory, length, note_history_depth, older))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    if (!DeleteFileW(older) && GetLastError() != ERROR_FILE_NOT_FOUND)
    {
        return PERSISTENCE_UNWRITABLE;
    }
    for (size_t version = note_history_depth; version > 1; --version)
    {
        if (!compose_version(directory, length, version, older) ||
            !compose_version(directory, length, version - 1, newer))
        {
            return PERSISTENCE_UNWRITABLE;
        }
        if (!MoveFileExW(newer, older, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) &&
            GetLastError() != ERROR_FILE_NOT_FOUND)
        {
            return PERSISTENCE_UNWRITABLE;
        }
    }
    return PERSISTENCE_STORED;
}

/* 履歴のディレクトリを用意し、**先に新しい版を 1.md.tmp へ書き切ってから**番号をずらし、
 * 最後に 1.md.tmp を 1.md へ改名する（ADR 0012 の決定 3）。
 * 書き切れなければ履歴も md も 1 つも動かない。最後の改名が落ちると 2.md〜5.md だけが残りうる。 */
static enum persistence_outcome store_history(const struct persistence_adapter *_Nonnull adapter,
                                              const char *_Nonnull category,
                                              const char *_Nonnull note,
                                              const struct file_bytes *_Nonnull bytes)
{
    wchar_t directory[path_capacity];
    wchar_t pending[path_capacity];
    wchar_t newest[path_capacity];
    const struct history_version which = {.category = category, .note = note, .version = 1};
    if (!history_directory(adapter, &which, true, directory))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    size_t length = wide_length(directory);
    if (!compose_pending(directory, length, pending) ||
        !compose_version(directory, length, 1, newest))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    enum persistence_outcome written =
        file_bytes_store(pending, file_bytes_data(bytes), file_bytes_length(bytes));
    if (written != PERSISTENCE_STORED)
    {
        return written;
    }
    enum persistence_outcome rotated = rotate_history(directory, length);
    if (rotated != PERSISTENCE_STORED)
    {
        return rotated;
    }
    return MoveFileExW(pending, newest, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
               ? PERSISTENCE_STORED
               : PERSISTENCE_UNWRITABLE;
}

/* 履歴の 1 版を読む（ADR 0038 の決定 2）。書く側と同じパス組みで、ディレクトリは作らない。
 * 版の番号が範囲の外なら読みに行かずに MALFORMED。検証は read_note と同じ read_text。 */
static enum persistence_outcome read_history(struct persistence_adapter *_Nonnull adapter,
                                             const struct history_version *_Nonnull which,
                                             struct note_text *_Nullable *_Nonnull out)
{
    if (which->version < 1 || which->version > note_history_depth)
    {
        return PERSISTENCE_MALFORMED;
    }
    wchar_t directory[path_capacity];
    wchar_t path[path_capacity];
    if (!history_directory(adapter, which, false, directory) ||
        !compose_version(directory, wide_length(directory), which->version, path))
    {
        return PERSISTENCE_UNREADABLE;
    }
    return read_text(path, out);
}

/* 履歴の 1 版のファイルの時刻（#1419）。read_history と同じパス組みで、本文は読まない。 */
static enum persistence_outcome read_history_times(struct persistence_adapter *_Nonnull adapter,
                                                   const struct history_version *_Nonnull which,
                                                   struct note_file_times *_Nullable *_Nonnull out)
{
    if (which->version < 1 || which->version > note_history_depth)
    {
        return PERSISTENCE_MALFORMED;
    }
    wchar_t directory[path_capacity];
    wchar_t path[path_capacity];
    if (!history_directory(adapter, which, false, directory) ||
        !compose_version(directory, wide_length(directory), which->version, path))
    {
        return PERSISTENCE_UNREADABLE;
    }
    return file_times_read(path, out);
}

static enum note_store_validation
check_store_source(const struct note_store_request *_Nonnull request,
                   const struct file_bytes *_Nonnull bytes)
{
    if (request->expected == nullptr)
        return NOTE_STORE_MATCHED;
    struct note_text *_Nullable current = nullptr;
    enum note_text_outcome parsed =
        note_text_create(file_bytes_data(bytes), file_bytes_length(bytes), &current);
    if (parsed != NOTE_TEXT_ACCEPTED)
        return parsed == NOTE_TEXT_OUT_OF_MEMORY ? NOTE_STORE_VALIDATION_OUT_OF_MEMORY
                                                 : NOTE_STORE_INVALID_SOURCE;
    bool same = note_text_equals(current, request->expected);
    note_text_destroy(current);
    return same ? NOTE_STORE_MATCHED : NOTE_STORE_DIFFERENT;
}

/* The compared raw read is the history source; no second independent source read. */
static enum note_store_outcome publish_note_store(struct persistence_adapter *_Nonnull adapter,
                                                  const struct note_store_request *_Nonnull request,
                                                  const wchar_t *_Nonnull path,
                                                  const struct file_bytes *_Nullable bytes)
{
    if (request->expected != nullptr && note_text_equals(request->expected, request->body))
        return NOTE_STORE_UNCHANGED;
    if (bytes != nullptr)
    {
        enum persistence_outcome archived =
            store_history(adapter, request->category, request->note, bytes);
        if (archived != PERSISTENCE_STORED)
            return archived == PERSISTENCE_OUT_OF_MEMORY ? NOTE_STORE_OUT_OF_MEMORY
                                                         : NOTE_STORE_HISTORY_FAILED;
    }
    enum persistence_outcome written = file_bytes_store(path, note_text_file_bytes(request->body),
                                                        note_text_file_length(request->body));
    if (written == PERSISTENCE_STORED)
        return NOTE_STORE_STORED;
    return written == PERSISTENCE_OUT_OF_MEMORY ? NOTE_STORE_OUT_OF_MEMORY
                                                : NOTE_STORE_WRITE_FAILED;
}

static enum note_store_outcome checked_note_store(struct persistence_adapter *_Nonnull adapter,
                                                  const struct note_store_request *_Nonnull request,
                                                  const wchar_t *_Nonnull path,
                                                  const struct file_bytes *_Nonnull bytes)
{
    switch (check_store_source(request, bytes))
    {
    case NOTE_STORE_MATCHED:
        return publish_note_store(adapter, request, path, bytes);
    case NOTE_STORE_DIFFERENT:
        return NOTE_STORE_SOURCE_CHANGED;
    case NOTE_STORE_INVALID_SOURCE:
        /* The ordinary save was loaded from this file as text: bytes that are no text now were
         * written outside, and the save says so (it is not the note that cannot be read). */
        return request->recreate ? NOTE_STORE_SOURCE_CHANGED : NOTE_STORE_SOURCE_UNREADABLE;
    case NOTE_STORE_VALIDATION_OUT_OF_MEMORY:
        return NOTE_STORE_OUT_OF_MEMORY;
    }
    return NOTE_STORE_SOURCE_UNREADABLE;
}

/* ADR0093: one save entry, using existing raw history and atomic file publication.
 * No handle spans comparison through publication; concurrent external replacement can still race.
 */
static enum note_store_outcome store_note(struct persistence_adapter *_Nonnull adapter,
                                          const struct note_store_request *_Nonnull request)
{
    wchar_t leaf[MAX_PATH];
    wchar_t path[path_capacity];
    if (!note_leaf(request->note, leaf, MAX_PATH) ||
        !compose(adapter, request->category, leaf, path) || !writable_data(adapter))
        return NOTE_STORE_WRITE_FAILED;
    struct file_bytes *_Nullable bytes = nullptr;
    enum persistence_outcome read = file_bytes_read(path, &bytes);
    /* The ordinary save (no expectation, or one that may write a removed file again) keeps its
     * outcomes for a file that is gone or cannot be read; only the strict save refuses both. */
    bool ordinary = request->expected == nullptr || request->recreate;
    if (read == PERSISTENCE_ABSENT)
        return ordinary ? publish_note_store(adapter, request, path, nullptr)
                        : NOTE_STORE_SOURCE_CHANGED;
    if (read == PERSISTENCE_OUT_OF_MEMORY)
        return NOTE_STORE_OUT_OF_MEMORY;
    if (read != PERSISTENCE_LOADED)
        return ordinary ? NOTE_STORE_HISTORY_FAILED : NOTE_STORE_SOURCE_UNREADABLE;
    enum note_store_outcome outcome = checked_note_store(adapter, request, path, bytes);
    file_bytes_destroy(bytes);
    return outcome;
}

/* 初回保存は同じパス生成と原子的書込を使い、既存mdの置換を許さない（ADR 0020）。 */
static enum persistence_outcome create_note(struct persistence_adapter *_Nonnull adapter,
                                            const char *_Nonnull category,
                                            const char *_Nonnull note,
                                            const struct note_text *_Nonnull body)
{
    wchar_t leaf[MAX_PATH];
    wchar_t path[path_capacity];
    if (!note_leaf(note, leaf, MAX_PATH) || !compose(adapter, category, leaf, path) ||
        !writable_data(adapter))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    return file_bytes_create(path, note_text_file_bytes(body), note_text_file_length(body));
}

/* md を別のカテゴリのディレクトリへ移す（ADR 0008 の決定 4）。同じボリューム内なので rename で、
 * MOVEFILE_REPLACE_EXISTING は付けない。移動先に同名（大文字小文字だけ違うものを含む）があれば
 * OS が拒み、利用者のノートは上書きされない。 */
static enum persistence_outcome move_note(struct persistence_adapter *_Nonnull adapter,
                                          const char *_Nonnull from_category,
                                          const char *_Nonnull note,
                                          const char *_Nonnull to_category)
{
    wchar_t leaf[MAX_PATH];
    wchar_t from[path_capacity];
    wchar_t to[path_capacity];
    if (!note_leaf(note, leaf, MAX_PATH) || !compose(adapter, from_category, leaf, from) ||
        !compose(adapter, to_category, leaf, to) || !writable_data(adapter))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    return MoveFileExW(from, to, MOVEFILE_WRITE_THROUGH) ? PERSISTENCE_STORED
                                                         : PERSISTENCE_UNWRITABLE;
}

/* 組み立て終えた文書を path へ原子的に置き換え、writer を片付ける。 */
static enum persistence_outcome store_document(const wchar_t *_Nonnull path,
                                               struct json_writer *_Nonnull writer)
{
    enum json_writer_outcome finished = json_writer_finish(writer);
    enum persistence_outcome outcome = PERSISTENCE_OUT_OF_MEMORY;
    if (finished == JSON_WRITER_ACCEPTED)
    {
        outcome = file_bytes_store(path, json_writer_text(writer), json_writer_length(writer));
    }
    json_writer_destroy(writer);
    return outcome;
}

static enum persistence_outcome write_category_ledger(struct persistence_adapter *_Nonnull adapter,
                                                      const struct category_ledger *_Nonnull ledger)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, nullptr, L"categories.json", path) || !writable_data(adapter))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    struct json_writer *_Nullable writer = nullptr;
    if (json_writer_create(&writer) != JSON_WRITER_ACCEPTED)
    {
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    category_ledger_write(ledger, writer);
    return store_document(path, writer);
}

/* data/settings.json を台帳と同じ経路で読む（ADR 0025 の決定 4）。無ければ ABSENT。 */
static enum persistence_outcome read_settings(struct persistence_adapter *_Nonnull adapter,
                                              struct folio_settings *_Nullable *_Nonnull out)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, nullptr, settings_leaf, path))
    {
        return PERSISTENCE_UNREADABLE;
    }
    struct file_bytes *_Nullable bytes = nullptr;
    enum persistence_outcome outcome = file_bytes_read(path, &bytes);
    if (outcome != PERSISTENCE_LOADED)
    {
        return outcome;
    }
    enum folio_settings_outcome parsed =
        folio_settings_parse(file_bytes_data(bytes), file_bytes_length(bytes), out);
    file_bytes_destroy(bytes);
    switch (parsed)
    {
    case FOLIO_SETTINGS_READY:
        return PERSISTENCE_LOADED;
    case FOLIO_SETTINGS_MALFORMED:
    case FOLIO_SETTINGS_UNSUPPORTED_VERSION:
        return PERSISTENCE_MALFORMED;
    case FOLIO_SETTINGS_OUT_OF_MEMORY:
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    return PERSISTENCE_MALFORMED;
}

/* 台帳と同じ原子的な置き換えで data/settings.json を公開する（決定 4）。 */
static enum persistence_outcome write_settings(struct persistence_adapter *_Nonnull adapter,
                                               const struct folio_settings *_Nonnull settings)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, nullptr, settings_leaf, path) || !writable_data(adapter))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    struct json_writer *_Nullable writer = nullptr;
    if (json_writer_create(&writer) != JSON_WRITER_ACCEPTED)
    {
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    folio_settings_write(settings, writer);
    return store_document(path, writer);
}

/* data/bookmarks.json を読む（ADR 0132）。版が違う・形が違うは、どちらも「読めない形」。 */
static enum persistence_outcome read_bookmarks(struct persistence_adapter *_Nonnull adapter,
                                               struct bookmark_list *_Nullable *_Nonnull out)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, nullptr, bookmarks_leaf, path))
    {
        return PERSISTENCE_UNREADABLE;
    }
    struct file_bytes *_Nullable bytes = nullptr;
    enum persistence_outcome outcome = file_bytes_read(path, &bytes);
    if (outcome != PERSISTENCE_LOADED)
    {
        return outcome;
    }
    enum bookmark_list_outcome parsed =
        bookmark_list_parse(file_bytes_data(bytes), file_bytes_length(bytes), out);
    file_bytes_destroy(bytes);
    if (parsed == BOOKMARK_LIST_ACCEPTED)
        return PERSISTENCE_LOADED;
    return parsed == BOOKMARK_LIST_OUT_OF_MEMORY ? PERSISTENCE_OUT_OF_MEMORY
                                                 : PERSISTENCE_MALFORMED;
}

static enum persistence_outcome write_bookmarks(struct persistence_adapter *_Nonnull adapter,
                                                const struct bookmark_list *_Nonnull bookmarks)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, nullptr, bookmarks_leaf, path) || !writable_data(adapter))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    struct json_writer *_Nullable writer = nullptr;
    if (json_writer_create(&writer) != JSON_WRITER_ACCEPTED)
    {
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    bookmark_list_write(bookmarks, writer);
    return store_document(path, writer);
}

/* 索引を同じカテゴリの index.json へ書き戻す（FR-008 / ADR 0007 の決定 5）。 */
static enum persistence_outcome write_note_ledger(struct persistence_adapter *_Nonnull adapter,
                                                  const char *_Nonnull category,
                                                  const struct note_ledger *_Nonnull ledger)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, category, L"index.json", path) || !writable_data(adapter))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    struct json_writer *_Nullable writer = nullptr;
    if (json_writer_create(&writer) != JSON_WRITER_ACCEPTED)
    {
        return PERSISTENCE_OUT_OF_MEMORY;
    }
    note_ledger_write(ledger, writer);
    return store_document(path, writer);
}

/* ここから下は改名と復旧（ADR 0022 の決定 3〜6）。
 * 内部の段階の判定は enum rename_outcome を借り、RENAME_COMPLETED を「この段は満たされた」に使う。
 * 実際に完了を答えるのは apply_rename / recover_rename の戻り値だけである。 */

static_assert(rename_path_capacity == path_capacity,
              "ADR 0022: the rename paths share the adapter's path limit");

static bool compose_note_path(const struct persistence_adapter *_Nonnull adapter,
                              const char *_Nonnull category, const char *_Nonnull note,
                              wchar_t *_Nonnull out)
{
    wchar_t leaf[MAX_PATH];
    return note_leaf(note, leaf, MAX_PATH) && compose(adapter, category, leaf, out);
}

static bool compose_history_root(const struct persistence_adapter *_Nonnull adapter,
                                 wchar_t *_Nonnull out, size_t *_Nonnull length)
{
    *length = 0;
    return append_units(out, length, adapter->root, adapter->root_length) &&
           append_separator(out, length) &&
           append_units(out, length, history_folder, history_folder_length);
}

static bool compose_history_category(const struct persistence_adapter *_Nonnull adapter,
                                     const char *_Nonnull category, wchar_t *_Nonnull out)
{
    size_t length = 0;
    return compose_history_root(adapter, out, &length) && append_utf8_name(out, &length, category);
}

static bool compose_history_note(const struct persistence_adapter *_Nonnull adapter,
                                 const char *_Nonnull category, const char *_Nonnull note,
                                 wchar_t *_Nonnull out)
{
    size_t length = 0;
    return compose_history_root(adapter, out, &length) &&
           append_utf8_name(out, &length, category) && append_utf8_name(out, &length, note);
}

/* #1551 / ADR0137 の決定 13: 意図に付いて行くノート（アーカイブ）の 4 つの道。NOTE の意図だけが
 * 持ち、カテゴリは本体と同じ。 */
static bool compose_companion_paths(const struct persistence_adapter *_Nonnull adapter,
                                    const struct rename_plan *_Nonnull plan,
                                    struct rename_paths *_Nonnull out)
{
    const char *_Nonnull category = rename_plan_category(plan);
    const char *_Nonnull from = rename_plan_companion_from(plan);
    const char *_Nonnull to = rename_plan_companion_to(plan);
    out->body_directory = false;
    return compose_note_path(adapter, category, from, out->body_from) &&
           compose_note_path(adapter, category, to, out->body_to) &&
           compose_history_note(adapter, category, from, out->history_from) &&
           compose_history_note(adapter, category, to, out->history_to);
}

static bool compose_rename_paths(const struct persistence_adapter *_Nonnull adapter,
                                 const struct rename_plan *_Nonnull plan,
                                 struct rename_paths *_Nonnull out)
{
    const char *_Nonnull from = rename_plan_from(plan);
    const char *_Nonnull to = rename_plan_to(plan);
    switch (rename_plan_kind(plan))
    {
    case RENAME_KIND_NOTE:
        out->body_directory = false;
        return compose_note_path(adapter, rename_plan_category(plan), from, out->body_from) &&
               compose_note_path(adapter, rename_plan_category(plan), to, out->body_to) &&
               compose_history_note(adapter, rename_plan_category(plan), from, out->history_from) &&
               compose_history_note(adapter, rename_plan_category(plan), to, out->history_to);
    case RENAME_KIND_CATEGORY:
        out->body_directory = true;
        return compose(adapter, from, nullptr, out->body_from) &&
               compose(adapter, to, nullptr, out->body_to) &&
               compose_history_category(adapter, from, out->history_from) &&
               compose_history_category(adapter, to, out->history_to);
    }
    return false;
}

/* 無ければ present を偽にして true。照会そのものができなければ false。 */
static bool entry_exists(const wchar_t *_Nonnull path, bool *_Nonnull present)
{
    DWORD attributes = GetFileAttributesW(path);
    *present = attributes != INVALID_FILE_ATTRIBUTES;
    if (*present)
    {
        return true;
    }
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

/* 対象そのもの（リンクの先ではない）を開く。共有は読みだけで、書込と削除は許さない。 */
static HANDLE open_entry(const wchar_t *_Nonnull path, DWORD access, bool directory)
{
    DWORD flags = FILE_FLAG_OPEN_REPARSE_POINT | (directory ? FILE_FLAG_BACKUP_SEMANTICS : 0U);
    return CreateFileW(path, access, FILE_SHARE_READ, nullptr, OPEN_EXISTING, flags, nullptr);
}

/* 拒むのは data/ の外へ辿らせる name surrogate のタグだけ。
 * シンボリックリンクとマウントポイント（junction）が該当し、
 * クラウドのプレースホルダ・重複除去・WOF は通常の実体として扱う。
 * 決定 4 の 2026-09-17 の補正。タグを読めなければ安全側で拒む。 */
static bool not_link(HANDLE handle)
{
    FILE_ATTRIBUTE_TAG_INFO info;
    if (!GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &info, (DWORD)sizeof info))
    {
        return false;
    }
    if ((info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0)
    {
        return true;
    }
    return !IsReparseTagNameSurrogate(info.ReparseTag);
}

/* 初版はローカル NTFS だけを対象にする（決定 4）。照会できなければ対象にしない。 */
static bool ntfs_volume(HANDLE handle)
{
    wchar_t name[16];
    DWORD capacity = (DWORD)(sizeof name / sizeof name[0]);
    if (!GetVolumeInformationByHandleW(handle, nullptr, 0, nullptr, nullptr, nullptr, name,
                                       capacity))
    {
        return false;
    }
    return memcmp(name, L"NTFS", 5 * sizeof *name) == 0;
}

static bool entry_kind(HANDLE handle, bool directory)
{
    FILE_STANDARD_INFO info;
    return not_link(handle) &&
           GetFileInformationByHandleEx(handle, FileStandardInfo, &info, (DWORD)sizeof info) &&
           (info.Directory != 0) == directory;
}

/* NTFS と名乗る network share を受理しない。share には volume GUID が無い（ADR0041）。
 * 既存の道の上限に GUID 接頭辞の分を足し、Shell の MAX_PATH は使わない。 */
static bool local_volume(HANDLE handle)
{
    wchar_t path[path_capacity + 64];
    constexpr wchar_t prefix[] = L"\\\\?\\Volume{";
    DWORD capacity = (DWORD)(sizeof path / sizeof path[0]);
    DWORD length =
        GetFinalPathNameByHandleW(handle, path, capacity, FILE_NAME_OPENED | VOLUME_NAME_GUID);
    size_t prefix_length = sizeof prefix / sizeof prefix[0] - 1;
    return length >= prefix_length && length < capacity &&
           memcmp(path, prefix, prefix_length * sizeof *prefix) == 0;
}

/* volume64 の 16 桁と FILE_ID_128 の 32 桁を小文字 hex でつないだ 48 桁（決定 5）。 */
static void format_identity(const FILE_ID_INFO *_Nonnull info, char *_Nonnull out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < 16; ++index)
    {
        out[index] = digits[(info->VolumeSerialNumber >> ((15 - index) * 4)) & 15];
    }
    for (size_t index = 0; index < 16; ++index)
    {
        unsigned char value = info->FileId.Identifier[index];
        out[16 + index * 2] = digits[value >> 4];
        out[17 + index * 2] = digits[value & 15];
    }
    out[rename_journal_id_length] = '\0';
}

/* 開いたハンドルがリンクでないことと NTFS を確かめ、識別子を読む。 */
static enum rename_outcome identity_of(HANDLE handle, bool directory, char *_Nonnull out)
{
    if (!entry_kind(handle, directory) || !ntfs_volume(handle) || !local_volume(handle))
    {
        return RENAME_UNSUPPORTED;
    }
    FILE_ID_INFO info;
    if (!GetFileInformationByHandleEx(handle, FileIdInfo, &info, (DWORD)sizeof info))
    {
        return RENAME_IDENTITY_FAILED;
    }
    format_identity(&info, out);
    return RENAME_COMPLETED;
}

static enum rename_outcome read_identity(const wchar_t *_Nonnull path, bool directory,
                                         char *_Nonnull out)
{
    HANDLE handle = open_entry(path, FILE_READ_ATTRIBUTES, directory);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return RENAME_IDENTITY_FAILED;
    }
    enum rename_outcome outcome = identity_of(handle, directory, out);
    CloseHandle(handle);
    return outcome;
}

/* 既に移り終えた側が記録と同じ実体か確かめる（決定 5）。 */
static enum rename_outcome verify_entry(const wchar_t *_Nonnull path, bool directory,
                                        const char *_Nonnull identity)
{
    char actual[rename_journal_id_length + 1];
    enum rename_outcome read = read_identity(path, directory, actual);
    if (read != RENAME_COMPLETED)
    {
        return read;
    }
    return strcmp(actual, identity) == 0 ? RENAME_COMPLETED : RENAME_HALTED;
}

/* 置換なしの rename。事前確認の後に同名が現れても OS が拒む（決定 4）。 */
static enum rename_outcome rename_by_handle(HANDLE handle, const wchar_t *_Nonnull target)
{
    size_t units = wide_length(target);
    size_t bytes = offsetof(FILE_RENAME_INFO, FileName) + (units + 1) * sizeof(wchar_t);
    FILE_RENAME_INFO *_Nullable info = calloc(1, bytes);
    if (info == nullptr)
    {
        return RENAME_OUT_OF_MEMORY;
    }
    info->ReplaceIfExists = FALSE;
    info->RootDirectory = nullptr;
    info->FileNameLength = (DWORD)(units * sizeof(wchar_t));
    memcpy(info->FileName, target, (units + 1) * sizeof(wchar_t));
    bool renamed = SetFileInformationByHandle(handle, FileRenameInfo, info, (DWORD)bytes) != 0;
    free(info);
    return renamed ? RENAME_COMPLETED : RENAME_PENDING;
}

/* DELETE を持つハンドルで開き、識別子が一致した実体だけを動かす（決定 4）。 */
static enum rename_outcome move_entry(const wchar_t *_Nonnull from, const wchar_t *_Nonnull to,
                                      bool directory, const char *_Nonnull identity)
{
    HANDLE handle = open_entry(from, DELETE | FILE_READ_ATTRIBUTES, directory);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return RENAME_PENDING;
    }
    char actual[rename_journal_id_length + 1];
    enum rename_outcome outcome = identity_of(handle, directory, actual);
    if (outcome == RENAME_COMPLETED)
    {
        outcome = strcmp(actual, identity) == 0 ? rename_by_handle(handle, to) : RENAME_HALTED;
    }
    CloseHandle(handle);
    return outcome;
}

/* 旧と新の存在と保存済み識別子で段階を確定する（決定 5 の表）。 */
static enum rename_outcome advance_entry(const wchar_t *_Nonnull from, const wchar_t *_Nonnull to,
                                         bool directory, const char *_Nonnull identity)
{
    bool from_present = false;
    bool to_present = false;
    if (!entry_exists(from, &from_present) || !entry_exists(to, &to_present))
    {
        return RENAME_UNSUPPORTED;
    }
    if (identity[0] == '\0')
    {
        /* 履歴を持たない意図は、旧・新の両側不在だけを受理する（決定 5）。 */
        return from_present || to_present ? RENAME_HALTED : RENAME_COMPLETED;
    }
    if (from_present && !to_present)
    {
        return move_entry(from, to, directory, identity);
    }
    if (!from_present && to_present)
    {
        return verify_entry(to, directory, identity);
    }
    return RENAME_HALTED;
}

static enum rename_outcome guard_parent(struct rename_guards *_Nonnull guards,
                                        const wchar_t *_Nonnull path, bool optional)
{
    HANDLE handle = open_entry(path, FILE_READ_ATTRIBUTES, true);
    if (handle == INVALID_HANDLE_VALUE)
    {
        DWORD error = GetLastError();
        bool absent = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
        return optional && absent ? RENAME_COMPLETED : RENAME_UNSUPPORTED;
    }
    guards->items[guards->count] = handle;
    guards->count += 1;
    return entry_kind(handle, true) ? RENAME_COMPLETED : RENAME_UNSUPPORTED;
}

static void release_guards(struct rename_guards *_Nonnull guards)
{
    for (size_t index = 0; index < guards->count; ++index)
    {
        CloseHandle(guards->items[index]);
    }
    guards->count = 0;
}

/* data / data\<カテゴリ> / data\.history / data\.history\<カテゴリ> を開いたまま持つ。
 * 履歴側はまだ無くてよい。exe の置き場までの祖先は対象にしない（決定 4）。 */
static enum rename_outcome guard_note_parents(const struct persistence_adapter *_Nonnull adapter,
                                              const struct rename_plan *_Nonnull plan,
                                              struct rename_guards *_Nonnull guards)
{
    const char *_Nonnull category = rename_plan_category(plan);
    wchar_t paths[rename_guard_capacity][path_capacity];
    size_t length = 0;
    size_t nested = 0;
    if (!append_units(paths[0], &length, adapter->root, adapter->root_length) ||
        !compose(adapter, category, nullptr, paths[1]) ||
        !compose_history_root(adapter, paths[2], &nested) ||
        !compose_history_category(adapter, category, paths[3]))
    {
        return RENAME_UNSUPPORTED;
    }
    for (size_t index = 0; index < rename_guard_capacity; ++index)
    {
        enum rename_outcome outcome = guard_parent(guards, paths[index], index >= 2);
        if (outcome != RENAME_COMPLETED)
        {
            return outcome;
        }
    }
    return RENAME_COMPLETED;
}

static enum rename_outcome
guard_category_parents(const struct persistence_adapter *_Nonnull adapter,
                       struct rename_guards *_Nonnull guards)
{
    wchar_t history[path_capacity];
    size_t length = 0;
    if (!compose_history_root(adapter, history, &length))
    {
        return RENAME_UNSUPPORTED;
    }
    enum rename_outcome outcome = guard_parent(guards, adapter->root, false);
    return outcome == RENAME_COMPLETED ? guard_parent(guards, history, true) : outcome;
}

static enum rename_outcome guard_parents(const struct persistence_adapter *_Nonnull adapter,
                                         const struct rename_plan *_Nonnull plan,
                                         struct rename_guards *_Nonnull guards)
{
    switch (rename_plan_kind(plan))
    {
    case RENAME_KIND_NOTE:
        return guard_note_parents(adapter, plan, guards);
    case RENAME_KIND_CATEGORY:
        return guard_category_parents(adapter, guards);
    }
    return RENAME_UNSUPPORTED;
}

/* 移動先の md と履歴ディレクトリの両不在を先に確かめる（決定 4）。 */
static enum rename_outcome targets_absent(const struct rename_paths *_Nonnull paths)
{
    bool note_present = false;
    bool history_present = false;
    if (!entry_exists(paths->body_to, &note_present) ||
        !entry_exists(paths->history_to, &history_present))
    {
        return RENAME_UNSUPPORTED;
    }
    return note_present || history_present ? RENAME_NAME_TAKEN : RENAME_COMPLETED;
}

/* 元 md の識別子と、あれば元履歴の識別子。履歴が無ければ空を記録する（決定 5）。 */
static enum rename_outcome source_identities(const struct rename_paths *_Nonnull paths,
                                             char *_Nonnull file_id, char *_Nonnull history_id)
{
    enum rename_outcome outcome = read_identity(paths->body_from, paths->body_directory, file_id);
    if (outcome != RENAME_COMPLETED)
    {
        return outcome;
    }
    bool history_present = false;
    if (!entry_exists(paths->history_from, &history_present))
    {
        return RENAME_UNSUPPORTED;
    }
    if (!history_present)
    {
        history_id[0] = '\0';
        return RENAME_COMPLETED;
    }
    return read_identity(paths->history_from, true, history_id);
}

/* 種別付き版 2 の記録を新規公開し、flush が終わってからだけ実体を動かす（決定 5）。 */
static enum rename_outcome publish_journal(const struct persistence_adapter *_Nonnull adapter,
                                           const struct rename_plan *_Nonnull plan,
                                           const struct rename_journal_ids *_Nonnull ids)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, nullptr, journal_leaf, path))
    {
        return RENAME_JOURNAL_FAILED;
    }
    struct json_writer *_Nullable writer = nullptr;
    if (json_writer_create(&writer) != JSON_WRITER_ACCEPTED)
    {
        return RENAME_OUT_OF_MEMORY;
    }
    enum rename_journal_outcome written = rename_journal_write(plan, ids, writer);
    enum rename_outcome outcome = RENAME_JOURNAL_FAILED;
    if (written == RENAME_JOURNAL_OUT_OF_MEMORY)
    {
        outcome = RENAME_OUT_OF_MEMORY;
    }
    else if (written == RENAME_JOURNAL_ACCEPTED &&
             file_bytes_create(path, json_writer_text(writer), json_writer_length(writer)) ==
                 PERSISTENCE_STORED)
    {
        outcome = RENAME_COMPLETED;
    }
    json_writer_destroy(writer);
    return outcome;
}

/* index.json が書けた後にだけ記録を消して完了とする（決定 6）。削除失敗も未完了。 */
static enum persistence_outcome write_rename_ledger(struct persistence_adapter *_Nonnull adapter,
                                                    const struct rename_plan *_Nonnull plan)
{
    switch (rename_plan_kind(plan))
    {
    case RENAME_KIND_NOTE:
        return write_note_ledger(adapter, rename_plan_category(plan),
                                 rename_plan_note_ledger(plan));
    case RENAME_KIND_CATEGORY:
        return write_category_ledger(adapter, rename_plan_category_ledger(plan));
    }
    return PERSISTENCE_UNWRITABLE;
}

/* 完成台帳が書けた後にだけ記録を消す。どちらの失敗も同じ意図の再試行へ残す。 */
static enum rename_outcome finish_rename(struct persistence_adapter *_Nonnull adapter,
                                         const struct rename_plan *_Nonnull plan)
{
    if (write_rename_ledger(adapter, plan) != PERSISTENCE_STORED)
    {
        return RENAME_PENDING;
    }
    wchar_t path[path_capacity];
    if (!compose(adapter, nullptr, journal_leaf, path))
    {
        return RENAME_PENDING;
    }
    if (DeleteFileW(path))
    {
        return RENAME_COMPLETED;
    }
    /* 外から先に消されていたら、消し終えたのと同じこと。ここで止めると再開先を失う（決定 6）。 */
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? RENAME_COMPLETED
                                                                          : RENAME_PENDING;
}

/* 記録を公開した後の失敗は、再試行で進み得る PENDING と、data/ を直すまで進まない HALTED の
 * 2 値だけにする（決定 2）。公開前の値をそのまま外へ返さない。 */
static enum rename_outcome after_publication(enum rename_outcome outcome)
{
    switch (outcome)
    {
    case RENAME_COMPLETED:
        return RENAME_COMPLETED;
    case RENAME_PENDING:
    case RENAME_JOURNAL_FAILED:
    case RENAME_OUT_OF_MEMORY:
        return RENAME_PENDING;
    case RENAME_HALTED:
    case RENAME_NONE:
    case RENAME_UNLOCKED:
    case RENAME_NAME_TAKEN:
    case RENAME_COMPANION_TAKEN:
    case RENAME_UNSUPPORTED:
    case RENAME_IDENTITY_FAILED:
    case RENAME_JOURNAL_BROKEN:
        return RENAME_HALTED;
    }
    return RENAME_HALTED;
}

/* 1 つの実体（ノートかカテゴリ）の履歴 → 本体。 */
static enum rename_outcome advance_paths(const struct rename_paths *_Nonnull paths,
                                         const char *_Nonnull file_id,
                                         const char *_Nonnull history_id)
{
    enum rename_outcome outcome =
        advance_entry(paths->history_from, paths->history_to, true, history_id);
    return outcome == RENAME_COMPLETED
               ? advance_entry(paths->body_from, paths->body_to, paths->body_directory, file_id)
               : outcome;
}

/* #1551 / ADR0137 の決定 13: 付いて行くノート（アーカイブ）を、本体より先に移す。無い意図では
 * 何もしない。どの段も旧・新の存在と識別子で決まるので、途中から何度でも同じに進む。 */
static enum rename_outcome advance_companion(const struct persistence_adapter *_Nonnull adapter,
                                             const struct rename_plan *_Nonnull plan,
                                             const struct rename_journal_ids *_Nonnull ids)
{
    if (!rename_plan_accompanied(plan))
    {
        return RENAME_COMPLETED;
    }
    struct rename_paths paths;
    if (!compose_companion_paths(adapter, plan, &paths))
    {
        return RENAME_UNSUPPORTED;
    }
    return advance_paths(&paths, ids->companion_file, ids->companion_history);
}

/* 記録の公開後の段。（付いて行くノートの履歴 → md →）履歴 → md → index.json → 記録の削除の順に
 * だけ進む（決定 5 / 6）。 */
static enum rename_outcome advance_rename(struct persistence_adapter *_Nonnull adapter,
                                          const struct rename_plan *_Nonnull plan,
                                          const struct rename_journal_ids *_Nonnull ids)
{
    struct rename_paths paths;
    if (!compose_rename_paths(adapter, plan, &paths))
    {
        return RENAME_UNSUPPORTED;
    }
    enum rename_outcome outcome = advance_companion(adapter, plan, ids);
    if (outcome == RENAME_COMPLETED)
    {
        outcome = advance_paths(&paths, ids->file, ids->history);
    }
    return outcome == RENAME_COMPLETED ? finish_rename(adapter, plan) : outcome;
}

/* 記録を読んで型のある値にする。無ければ NONE、読めない・形が違うなら消さずに BROKEN。 */
static enum rename_outcome read_journal(const struct persistence_adapter *_Nonnull adapter,
                                        struct rename_journal *_Nullable *_Nonnull out)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, nullptr, journal_leaf, path))
    {
        return RENAME_JOURNAL_BROKEN;
    }
    struct file_bytes *_Nullable bytes = nullptr;
    enum persistence_outcome read = file_bytes_read(path, &bytes);
    if (read == PERSISTENCE_ABSENT)
    {
        return RENAME_NONE;
    }
    if (read != PERSISTENCE_LOADED)
    {
        return read == PERSISTENCE_OUT_OF_MEMORY ? RENAME_OUT_OF_MEMORY : RENAME_JOURNAL_BROKEN;
    }
    enum rename_journal_outcome parsed =
        rename_journal_parse(file_bytes_data(bytes), file_bytes_length(bytes), out);
    file_bytes_destroy(bytes);
    switch (parsed)
    {
    case RENAME_JOURNAL_ACCEPTED:
        return RENAME_COMPLETED;
    case RENAME_JOURNAL_INVALID:
    case RENAME_JOURNAL_UNSUPPORTED_VERSION:
        return RENAME_JOURNAL_BROKEN;
    case RENAME_JOURNAL_OUT_OF_MEMORY:
        return RENAME_OUT_OF_MEMORY;
    }
    return RENAME_JOURNAL_BROKEN;
}

/* 既に公開された記録の続きだけを行う。親は同じように守る。 */
static enum rename_outcome resume_journal(struct persistence_adapter *_Nonnull adapter,
                                          const struct rename_journal *_Nonnull journal)
{
    const struct rename_plan *_Nonnull plan = rename_journal_rename(journal);
    struct rename_guards guards = {.items = {nullptr}, .count = 0};
    enum rename_outcome outcome = guard_parents(adapter, plan, &guards);
    if (outcome == RENAME_COMPLETED)
    {
        struct rename_journal_ids ids = rename_journal_identities(journal);
        outcome = advance_rename(adapter, plan, &ids);
    }
    release_guards(&guards);
    /* 記録がある時点で公開後なので、親の確認の失敗も 2 値に写す。 */
    return after_publication(outcome);
}

/* #1551 / ADR0137 の決定 13: 付いて行くノート（アーカイブ）も、記録の前に本体と同じに確かめる:
 * 移動先の md と履歴の両不在、元の md と履歴の識別子。無い意図では何もしない（識別子は空のまま）。
 * 親は本体と同じカテゴリなので、守るハンドルは増えない。 */
static enum rename_outcome inspect_companion(const struct persistence_adapter *_Nonnull adapter,
                                             const struct rename_plan *_Nonnull plan,
                                             char *_Nonnull file_id, char *_Nonnull history_id)
{
    if (!rename_plan_accompanied(plan))
    {
        return RENAME_COMPLETED;
    }
    struct rename_paths paths;
    if (!compose_companion_paths(adapter, plan, &paths))
    {
        return RENAME_UNSUPPORTED;
    }
    enum rename_outcome outcome = targets_absent(&paths);
    if (outcome == RENAME_NAME_TAKEN)
    {
        return RENAME_COMPANION_TAKEN; /* the name asked for is free: it is the archive's */
    }
    return outcome == RENAME_COMPLETED ? source_identities(&paths, file_id, history_id) : outcome;
}

/* 新しい意図。移動先の不在・親と対象の健全さ・識別子を確かめてから記録を公開する（決定 4 / 5）。 */
static enum rename_outcome start_rename(struct persistence_adapter *_Nonnull adapter,
                                        const struct rename_plan *_Nonnull plan)
{
    struct rename_paths paths;
    if (!compose_rename_paths(adapter, plan, &paths))
    {
        return RENAME_UNSUPPORTED;
    }
    struct rename_guards guards = {.items = {nullptr}, .count = 0};
    char identities[4][rename_journal_id_length + 1] = {{'\0'}, {'\0'}, {'\0'}, {'\0'}};
    struct rename_journal_ids ids = {.file = identities[0],
                                     .history = identities[1],
                                     .companion_file = identities[2],
                                     .companion_history = identities[3]};
    enum rename_outcome outcome = targets_absent(&paths);
    if (outcome == RENAME_COMPLETED)
    {
        outcome = guard_parents(adapter, plan, &guards);
    }
    if (outcome == RENAME_COMPLETED)
    {
        outcome = source_identities(&paths, identities[0], identities[1]);
    }
    if (outcome == RENAME_COMPLETED)
    {
        outcome = inspect_companion(adapter, plan, identities[2], identities[3]);
    }
    if (outcome == RENAME_COMPLETED)
    {
        outcome = publish_journal(adapter, plan, &ids);
    }
    if (outcome == RENAME_COMPLETED)
    {
        /* ここから先は記録が公開されている。以後のどの失敗も 2 値で返す（決定 2）。 */
        outcome = after_publication(advance_rename(adapter, plan, &ids));
    }
    release_guards(&guards);
    return outcome;
}

static bool resuming(enum rename_attempt attempt)
{
    switch (attempt)
    {
    case RENAME_START:
        return false;
    case RENAME_RESUME:
        return true;
    }
    return true;
}

static enum rename_outcome apply_rename(struct persistence_adapter *_Nonnull adapter,
                                        const struct rename_plan *_Nonnull plan,
                                        enum rename_attempt attempt)
{
    if (adapter->lock == nullptr)
    {
        /* 書けない data/ では記録を公開する前に断る（決定 3 の補正）。意図は残らない。 */
        return RENAME_UNLOCKED;
    }
    struct rename_journal *_Nullable journal = nullptr;
    enum rename_outcome read = read_journal(adapter, &journal);
    if (read == RENAME_NONE)
    {
        /* 保持中の意図の続きで記録が無いなら、名前だけで移動済みと推測しない（決定 5）。 */
        return resuming(attempt) ? RENAME_HALTED : start_rename(adapter, plan);
    }
    if (read != RENAME_COMPLETED)
    {
        return read;
    }
    enum rename_outcome outcome = rename_plan_equals(plan, rename_journal_rename(journal))
                                      ? resume_journal(adapter, journal)
                                      : RENAME_HALTED;
    rename_journal_destroy(journal);
    return outcome;
}

static enum rename_outcome recover_rename(struct persistence_adapter *_Nonnull adapter,
                                          struct rename_plan *_Nullable *_Nonnull finished)
{
    struct rename_journal *_Nullable journal = nullptr;
    enum rename_outcome read = read_journal(adapter, &journal);
    if (read != RENAME_COMPLETED)
    {
        return read;
    }
    /* 記録があって錠が無ければ生成の時点で断っているので、ここは持っている（決定 3 の補正）。 */
    enum rename_outcome outcome =
        adapter->lock == nullptr ? RENAME_UNLOCKED : resume_journal(adapter, journal);
    if (outcome == RENAME_COMPLETED)
    {
        *finished = rename_journal_take_rename(journal);
    }
    rename_journal_destroy(journal);
    return outcome;
}

/* data/.rename.json が無いと確かめられたら true。在る・照会できない・道を組めないなら false。 */
static bool journal_absent(const struct persistence_adapter *_Nonnull adapter)
{
    wchar_t journal[path_capacity];
    bool present = false;
    return compose(adapter, nullptr, journal_leaf, journal) && entry_exists(journal, &present) &&
           !present;
}

/* 同じ data/ を使うプロセスを 1 つに直列化する（決定 3 と 2026-09-16 の補正）。
 * 共有違反だけが起動の拒否で、アクセス拒否・読み取り専用・data/ の不在は錠無しの起動を許す。
 * ただし復旧すべき記録があるのに錠を取れないなら、復旧できないので起動しない。 */
static enum persistence_adapter_outcome acquire_lock(struct persistence_adapter *_Nonnull adapter)
{
    switch (data_lock_open(adapter->root, &adapter->lock))
    {
    case DATA_LOCK_ACQUIRED:
        return PERSISTENCE_ADAPTER_CREATED;
    case DATA_LOCK_IN_USE:
        return PERSISTENCE_ADAPTER_DATA_IN_USE;
    case DATA_LOCK_OUT_OF_MEMORY:
        return PERSISTENCE_ADAPTER_OUT_OF_MEMORY;
    case DATA_LOCK_UNAVAILABLE:
        return journal_absent(adapter) ? PERSISTENCE_ADAPTER_CREATED
                                       : PERSISTENCE_ADAPTER_RECOVERY_LOCKED;
    }
    return PERSISTENCE_ADAPTER_RECOVERY_LOCKED;
}

/* 通常の書込前に、錠を持つ data/ を用意する（ADR 0022 の決定 3 と 2026-10-09 の補正）。
 * data/ が無ければ作り、錠を持っていなければ取り、いま取ったときだけ記録が無いことを確かめる。
 * 復旧は起動時にしか走らないので、起動の後に他のプロセスが途中で止めた改名はここで断る。
 * 記録を拒否した錠は閉じ、次回も取得直後の確認を通す。作った空の data/ は残す。 */
static bool writable_data(struct persistence_adapter *_Nonnull adapter)
{
    if (!ensure_directory(adapter->root))
    {
        return false;
    }
    if (adapter->lock != nullptr)
    {
        return true;
    }
    struct data_lock *_Nullable lock = nullptr;
    if (data_lock_open(adapter->root, &lock) != DATA_LOCK_ACQUIRED)
    {
        return false;
    }
    if (!journal_absent(adapter))
    {
        data_lock_destroy(lock);
        return false;
    }
    adapter->lock = lock;
    return true;
}

/* data/<category>/ を作る（ADR 0039 の決定 10）。名前は呼ぶ側が検証済みで、道は compose の
 * 検査に従う。同名のディレクトリやファイルは OS が ERROR_ALREADY_EXISTS で拒むので上書きしない。
 * index.json は作らない（無ければ空の台帳として読む既存の経路）。 */
static enum persistence_outcome create_category(struct persistence_adapter *_Nonnull adapter,
                                                const char *_Nonnull category)
{
    wchar_t path[path_capacity];
    if (!compose(adapter, category, nullptr, path) || !writable_data(adapter))
    {
        return PERSISTENCE_UNWRITABLE;
    }
    if (CreateDirectoryW(path, nullptr))
    {
        return PERSISTENCE_STORED;
    }
    return GetLastError() == ERROR_ALREADY_EXISTS ? PERSISTENCE_NAME_TAKEN : PERSISTENCE_UNWRITABLE;
}

static enum recycle_readiness recycle_open_failure(DWORD error)
{
    if (error == ERROR_SHARING_VIOLATION)
    {
        return RECYCLE_BUSY;
    }
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
    {
        return RECYCLE_ABSENT;
    }
    return RECYCLE_FAILED;
}

/* Shell へはハンドルから解いた短い通常 DOS パスだけを渡す。親リンクと subst はここで解ける。 */
static bool recycle_path(HANDLE handle, wchar_t *_Nonnull out)
{
    wchar_t actual[path_capacity];
    DWORD count = GetFinalPathNameByHandleW(handle, actual, (DWORD)path_capacity,
                                            FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (count < 7 || count >= path_capacity || count - 4 >= MAX_PATH ||
        memcmp(actual, L"\\\\?\\", 4 * sizeof *actual) != 0 || actual[5] != L':' ||
        actual[6] != L'\\')
    {
        return false;
    }
    wchar_t root[] = {actual[4], L':', L'\\', L'\0'};
    if (GetDriveTypeW(root) != DRIVE_FIXED)
    {
        return false;
    }
    memcpy(out, actual + 4, (count - 4 + 1) * sizeof *out);
    return true;
}

static enum recycle_readiness recycle_prepare(const wchar_t *_Nonnull path, bool directory,
                                              wchar_t *_Nonnull out)
{
    /* BACKUP_SEMANTICS は意図しないディレクトリも開いて種類を明示的に拒むために付ける。 */
    HANDLE handle = CreateFileW(path, DELETE | FILE_READ_ATTRIBUTES, 0, nullptr, OPEN_EXISTING,
                                FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return recycle_open_failure(GetLastError());
    }
    FILE_ATTRIBUTE_TAG_INFO info;
    bool supported =
        GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &info, (DWORD)sizeof info) &&
        ((info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) == directory && not_link(handle) &&
        ntfs_volume(handle) && recycle_path(handle, out);
    CloseHandle(handle);
    return supported ? RECYCLE_READY : RECYCLE_UNAVAILABLE;
}

static enum trash_outcome recycle_refusal(enum recycle_readiness readiness)
{
    switch (readiness)
    {
    case RECYCLE_READY:
        return TRASH_FAILED; /* 準備だけで移動成功を返さない。 */
    case RECYCLE_ABSENT:
        return TRASH_ABSENT;
    case RECYCLE_UNAVAILABLE:
        return TRASH_UNAVAILABLE;
    case RECYCLE_BUSY:
        return TRASH_BUSY;
    case RECYCLE_FAILED:
        return TRASH_FAILED;
    }
}

/* 1 対象を確かめて送る唯一の経路。カテゴリの孤立履歴もこの関数を使う（ADR 0040）。 */
static enum trash_outcome recycle_entry(const wchar_t *_Nonnull path, bool directory)
{
    wchar_t actual[MAX_PATH];
    enum recycle_readiness readiness = recycle_prepare(path, directory, actual);
    if (readiness != RECYCLE_READY)
    {
        return recycle_refusal(readiness);
    }
    return recycle_item_send(actual);
}

static enum trash_outcome trash_note(struct persistence_adapter *_Nonnull adapter,
                                     const char *_Nonnull category, const char *_Nonnull note)
{
    if (adapter->lock == nullptr || !journal_absent(adapter))
    {
        return TRASH_FAILED;
    }
    wchar_t md[path_capacity];
    wchar_t history[path_capacity];
    wchar_t actual[MAX_PATH];
    if (!compose_note_path(adapter, category, note, md) ||
        !compose_history_note(adapter, category, note, history))
    {
        return TRASH_UNAVAILABLE;
    }
    enum recycle_readiness readiness = recycle_prepare(md, false, actual);
    if (readiness != RECYCLE_READY && readiness != RECYCLE_ABSENT)
    {
        return recycle_refusal(readiness);
    }
    enum trash_outcome archived = recycle_entry(history, true);
    if (archived != TRASH_TRASHED && archived != TRASH_ABSENT)
    {
        return archived;
    }
    if (readiness == RECYCLE_ABSENT)
    {
        return TRASH_ABSENT;
    }
    enum trash_outcome sent = recycle_entry(md, false);
    return sent == TRASH_TRASHED ? TRASH_TRASHED : TRASH_FAILED;
}

/* 保持した category は READ 共有なので、名前による列挙が成立する。終端エラーも確かめる。 */
static enum category_contents listed_category_contents(HANDLE find,
                                                       WIN32_FIND_DATAW *_Nonnull entry)
{
    enum category_contents contents = CATEGORY_CONTENTS_EMPTY;
    do
    {
        if (wcscmp(entry->cFileName, L".") == 0 || wcscmp(entry->cFileName, L"..") == 0)
        {
            continue;
        }
        if (wcscmp(entry->cFileName, L"index.json") != 0)
        {
            FindClose(find);
            return CATEGORY_CONTENTS_OTHER;
        }
        contents = CATEGORY_CONTENTS_INDEX;
    } while (FindNextFileW(find, entry));
    DWORD error = GetLastError();
    FindClose(find);
    return error == ERROR_NO_MORE_FILES ? contents : CATEGORY_CONTENTS_UNREADABLE;
}

static enum category_contents category_contents_at(const wchar_t *_Nonnull path)
{
    wchar_t pattern[path_capacity];
    size_t length = 0;
    if (!append_units(pattern, &length, path, wide_length(path)) ||
        !append_units(pattern, &length, L"\\*", 2))
    {
        return CATEGORY_CONTENTS_UNREADABLE;
    }
    WIN32_FIND_DATAW entry;
    HANDLE find = FindFirstFileW(pattern, &entry);
    if (find == INVALID_HANDLE_VALUE)
    {
        return GetLastError() == ERROR_FILE_NOT_FOUND ? CATEGORY_CONTENTS_EMPTY
                                                      : CATEGORY_CONTENTS_UNREADABLE;
    }
    return listed_category_contents(find, &entry);
}

static bool category_entry_allowed(HANDLE handle, bool directory)
{
    FILE_ATTRIBUTE_TAG_INFO info;
    return GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &info, (DWORD)sizeof info) &&
           ((info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) == directory &&
           (directory || (info.FileAttributes & FILE_ATTRIBUTE_READONLY) == 0) && not_link(handle);
}

/* index と空 category だけが呼ぶ。再帰処理と名前による再 open は無い。 */
static bool accept_category_disposition(HANDLE handle)
{
    FILE_DISPOSITION_INFO disposition = {.DeleteFile = TRUE};
    return SetFileInformationByHandle(handle, FileDispositionInfo, &disposition,
                                      (DWORD)sizeof disposition) != 0;
}

static enum trash_outcome
recycle_category_history(const struct persistence_adapter *_Nonnull adapter,
                         const char *_Nonnull category)
{
    wchar_t history[path_capacity];
    if (!compose_history_category(adapter, category, history))
    {
        return TRASH_FAILED;
    }
    return recycle_entry(history, true);
}

static enum category_remove_outcome
finish_category_removal(const struct persistence_adapter *_Nonnull adapter,
                        const char *_Nonnull category, HANDLE directory, HANDLE index)
{
    enum trash_outcome recycled = recycle_category_history(adapter, category);
    enum category_remove_outcome outcome = recycled == TRASH_TRASHED || recycled == TRASH_ABSENT
                                               ? CATEGORY_REMOVE_REMOVED
                                               : CATEGORY_REMOVE_HISTORY_NOT_RECYCLED;
    if (outcome == CATEGORY_REMOVE_REMOVED && index != INVALID_HANDLE_VALUE &&
        !accept_category_disposition(index))
    {
        outcome = CATEGORY_REMOVE_FAILED;
    }
    if (index != INVALID_HANDLE_VALUE && !CloseHandle(index))
    {
        outcome = CATEGORY_REMOVE_FAILED;
    }
    if (outcome == CATEGORY_REMOVE_REMOVED && !accept_category_disposition(directory))
    {
        outcome = CATEGORY_REMOVE_FAILED;
    }
    if (!CloseHandle(directory))
    {
        outcome = CATEGORY_REMOVE_FAILED;
    }
    return outcome;
}

static HANDLE inspect_category_index(const struct persistence_adapter *_Nonnull adapter,
                                     const char *_Nonnull category)
{
    wchar_t metadata[path_capacity];
    if (!compose(adapter, category, L"index.json", metadata))
    {
        return INVALID_HANDLE_VALUE;
    }
    HANDLE index = open_entry(metadata, DELETE | FILE_READ_ATTRIBUTES, false);
    if (index == INVALID_HANDLE_VALUE)
    {
        return index;
    }
    if (!category_entry_allowed(index, false))
    {
        CloseHandle(index);
        return INVALID_HANDLE_VALUE;
    }
    return index;
}

static enum category_remove_outcome
remove_open_category(const struct persistence_adapter *_Nonnull adapter,
                     const char *_Nonnull category, const wchar_t *_Nonnull path, HANDLE directory)
{
    if (!category_entry_allowed(directory, true))
    {
        CloseHandle(directory);
        return CATEGORY_REMOVE_FAILED;
    }
    enum category_contents contents = category_contents_at(path);
    if (contents == CATEGORY_CONTENTS_UNREADABLE)
    {
        CloseHandle(directory);
        return CATEGORY_REMOVE_FAILED;
    }
    if (contents == CATEGORY_CONTENTS_OTHER)
    {
        CloseHandle(directory);
        return CATEGORY_REMOVE_HAS_FILES;
    }
    HANDLE index = INVALID_HANDLE_VALUE;
    if (contents == CATEGORY_CONTENTS_INDEX)
    {
        index = inspect_category_index(adapter, category);
        if (index == INVALID_HANDLE_VALUE)
        {
            CloseHandle(directory);
            return CATEGORY_REMOVE_FAILED;
        }
    }
    return finish_category_removal(adapter, category, directory, index);
}

static enum category_remove_outcome remove_category(struct persistence_adapter *_Nonnull adapter,
                                                    const char *_Nonnull category)
{
    wchar_t path[path_capacity];
    if (adapter->lock == nullptr || !journal_absent(adapter) ||
        !compose(adapter, category, nullptr, path))
    {
        return CATEGORY_REMOVE_FAILED;
    }
    HANDLE directory = open_entry(path, DELETE | FILE_READ_ATTRIBUTES, true);
    if (directory != INVALID_HANDLE_VALUE)
    {
        return remove_open_category(adapter, category, path, directory);
    }
    DWORD error = GetLastError();
    if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
    {
        return CATEGORY_REMOVE_FAILED;
    }
    enum trash_outcome recycled = recycle_category_history(adapter, category);
    return recycled == TRASH_TRASHED || recycled == TRASH_ABSENT
               ? CATEGORY_REMOVE_ABSENT
               : CATEGORY_REMOVE_HISTORY_NOT_RECYCLED;
}

/* ADR0119 の決定 6: 依頼のファイルの置き場は data/.requests（`.` 始まりなのでカテゴリの走査には
 * 出ない）。 */
static enum request_outcome take_open_request(struct persistence_adapter *_Nonnull adapter,
                                              char *_Nonnull buffer, size_t capacity,
                                              size_t *_Nonnull length)
{
    wchar_t folder[path_capacity];
    if (!compose(adapter, nullptr, L".requests", folder))
        return REQUEST_NONE;
    return request_file_take(folder, buffer, capacity, length);
}

/* #1381 / ADR0125: 在るものだけをシェルへ渡す。ノートはファイル、カテゴリはフォルダーであること。
 * シェルの道の項目（ILCreateFromPathW）は長いパスの前置きを受けないので、普通の道にして渡す。 */
static enum reveal_outcome reveal(struct persistence_adapter *_Nonnull adapter,
                                  const char *_Nonnull category, const char *_Nullable note)
{
    wchar_t leaf[MAX_PATH];
    wchar_t path[path_capacity];
    if (note != nullptr && !note_leaf(note, leaf, MAX_PATH))
        return REVEAL_UNAVAILABLE;
    if (!compose(adapter, category, note != nullptr ? leaf : nullptr, path))
        return REVEAL_UNAVAILABLE;
    DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return REVEAL_ABSENT;
    bool folder = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (folder != (note == nullptr))
        return REVEAL_ABSENT;
    wchar_t shown[path_capacity];
    if (!storage_native_path_regular(path, shown))
        return REVEAL_UNAVAILABLE;
    return note != nullptr ? shell_reveal_select(shown) : shell_reveal_open(shown);
}

struct persistence_port persistence_adapter_port(struct persistence_adapter *_Nonnull adapter)
{
    struct persistence_port port = {
        .adapter = adapter,
        .scan_categories = scan_categories,
        .scan_notes = scan_notes,
        .read_category_ledger = read_category_ledger,
        .write_category_ledger = write_category_ledger,
        .read_settings = read_settings,
        .write_settings = write_settings,
        .read_bookmarks = read_bookmarks,
        .write_bookmarks = write_bookmarks,
        .read_note = read_note,
        .read_note_times = read_note_times,
        .store_note = store_note,
        .read_history = read_history,
        .read_history_times = read_history_times,
        .create_note = create_note,
        .create_category = create_category,
        .remove_category = remove_category,
        .trash_note = trash_note,
        .move_note = move_note,
        .apply_rename = apply_rename,
        .recover_rename = recover_rename,
        .read_note_ledger = read_note_ledger,
        .write_note_ledger = write_note_ledger,
        .reveal = reveal,
        .take_open_request = take_open_request,
    };
    return port;
}

void persistence_adapter_destroy(struct persistence_adapter *_Nullable adapter)
{
    if (adapter != nullptr && adapter->lock != nullptr)
    {
        /* 錠のファイルは残してよい。所有は OS のハンドルで判定する（ADR 0022 の決定 3）。 */
        data_lock_destroy(adapter->lock);
    }
    free(adapter);
}
