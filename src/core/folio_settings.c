#include "folio_settings.h"

#include "caret_glide.h"
#include "json_reader.h"
#include "json_writer.h"

#include <stdlib.h>
#include <string.h>

struct folio_settings
{
    bool number;
    bool minimap;
    bool motion;
    bool note_header;
    bool outline;
    struct caret_effects caret;
    enum note_order order;
    enum folio_theme_choice theme;
    enum folio_language language;
};

constexpr uint32_t settings_version = 10;
constexpr uint32_t settings_version_9 = 9;
constexpr uint32_t settings_version_8 = 8;
constexpr uint32_t settings_version_7 = 7;
constexpr uint32_t settings_version_6 = 6;
constexpr uint32_t settings_version_5 = 5;
constexpr uint32_t settings_version_4 = 4;
constexpr uint32_t settings_version_1 = 1;
constexpr uint32_t settings_version_2 = 2;
constexpr uint32_t settings_version_3 = 3;

/* language の語（ADR 0032 の決定 1）。網羅は CNF-009 が守る。
 * BCP 47 の綴りをそのまま持つ（`zh-Hans` の大文字は形のうち）。表の外の語は MALFORMED。 */
static const char *_Nonnull const order_names[] = {
    [NOTE_ORDER_MANUAL] = "manual",
    [NOTE_ORDER_FAVORITES_FIRST] = "favorites_first",
};

static const char *_Nonnull const language_names[] = {
    [FOLIO_LANGUAGE_JA] = "ja",
    [FOLIO_LANGUAGE_EN] = "en",
    [FOLIO_LANGUAGE_ZH_HANS] = "zh-Hans",
};

/* 決めた値を持つ設定を作る。既定値と複製が共有する唯一の確保点（ARC-001）。
 * **値は struct のまま受ける**ので、キーが増えても引数は 2 つのままである（ADR 0032 の決定 1）。 */
static enum folio_settings_outcome create(const struct folio_settings *_Nonnull values,
                                          struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings *_Nullable settings = calloc(1, sizeof *settings);
    if (settings == nullptr)
    {
        return FOLIO_SETTINGS_OUT_OF_MEMORY;
    }
    *settings = *values;
    *out = settings;
    return FOLIO_SETTINGS_READY;
}

/* ファイルが無いときと、解析を始めるときの初期値。既定値を書く場所はここだけである。 */
static struct folio_settings defaults(void)
{
    struct folio_settings values = {
        .number = false,
        .minimap = true,
        .motion = true,
        .note_header = true,
        .outline = false,
        .caret = {.motion = false, .duration = caret_glide_time_default, .sparks = false},
        .order = NOTE_ORDER_FAVORITES_FIRST,
        .theme = FOLIO_THEME_CHOICE_SYSTEM,
        .language = FOLIO_LANGUAGE_JA};
    return values;
}

enum folio_settings_outcome folio_settings_default(struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings values = defaults();
    return create(&values, out);
}

enum folio_settings_outcome
folio_settings_with_number(const struct folio_settings *_Nonnull settings, bool number,
                           struct folio_settings *_Nullable *_Nonnull out)
{
    /* 元の設定を写してから number だけを変える。写す値が増えても写す場所はここだけである。 */
    struct folio_settings values = *settings;
    values.number = number;
    return create(&values, out);
}

enum folio_settings_outcome
folio_settings_with_minimap(const struct folio_settings *_Nonnull settings, bool minimap,
                            struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings values = *settings;
    values.minimap = minimap;
    return create(&values, out);
}

enum folio_settings_outcome
folio_settings_with_motion(const struct folio_settings *_Nonnull settings, bool motion,
                           struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings values = *settings;
    values.motion = motion;
    return create(&values, out);
}

enum folio_settings_outcome
folio_settings_with_note_header(const struct folio_settings *_Nonnull settings, bool note_header,
                                struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings values = *settings;
    values.note_header = note_header;
    return create(&values, out);
}

enum folio_settings_outcome
folio_settings_with_outline(const struct folio_settings *_Nonnull settings, bool outline,
                            struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings values = *settings;
    values.outline = outline;
    return create(&values, out);
}

enum folio_settings_outcome
folio_settings_with_caret(const struct folio_settings *_Nonnull settings,
                          struct caret_effects caret,
                          struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings values = *settings;
    values.caret = caret;
    values.caret.duration = caret_glide_time_clamped(caret.duration);
    return create(&values, out);
}

struct caret_effects folio_settings_caret(const struct folio_settings *_Nonnull settings)
{
    return settings->caret;
}

enum folio_settings_outcome
folio_settings_with_theme(const struct folio_settings *_Nonnull settings,
                          enum folio_theme_choice theme,
                          struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings values = *settings;
    values.theme = theme;
    return create(&values, out);
}

enum folio_settings_outcome
folio_settings_with_language(const struct folio_settings *_Nonnull settings,
                             enum folio_language language,
                             struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings values = *settings;
    values.language = language;
    return create(&values, out);
}

static bool expect_key(struct json_reader *_Nonnull reader, const char *_Nonnull key)
{
    return json_reader_next(reader) == JSON_TOKEN_KEY &&
           json_reader_text_length(reader) == strlen(key) &&
           strcmp(json_reader_text(reader), key) == 0;
}

static bool read_boolean(struct json_reader *_Nonnull reader, bool *_Nonnull value)
{
    enum json_token flag = json_reader_next(reader);
    if (flag != JSON_TOKEN_TRUE && flag != JSON_TOKEN_FALSE)
    {
        return false;
    }
    *value = flag == JSON_TOKEN_TRUE;
    return true;
}

static bool read_theme(struct json_reader *_Nonnull reader, uint32_t version,
                       enum folio_theme_choice *_Nonnull value)
{
    if (json_reader_next(reader) != JSON_TOKEN_STRING)
    {
        return false;
    }
    const char *_Nonnull text = json_reader_text(reader);
    if (folio_theme_choice_parse(text, json_reader_text_length(reader), value) !=
        FOLIO_THEME_LOOKUP_FOUND)
    {
        return false;
    }
    /* Old schemas retain their three-word vocabulary; only version 4 expands it. */
    return version >= settings_version_4 || *value <= FOLIO_THEME_CHOICE_DARK;
}

static bool read_language(struct json_reader *_Nonnull reader, enum folio_language *_Nonnull value)
{
    if (json_reader_next(reader) != JSON_TOKEN_STRING)
    {
        return false;
    }
    const char *_Nonnull text = json_reader_text(reader);
    for (size_t item = 0; item < sizeof language_names / sizeof language_names[0]; ++item)
    {
        if (json_reader_text_length(reader) == strlen(language_names[item]) &&
            strcmp(text, language_names[item]) == 0)
        {
            *value = (enum folio_language)item;
            return true;
        }
    }
    return false;
}

static bool read_order(struct json_reader *_Nonnull reader, enum note_order *_Nonnull value)
{
    if (json_reader_next(reader) != JSON_TOKEN_STRING)
        return false;
    for (size_t item = 0; item < sizeof order_names / sizeof order_names[0]; ++item)
    {
        if (json_reader_text_length(reader) == strlen(order_names[item]) &&
            strcmp(json_reader_text(reader), order_names[item]) == 0)
        {
            *value = (enum note_order)item;
            return true;
        }
    }
    return false;
}

/* 真偽値のキーを 1 つ読む（`"<key>": <bool>`）。 */
static bool read_flag(struct json_reader *_Nonnull reader, const char *_Nonnull key,
                      bool *_Nonnull value)
{
    return expect_key(reader, key) && read_boolean(reader, value);
}

/* 版 9 から足したキャレットの 3 つ。時間は範囲の中の整数だけを受ける。 */
static bool read_caret(struct json_reader *_Nonnull reader, struct caret_effects *_Nonnull caret)
{
    if (!read_flag(reader, "caret_motion", &caret->motion) ||
        !expect_key(reader, "caret_motion_time") || json_reader_next(reader) != JSON_TOKEN_UNSIGNED)
        return false;
    uint32_t duration = json_reader_unsigned(reader);
    if (duration < caret_glide_time_minimum || duration > caret_glide_time_maximum)
        return false;
    caret->duration = duration;
    return read_flag(reader, "caret_sparks", &caret->sparks);
}

/* 版 9 から足してきたキー（キャレットの 3 つ・見出しの欄）。read_options の続き。 */
static bool read_later_options(struct json_reader *_Nonnull reader,
                               struct folio_settings *_Nonnull values, uint32_t version)
{
    if (version >= settings_version_9 && !read_caret(reader, &values->caret))
        return false;
    return version < settings_version || read_flag(reader, "outline", &values->outline);
}

/* 版 5 から足してきたキー。足した順が文書の中の順である。 */
static bool read_options(struct json_reader *_Nonnull reader,
                         struct folio_settings *_Nonnull values, uint32_t version)
{
    if (version >= settings_version_5 && !read_flag(reader, "minimap", &values->minimap))
        return false;
    if (version >= settings_version_6 &&
        (!expect_key(reader, "note_order") || !read_order(reader, &values->order)))
        return false;
    if (version >= settings_version_7 && !read_flag(reader, "motion", &values->motion))
        return false;
    if (version >= settings_version_8 && !read_flag(reader, "note_header", &values->note_header))
        return false;
    return read_later_options(reader, values, version);
}

static bool document_end(struct json_reader *_Nonnull reader)
{
    return json_reader_next(reader) == JSON_TOKEN_OBJECT_END &&
           json_reader_next(reader) == JSON_TOKEN_END;
}

/* 版 1 の本体（`"number": <bool>` まで）。theme と language は既定値のまま現行版へ移す。 */
static enum folio_settings_outcome parse_version_1(struct json_reader *_Nonnull reader,
                                                   struct folio_settings *_Nonnull values)
{
    if (!expect_key(reader, "number") || !read_boolean(reader, &values->number) ||
        !document_end(reader))
    {
        return FOLIO_SETTINGS_MALFORMED;
    }
    return FOLIO_SETTINGS_READY;
}

/* 版 2 の本体（`"number": <bool>, "theme": "…"` まで）。language は既定値のまま現行版へ移す。 */
static enum folio_settings_outcome parse_version_2(struct json_reader *_Nonnull reader,
                                                   struct folio_settings *_Nonnull values)
{
    if (!expect_key(reader, "number") || !read_boolean(reader, &values->number) ||
        !expect_key(reader, "theme") || !read_theme(reader, settings_version_2, &values->theme) ||
        !document_end(reader))
    {
        return FOLIO_SETTINGS_MALFORMED;
    }
    return FOLIO_SETTINGS_READY;
}

/* 版 3 以降の本体（`"number", "theme", "language"` と、版ごとに足したキー）。順序も形のうち（ADR
 * 0032 の決定 1）。 */
static enum folio_settings_outcome parse_localized(struct json_reader *_Nonnull reader,
                                                   struct folio_settings *_Nonnull values,
                                                   uint32_t version)
{
    if (!expect_key(reader, "number") || !read_boolean(reader, &values->number) ||
        !expect_key(reader, "theme") || !read_theme(reader, version, &values->theme) ||
        !expect_key(reader, "language") || !read_language(reader, &values->language) ||
        !read_options(reader, values, version) || !document_end(reader))
    {
        return FOLIO_SETTINGS_MALFORMED;
    }
    return FOLIO_SETTINGS_READY;
}

/* 先頭の `{"version": <n>` だけを読み、その版の本体の解析へ渡す（決定 1）。 */
static enum folio_settings_outcome parse_document(struct json_reader *_Nonnull reader,
                                                  struct folio_settings *_Nonnull values)
{
    if (json_reader_next(reader) != JSON_TOKEN_OBJECT_BEGIN || !expect_key(reader, "version") ||
        json_reader_next(reader) != JSON_TOKEN_UNSIGNED)
    {
        return FOLIO_SETTINGS_MALFORMED;
    }
    uint32_t version = json_reader_unsigned(reader);
    if (version == settings_version_1)
    {
        return parse_version_1(reader, values);
    }
    if (version == settings_version_2)
    {
        return parse_version_2(reader, values);
    }
    if (version >= settings_version_3 && version <= settings_version)
    {
        return parse_localized(reader, values, version);
    }
    return FOLIO_SETTINGS_UNSUPPORTED_VERSION;
}

enum folio_settings_outcome folio_settings_parse(const char *_Nonnull text, size_t length,
                                                 struct folio_settings *_Nullable *_Nonnull out)
{
    struct json_reader *_Nullable reader = nullptr;
    if (json_reader_create(text, length, &reader) != JSON_READER_CREATED)
    {
        return FOLIO_SETTINGS_OUT_OF_MEMORY;
    }
    struct folio_settings values = defaults();
    enum folio_settings_outcome outcome = parse_document(reader, &values);
    json_reader_destroy(reader);
    if (outcome != FOLIO_SETTINGS_READY)
    {
        return outcome;
    }
    return create(&values, out);
}

void folio_settings_write(const struct folio_settings *_Nonnull settings,
                          struct json_writer *_Nonnull writer)
{
    json_writer_object_begin(writer);
    json_writer_key(writer, "version");
    json_writer_unsigned(writer, settings_version);
    json_writer_key(writer, "number");
    json_writer_boolean(writer, settings->number);
    json_writer_key(writer, "theme");
    json_writer_string(writer, folio_theme_choice_name(settings->theme));
    json_writer_key(writer, "language");
    json_writer_string(writer, language_names[settings->language]);
    json_writer_key(writer, "minimap");
    json_writer_boolean(writer, settings->minimap);
    json_writer_key(writer, "note_order");
    json_writer_string(writer, order_names[settings->order]);
    json_writer_key(writer, "motion");
    json_writer_boolean(writer, settings->motion);
    json_writer_key(writer, "note_header");
    json_writer_boolean(writer, settings->note_header);
    json_writer_key(writer, "caret_motion");
    json_writer_boolean(writer, settings->caret.motion);
    json_writer_key(writer, "caret_motion_time");
    json_writer_unsigned(writer, settings->caret.duration);
    json_writer_key(writer, "caret_sparks");
    json_writer_boolean(writer, settings->caret.sparks);
    json_writer_key(writer, "outline");
    json_writer_boolean(writer, settings->outline);
    json_writer_object_end(writer);
}

bool folio_settings_number(const struct folio_settings *_Nonnull settings)
{
    return settings->number;
}

bool folio_settings_minimap(const struct folio_settings *_Nonnull settings)
{
    return settings->minimap;
}

bool folio_settings_motion(const struct folio_settings *_Nonnull settings)
{
    return settings->motion;
}

bool folio_settings_note_header(const struct folio_settings *_Nonnull settings)
{
    return settings->note_header;
}

bool folio_settings_outline(const struct folio_settings *_Nonnull settings)
{
    return settings->outline;
}

enum folio_theme_choice folio_settings_theme(const struct folio_settings *_Nonnull settings)
{
    return settings->theme;
}

enum folio_language folio_settings_language(const struct folio_settings *_Nonnull settings)
{
    return settings->language;
}

enum note_order folio_settings_note_order(const struct folio_settings *_Nonnull settings)
{
    return settings->order;
}

enum folio_settings_outcome
folio_settings_with_note_order(const struct folio_settings *_Nonnull settings,
                               enum note_order order,
                               struct folio_settings *_Nullable *_Nonnull out)
{
    struct folio_settings values = *settings;
    values.order = order;
    return create(&values, out);
}

void folio_settings_destroy(struct folio_settings *_Nullable settings)
{
    free(settings);
}
