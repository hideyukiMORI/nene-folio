/* core の folio_settings（ADR 0025・ADR 0031 の決定 1・2・ADR 0032 の決定 1）。
 * 版 1・版 2 からの移行・版 3 の往復・既定値・拒む形・未知の版と、folio_theme_choice_resolve の
 * 6 通り・folio_language_count の一致・ui_font_face と ui_font_fallback_face の 3 値・
 * ui_font_pick の 3 段を確かめる。 */
#include "allocation_probe.h"
#include "folio_language.h"
#include "folio_settings.h"
#include "folio_theme.h"
#include "json_writer.h"
#include "ui_font.h"
#include "unit_tests.h"

#include <string.h>

static const char *const version_one = "{\n  \"version\": 1,\n  \"number\": true\n}";
static const char *const version_two =
    "{\n  \"version\": 2,\n  \"number\": true,\n  \"theme\": \"dark\"\n}";
static const char *const version_three = "{\n  \"version\": 3,\n  \"number\": true,\n  "
                                         "\"theme\": \"dark\",\n  \"language\": \"en\"\n}";

static void expect_refusal(const char *_Nonnull text, enum folio_settings_outcome expected,
                           const char *_Nonnull description)
{
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(text, strlen(text), &settings) == expected, description);
    require(settings == nullptr, "a refused document leaves no settings");
}

static void verify_default(void)
{
    struct folio_settings *settings = nullptr;
    require(folio_settings_default(&settings) == FOLIO_SETTINGS_READY, "the default is available");
    require(!folio_settings_number(settings), "the default hides the line numbers");
    require(folio_settings_theme(settings) == FOLIO_THEME_CHOICE_SYSTEM,
            "the default follows the operating system");
    require(folio_settings_language(settings) == FOLIO_LANGUAGE_JA,
            "the default language is Japanese");
    folio_settings_destroy(settings);
}

void run_bom_settings_tests(void)
{
    const char *raw = "\xEF\xBB\xBF\xEF\xBB\xBF"
                      "{\"version\":3,\"number\":true,\"theme\":\"dark\",\"language\":\"en\"}";
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(raw + 3, strlen(raw) - 3, &settings) == FOLIO_SETTINGS_READY &&
                folio_settings_number(settings) &&
                folio_settings_language(settings) == FOLIO_LANGUAGE_EN,
            "settings codec accepts one signature");
    struct folio_settings *out = settings;
    require(folio_settings_parse(raw, strlen(raw), &out) == FOLIO_SETTINGS_MALFORMED &&
                out == settings,
            "settings codec rejects two signatures without replacing out");
    folio_settings_destroy(settings);
}

/* 言語の数の正本は列挙で、folio_language_count はそれと一致する（ADR 0032 の決定 1）。 */
static void verify_language_count(void)
{
    require(folio_language_count == 3, "three languages");
    require(folio_language_count == (size_t)FOLIO_LANGUAGE_ZH_HANS + 1,
            "the count follows the last value of the enumeration");
}

/* face は印字できる ASCII で、RTF の fonttbl にも LOGFONT にもそのまま入る
 * （ADR 0032 の決定 4）。 */
static void expect_face_text(const char *_Nonnull face)
{
    require(face[0] != 0, "every language has a face");
    for (size_t at = 0; face[at] != 0; ++at)
    {
        unsigned char byte = (unsigned char)face[at];
        require(byte >= 0x20 && byte < 0x7F, "the face name is printable ASCII");
        require(byte != '{' && byte != '}' && byte != '\\' && byte != ';',
                "the face name carries no RTF control characters");
    }
    require(strlen(face) < 32, "the face name fits LF_FACESIZE");
}

/* 同梱の face と OS の退避の face の 2 つの表（ADR 0036 の決定 4）。 */
static void verify_font_faces(void)
{
    for (size_t index = 0; index < folio_language_count; ++index)
    {
        expect_face_text(ui_font_face((enum folio_language)index));
        expect_face_text(ui_font_fallback_face((enum folio_language)index));
    }
    require(same_text(ui_font_face(FOLIO_LANGUAGE_JA), "Noto Sans JP"), "Japanese is bundled");
    require(same_text(ui_font_face(FOLIO_LANGUAGE_EN), "Noto Sans JP"), "English is bundled");
    require(same_text(ui_font_face(FOLIO_LANGUAGE_ZH_HANS), "Noto Sans SC"),
            "simplified Chinese is bundled");
    require(same_text(ui_font_fallback_face(FOLIO_LANGUAGE_JA),
                      ui_font_fallback_face(FOLIO_LANGUAGE_EN)),
            "Japanese and English share a fallback (Segoe UI carries no CJK)");
    require(same_text(ui_font_fallback_face(FOLIO_LANGUAGE_JA), "Yu Gothic UI"),
            "the Japanese fallback is Yu Gothic UI");
    require(same_text(ui_font_fallback_face(FOLIO_LANGUAGE_ZH_HANS), "Microsoft YaHei UI"),
            "simplified Chinese has its own fallback");
}

/* 同梱 → その言語の退避 → 日本語の退避の 3 段（ADR 0036 の決定 4）。 */
static void verify_font_pick(void)
{
    for (size_t index = 0; index < folio_language_count; ++index)
    {
        enum folio_language language = (enum folio_language)index;
        require(ui_font_pick(language, true, true) == ui_font_face(language),
                "the bundled face comes first");
        require(ui_font_pick(language, true, false) == ui_font_face(language),
                "the bundled face does not need the fallback");
        require(ui_font_pick(language, false, true) == ui_font_fallback_face(language),
                "without the bundle the fallback of the language is next");
        require(ui_font_pick(language, false, false) == ui_font_fallback_face(FOLIO_LANGUAGE_JA),
                "the Japanese fallback is last");
    }
    /* #1217: 等幅は、同梱の IBM Plex Mono → Windows の Consolas の 2 段。 */
    expect_face_text(ui_font_mono_face());
    expect_face_text(ui_font_mono_fallback_face());
    require(same_text(ui_font_mono_face(), "IBM Plex Mono"), "the bundled monospace face");
    require(same_text(ui_font_mono_fallback_face(), "Consolas"), "the monospace fallback");
    require(ui_font_mono_pick(true) == ui_font_mono_face(), "the bundled monospace face is first");
    require(ui_font_mono_pick(false) == ui_font_mono_fallback_face(),
            "without the bundle the monospace fallback is used");
    require(ui_font_mono_size(11, true) == 10 && ui_font_mono_size(13, true) == 12,
            "the bundled monospace face is used one size down");
    require(ui_font_mono_size(11, false) == 11 && ui_font_mono_size(13, false) == 13,
            "the fallback keeps the size the layout was made for");
}

/* 書いた文書をもう一度読んで同じ値になるか（キーの順序と整形も版 3 の形のまま）。 */
static void verify_round_trip(bool number, enum folio_theme_choice theme,
                              enum folio_language language, bool minimap)
{
    struct folio_settings *settings = nullptr;
    require(folio_settings_default(&settings) == FOLIO_SETTINGS_READY, "default");
    struct folio_settings *mapped = nullptr;
    require(folio_settings_with_minimap(settings, minimap, &mapped) == FOLIO_SETTINGS_READY &&
                folio_settings_minimap(settings),
            "derived map leaves original preference unchanged");
    folio_settings_destroy(settings);
    settings = mapped;
    struct folio_settings *numbered = nullptr;
    require(folio_settings_with_number(settings, number, &numbered) == FOLIO_SETTINGS_READY,
            "a derived copy carries the new value");
    folio_settings_destroy(settings);
    struct folio_settings *themed = nullptr;
    require(folio_settings_with_theme(numbered, theme, &themed) == FOLIO_SETTINGS_READY,
            "a derived copy carries the new theme");
    require(folio_settings_number(numbered) == number && folio_settings_number(themed) == number,
            "with_theme keeps the other value");
    folio_settings_destroy(numbered);
    struct folio_settings *changed = nullptr;
    require(folio_settings_with_language(themed, language, &changed) == FOLIO_SETTINGS_READY,
            "a derived copy carries the new language");
    require(folio_settings_theme(themed) == theme && folio_settings_theme(changed) == theme &&
                folio_settings_language(themed) == FOLIO_LANGUAGE_JA,
            "with_language keeps the other values and leaves the original alone");
    folio_settings_destroy(themed);
    require(folio_settings_number(changed) == number && folio_settings_theme(changed) == theme &&
                folio_settings_language(changed) == language,
            "the copy holds the asked values");
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "writer");
    folio_settings_write(changed, writer);
    folio_settings_destroy(changed);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "the document is complete");
    struct folio_settings *reread = nullptr;
    require(folio_settings_parse(json_writer_text(writer), json_writer_length(writer), &reread) ==
                FOLIO_SETTINGS_READY,
            "what was written parses back");
    require(folio_settings_number(reread) == number && folio_settings_theme(reread) == theme &&
                folio_settings_language(reread) == language &&
                folio_settings_minimap(reread) == minimap,
            "the values survive the round trip");
    folio_settings_destroy(reread);
    json_writer_destroy(writer);
}

/* 旧版を読んで書き戻すと版 3 になり、足りないキーには既定値が入る（移行・決定 1）。 */
static void expect_migration(const char *_Nonnull text, const char *_Nonnull description)
{
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(text, strlen(text), &settings) == FOLIO_SETTINGS_READY,
            description);
    require(folio_settings_number(settings) &&
                folio_settings_language(settings) == FOLIO_LANGUAGE_JA,
            "an older version keeps number and gains the default language");
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "writer");
    folio_settings_write(settings, writer);
    folio_settings_destroy(settings);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "the document is complete");
    require(strstr(json_writer_text(writer), "\"version\": 10") != nullptr &&
                strstr(json_writer_text(writer), "\"language\": \"ja\"") != nullptr,
            "writing always produces version 10");
    json_writer_destroy(writer);
}

static void verify_migration(void)
{
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(version_one, strlen(version_one), &settings) ==
                FOLIO_SETTINGS_READY,
            "version 1 is still accepted");
    require(folio_settings_theme(settings) == FOLIO_THEME_CHOICE_SYSTEM,
            "version 1 gains the default theme");
    folio_settings_destroy(settings);
    expect_migration(version_one, "version 1 still parses");
    expect_migration(version_two, "version 2 still parses");
}

static void expect_language(const char *_Nonnull text, enum folio_language language,
                            const char *_Nonnull description)
{
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(text, strlen(text), &settings) == FOLIO_SETTINGS_READY &&
                folio_settings_language(settings) == language,
            description);
    folio_settings_destroy(settings);
}

static void verify_parse(void)
{
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(version_three, strlen(version_three), &settings) ==
                FOLIO_SETTINGS_READY,
            "version 3 is accepted");
    require(folio_settings_number(settings) &&
                folio_settings_theme(settings) == FOLIO_THEME_CHOICE_DARK &&
                folio_settings_language(settings) == FOLIO_LANGUAGE_EN,
            "the stored values are read back");
    folio_settings_destroy(settings);
    require(folio_settings_parse(version_two, strlen(version_two), &settings) ==
                FOLIO_SETTINGS_READY,
            "version 2 is accepted");
    require(folio_settings_theme(settings) == FOLIO_THEME_CHOICE_DARK,
            "the version 2 theme is read back");
    folio_settings_destroy(settings);
    const char *light = "{\"version\": 2, \"number\": false, \"theme\": \"light\"}";
    require(folio_settings_parse(light, strlen(light), &settings) == FOLIO_SETTINGS_READY &&
                folio_settings_theme(settings) == FOLIO_THEME_CHOICE_LIGHT,
            "light is one of the three words");
    folio_settings_destroy(settings);
    const char *system = "{\"version\": 2, \"number\": true, \"theme\": \"system\"}";
    require(folio_settings_parse(system, strlen(system), &settings) == FOLIO_SETTINGS_READY &&
                folio_settings_theme(settings) == FOLIO_THEME_CHOICE_SYSTEM,
            "system is one of the three words");
    folio_settings_destroy(settings);
    expect_language("{\"version\": 3, \"number\": true, \"theme\": \"dark\", "
                    "\"language\": \"ja\"}",
                    FOLIO_LANGUAGE_JA, "ja is one of the three words");
    expect_language("{\"version\": 3, \"number\": true, \"theme\": \"dark\", "
                    "\"language\": \"en\"}",
                    FOLIO_LANGUAGE_EN, "en is one of the three words");
    expect_language("{\"version\": 3, \"number\": false, \"theme\": \"light\", "
                    "\"language\": \"zh-Hans\"}",
                    FOLIO_LANGUAGE_ZH_HANS, "zh-Hans is one of the three words");
}

/* 黙って既定値へ落とさない形（決定 1）。無い・壊れているは呼び出し側が区別する。 */
static void verify_refusals(void)
{
    expect_refusal("{\"version\": 11, \"number\": true, \"theme\": \"dark\", "
                   "\"language\": \"ja\"}",
                   FOLIO_SETTINGS_UNSUPPORTED_VERSION,
                   "a newer version is refused, not downgraded");
    expect_refusal("{\"version\": 3, \"number\": true, \"theme\": \"dark\"}",
                   FOLIO_SETTINGS_MALFORMED, "version 3 requires the language key");
    expect_refusal("{\"version\": 3, \"number\": true, \"theme\": \"dark\", "
                   "\"language\": \"fr\"}",
                   FOLIO_SETTINGS_MALFORMED, "an unknown language word is refused");
    expect_refusal("{\"version\": 3, \"number\": true, \"theme\": \"dark\", "
                   "\"language\": \"zh-hans\"}",
                   FOLIO_SETTINGS_MALFORMED, "the spelling of zh-Hans is part of the shape");
    expect_refusal("{\"version\": 3, \"number\": true, \"theme\": \"dark\", "
                   "\"language\": true}",
                   FOLIO_SETTINGS_MALFORMED, "a boolean where a language word belongs is refused");
    expect_refusal("{\"version\": 3, \"number\": true, \"language\": \"ja\", "
                   "\"theme\": \"dark\"}",
                   FOLIO_SETTINGS_MALFORMED, "the key order is part of the version 3 shape");
    expect_refusal("{\"version\": 0, \"number\": true}", FOLIO_SETTINGS_UNSUPPORTED_VERSION,
                   "version 0 is not a known version");
    expect_refusal("{\"version\": 2, \"number\": true}", FOLIO_SETTINGS_MALFORMED,
                   "a missing key is refused");
    expect_refusal("{\"version\": 1, \"number\": true, \"theme\": \"dark\"}",
                   FOLIO_SETTINGS_MALFORMED, "version 1 does not carry a theme (decision 1)");
    expect_refusal("{\"number\": true}", FOLIO_SETTINGS_MALFORMED, "a missing version is refused");
    expect_refusal("{\"version\": 2, \"number\": true, \"theme\": \"blue\"}",
                   FOLIO_SETTINGS_MALFORMED, "an unknown theme word is refused");
    expect_refusal("{\"version\": 2, \"number\": true, \"theme\": true}", FOLIO_SETTINGS_MALFORMED,
                   "a boolean where a theme word belongs is refused");
    expect_refusal("{\"version\": 2, \"number\": true, \"theme\": \"dark\", \"language\": \"ja\"}",
                   FOLIO_SETTINGS_MALFORMED, "an unknown key is refused (decision 1)");
    expect_refusal("{\"version\": 2, \"number\": true, \"theme\": \"dark\", \"theme\": \"light\"}",
                   FOLIO_SETTINGS_MALFORMED, "a duplicated key is refused");
    expect_refusal("{\"version\": 2, \"number\": 1, \"theme\": \"dark\"}", FOLIO_SETTINGS_MALFORMED,
                   "a number where a boolean belongs is refused");
    expect_refusal("{\"version\": 2, \"number\": null, \"theme\": \"dark\"}",
                   FOLIO_SETTINGS_MALFORMED,
                   "null is not a boolean, and it does not fall back to the default");
    expect_refusal("{\"version\": 2, \"number\": {\"value\": true}, \"theme\": \"dark\"}",
                   FOLIO_SETTINGS_MALFORMED, "a nested object where a boolean belongs is refused");
    expect_refusal("{\"version\": \"2\", \"number\": true, \"theme\": \"dark\"}",
                   FOLIO_SETTINGS_MALFORMED, "a string version is refused");
    expect_refusal("{\"version\": 2, \"theme\": \"dark\", \"number\": true}",
                   FOLIO_SETTINGS_MALFORMED, "the key order is part of the shape");
    expect_refusal("", FOLIO_SETTINGS_MALFORMED, "an empty file is refused");
    expect_refusal("{\"version\": 2, \"number\": true, \"theme\": \"dark\"",
                   FOLIO_SETTINGS_MALFORMED, "an unterminated document is refused");
    expect_refusal("{\"version\": 2, \"number\": true, \"theme\": \"dark\"} trailing",
                   FOLIO_SETTINGS_MALFORMED, "trailing text is refused");
    expect_refusal("[1]", FOLIO_SETTINGS_MALFORMED, "an array is not the settings document");
}

/* 3 つの選択 × 2 つの OS の値（ADR 0031 の決定 2）。 */
static void verify_resolve(void)
{
    require(folio_theme_choice_resolve(FOLIO_THEME_CHOICE_SYSTEM, FOLIO_THEME_LIGHT) ==
                FOLIO_THEME_LIGHT,
            "system follows a light operating system");
    require(folio_theme_choice_resolve(FOLIO_THEME_CHOICE_SYSTEM, FOLIO_THEME_DARK) ==
                FOLIO_THEME_DARK,
            "system follows a dark operating system");
    require(folio_theme_choice_resolve(FOLIO_THEME_CHOICE_LIGHT, FOLIO_THEME_LIGHT) ==
                    FOLIO_THEME_LIGHT &&
                folio_theme_choice_resolve(FOLIO_THEME_CHOICE_LIGHT, FOLIO_THEME_DARK) ==
                    FOLIO_THEME_LIGHT,
            "light ignores the operating system");
    require(folio_theme_choice_resolve(FOLIO_THEME_CHOICE_DARK, FOLIO_THEME_LIGHT) ==
                    FOLIO_THEME_DARK &&
                folio_theme_choice_resolve(FOLIO_THEME_CHOICE_DARK, FOLIO_THEME_DARK) ==
                    FOLIO_THEME_DARK,
            "dark ignores the operating system");
}

static void verify_catalog_schema(void)
{
    expect_refusal("{\"version\":3,\"number\":true,\"theme\":\"dracula\",\"language\":\"en\"}",
                   FOLIO_SETTINGS_MALFORMED, "version 3 keeps its original theme vocabulary");
    expect_refusal("{\"version\":4,\"number\":true,\"theme\":\"unknown\",\"language\":\"en\"}",
                   FOLIO_SETTINGS_MALFORMED, "version 4 refuses unknown catalog identifiers");
    expect_refusal("{\"version\":4,\"number\":true,\"theme\":\"dracula\"}",
                   FOLIO_SETTINGS_MALFORMED, "version 4 still requires its language field");
    expect_refusal(
        "{\"version\":4,\"number\":true,\"theme\":\"dracula\\u0000future\",\"language\":\"en\"}",
        FOLIO_SETTINGS_MALFORMED, "decoded NUL cannot truncate a persisted theme identifier");
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(version_three, strlen(version_three), &settings) ==
                FOLIO_SETTINGS_READY,
            "version 3 remains readable");
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "migration writer");
    folio_settings_write(settings, writer);
    folio_settings_destroy(settings);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED &&
                strstr(json_writer_text(writer), "\"version\": 10") != nullptr &&
                strstr(json_writer_text(writer), "\"language\": \"en\"") != nullptr,
            "writing migrated version 3 preserves its language in version 10");
    json_writer_destroy(writer);
}

static void verify_minimap_schema(void)
{
    const char *legacy[] = {
        version_one, version_two, version_three,
        "{\"version\":4,\"number\":true,\"theme\":\"dracula\",\"language\":\"en\"}"};
    for (size_t at = 0; at < sizeof legacy / sizeof legacy[0]; ++at)
    {
        struct folio_settings *settings = nullptr;
        require(folio_settings_parse(legacy[at], strlen(legacy[at]), &settings) ==
                        FOLIO_SETTINGS_READY &&
                    folio_settings_minimap(settings),
                "each legacy schema gains the visible minimap preference");
        folio_settings_destroy(settings);
    }
    const char *bad[] = {
        "{\"version\":5,\"number\":true,\"theme\":\"dark\",\"language\":\"ja\"}",
        "{\"version\":5,\"number\":true,\"theme\":\"dark\",\"language\":\"ja\",\"minimap\":1}",
        "{\"version\":5,\"number\":true,\"theme\":\"dark\",\"language\":\"ja\",\"minimap\":null}",
        "{\"version\":5,\"number\":true,\"theme\":\"dark\",\"language\":\"ja\",\"minimap\":true,"
        "\"minimap\":false}",
        "{\"version\":5,\"number\":true,\"theme\":\"dark\",\"language\":\"ja\",\"minimap\":true,"
        "\"extra\":true}",
        "{\"version\":4,\"number\":true,\"theme\":\"dark\",\"language\":\"ja\",\"minimap\":true}"};
    for (size_t at = 0; at < sizeof bad / sizeof bad[0]; ++at)
        expect_refusal(bad[at], FOLIO_SETTINGS_MALFORMED,
                       "minimap is required only in version 5 with exact boolean shape");
}

static void reject_token_insertion(const char *_Nonnull source, size_t at,
                                   const char *_Nonnull inserted)
{
    char changed[256];
    size_t length = strlen(source);
    size_t added = strlen(inserted);
    require(length + added < sizeof changed, "fixed settings mutation fits");
    memcpy(changed, source, at);
    memcpy(changed + at, inserted, added);
    memcpy(changed + at + added, source + at, length - at + 1);
    struct folio_settings *original = nullptr;
    require(folio_settings_default(&original) == FOLIO_SETTINGS_READY, "settings sentinel");
    struct folio_settings *out = original;
    require(folio_settings_parse(changed, length + added, &out) == FOLIO_SETTINGS_MALFORMED &&
                out == original,
            "decoded NUL in a fixed settings token is rejected without replacing output");
    folio_settings_destroy(original);
}

static void verify_token_insertions(const char *_Nonnull source)
{
    bool quoted = false;
    for (size_t at = 0; source[at] != '\0'; ++at)
    {
        if (quoted)
        {
            reject_token_insertion(source, at, "\\u0000");
            reject_token_insertion(source, at, "\\u0000extra");
        }
        if (source[at] == '"')
            quoted = !quoted;
    }
}

static void verify_fixed_tokens(void)
{
    static const char *const documents[] = {
        "{\"version\":1,\"number\":true}", "{\"version\":2,\"number\":false,\"theme\":\"dark\"}",
        "{\"version\":3,\"number\":true,\"theme\":\"light\",\"language\":\"ja\"}",
        "{\"version\":4,\"number\":false,\"theme\":\"dracula\",\"language\":\"en\"}",
        ("{\"version\":5,\"number\":true,\"theme\":\"system\",\"language\":\"zh-Hans\",\"minimap\":"
         "true}")};
    for (size_t index = 0; index < sizeof documents / sizeof documents[0]; ++index)
        verify_token_insertions(documents[index]);
    const char *escaped =
        "{\"\\u0076ersion\":5,\"nu\\u006dber\":true,\"the\\u006de\":\"da\\u0072k\","
        "\"langua\\u0067e\":\"e\\u006e\",\"minima\\u0070\":true}";
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(escaped, strlen(escaped), &settings) == FOLIO_SETTINGS_READY &&
                folio_settings_number(settings) && folio_settings_minimap(settings) &&
                folio_settings_language(settings) == FOLIO_LANGUAGE_EN &&
                folio_settings_theme(settings) == FOLIO_THEME_CHOICE_DARK,
            "escaped fixed tokens are compared after JSON decoding");
    folio_settings_destroy(settings);
}

static void verify_note_order_settings(void)
{
    const char *raw =
        "{\"version\":5,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false}";
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(raw, strlen(raw), &settings) == FOLIO_SETTINGS_READY &&
                folio_settings_note_order(settings) == NOTE_ORDER_FAVORITES_FIRST,
            "version five receives favorites-first without rewriting input");
    struct folio_settings *manual = nullptr;
    require(folio_settings_with_note_order(settings, NOTE_ORDER_MANUAL, &manual) ==
                FOLIO_SETTINGS_READY,
            "manual order can be selected");
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "settings writer");
    folio_settings_write(manual, writer);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "settings written");
    struct folio_settings *reread = nullptr;
    require(folio_settings_parse(json_writer_text(writer), json_writer_length(writer), &reread) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_note_order(reread) == NOTE_ORDER_MANUAL &&
                folio_settings_number(reread) && !folio_settings_minimap(reread) &&
                folio_settings_language(reread) == FOLIO_LANGUAGE_EN &&
                folio_settings_theme(reread) == FOLIO_THEME_CHOICE_DARK,
            "version six roundtrip retains order and every existing setting");
    folio_settings_destroy(reread);
    json_writer_destroy(writer);
    folio_settings_destroy(manual);
    folio_settings_destroy(settings);
    expect_refusal("{\"version\":6,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
                   "\"minimap\":true}",
                   FOLIO_SETTINGS_MALFORMED, "new version requires order");
    expect_refusal("{\"version\":6,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
                   "\"minimap\":true,\"note_order\":\"other\"}",
                   FOLIO_SETTINGS_MALFORMED, "order vocabulary is closed");
}

static void verify_motion_legacy(void)
{
    const char *legacy[] = {
        version_one,
        version_two,
        version_three,
        "{\"version\":4,\"number\":true,\"theme\":\"dark\",\"language\":\"en\"}",
        "{\"version\":5,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false}",
        "{\"version\":6,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false,"
        "\"note_order\":\"manual\"}"};
    for (size_t at = 0; at < sizeof legacy / sizeof legacy[0]; ++at)
    {
        struct folio_settings *settings = nullptr;
        require(folio_settings_parse(legacy[at], strlen(legacy[at]), &settings) ==
                        FOLIO_SETTINGS_READY &&
                    folio_settings_motion(settings),
                "all six legacy schemas gain motion without changing their data");
        folio_settings_destroy(settings);
    }
}

static void verify_motion_refusals(void)
{
    const char *suffixes[] = {"",
                              ",\"motion\":1",
                              ",\"motion\":null",
                              ",\"motion\":\"true\"",
                              ",\"Motion\":true",
                              ",\"motion\":true,\"motion\":false",
                              ",\"motion\":true,\"extra\":false"};
    const char *prefix = "{\"version\":7,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
                         "\"minimap\":true,\"note_order\":\"manual\"";
    for (size_t at = 0; at < sizeof suffixes / sizeof suffixes[0]; ++at)
    {
        char text[256];
        size_t count = strlen(prefix);
        memcpy(text, prefix, count);
        memcpy(text + count, suffixes[at], strlen(suffixes[at]));
        count += strlen(suffixes[at]);
        text[count++] = '}';
        text[count] = '\0';
        expect_refusal(text, FOLIO_SETTINGS_MALFORMED, "version seven motion has one exact shape");
    }
    expect_refusal("{\"version\":7,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
                   "\"minimap\":true,\"motion\":true,\"note_order\":\"manual\"}",
                   FOLIO_SETTINGS_MALFORMED, "motion cannot precede note order");
    expect_refusal("{\"version\":11,\"number\":false}", FOLIO_SETTINGS_UNSUPPORTED_VERSION,
                   "a later schema is not interpreted as version seven");
}

static void verify_motion_roundtrip(void)
{
    const char *raw = "{\"version\":7,\"number\":true,\"theme\":\"dark\",\"language\":\"en\","
                      "\"minimap\":false,\"note_order\":\"manual\",\"motion\":false}";
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(raw, strlen(raw), &settings) == FOLIO_SETTINGS_READY &&
                !folio_settings_motion(settings),
            "persisted motion OFF is restored");
    struct folio_settings *copies[5] = {nullptr};
    require(folio_settings_with_number(settings, false, &copies[0]) == FOLIO_SETTINGS_READY &&
                folio_settings_with_minimap(settings, true, &copies[1]) == FOLIO_SETTINGS_READY &&
                folio_settings_with_theme(settings, FOLIO_THEME_CHOICE_LIGHT, &copies[2]) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_with_language(settings, FOLIO_LANGUAGE_JA, &copies[3]) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_with_note_order(settings, NOTE_ORDER_FAVORITES_FIRST, &copies[4]) ==
                    FOLIO_SETTINGS_READY,
            "existing setting changes can derive from motion OFF");
    for (size_t at = 0; at < sizeof copies / sizeof copies[0]; ++at)
    {
        require(!folio_settings_motion(copies[at]), "every existing setting copy keeps motion OFF");
        folio_settings_destroy(copies[at]);
    }
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "motion writer");
    folio_settings_write(settings, writer);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "motion document is complete");
    struct folio_settings *reread = nullptr;
    require(folio_settings_parse(json_writer_text(writer), json_writer_length(writer), &reread) ==
                    FOLIO_SETTINGS_READY &&
                !folio_settings_motion(reread) && folio_settings_number(reread) &&
                !folio_settings_minimap(reread) &&
                folio_settings_theme(reread) == FOLIO_THEME_CHOICE_DARK &&
                folio_settings_language(reread) == FOLIO_LANGUAGE_EN &&
                folio_settings_note_order(reread) == NOTE_ORDER_MANUAL,
            "version seven roundtrip keeps every preference");
    folio_settings_destroy(reread);
    json_writer_destroy(writer);
    verify_token_insertions(raw);
    folio_settings_destroy(settings);
}

static void verify_motion_allocation(void)
{
    struct folio_settings *original = nullptr;
    require(folio_settings_default(&original) == FOLIO_SETTINGS_READY, "motion source");
    struct folio_settings *changed = original;
    allocation_probe_fail_at(1);
    enum folio_settings_outcome result = folio_settings_with_motion(original, false, &changed);
    size_t calls = allocation_probe_calls();
    allocation_probe_fail_at(0);
    if (calls != 0)
        require(result == FOLIO_SETTINGS_OUT_OF_MEMORY && changed == original,
                "motion allocation refusal preserves the caller's old owner");
    if (calls == 0)
    {
        require(result == FOLIO_SETTINGS_READY && !folio_settings_motion(changed),
                "motion copy commits the new preference");
        folio_settings_destroy(changed);
    }
    require(folio_settings_motion(original), "motion factory never mutates its source");
    folio_settings_destroy(original);
}

/* #1264: 版1〜7は note_header を持たず、読むと true（上部を表示）になる。 */
static void verify_header_legacy(void)
{
    const char *legacy[] = {
        version_one,
        version_two,
        version_three,
        "{\"version\":4,\"number\":true,\"theme\":\"dark\",\"language\":\"en\"}",
        "{\"version\":5,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false}",
        "{\"version\":6,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false,"
        "\"note_order\":\"manual\"}",
        "{\"version\":7,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false,"
        "\"note_order\":\"manual\",\"motion\":false}"};
    for (size_t at = 0; at < sizeof legacy / sizeof legacy[0]; ++at)
    {
        struct folio_settings *settings = nullptr;
        require(folio_settings_parse(legacy[at], strlen(legacy[at]), &settings) ==
                        FOLIO_SETTINGS_READY &&
                    folio_settings_note_header(settings),
                "all seven legacy schemas gain the visible note header without changing data");
        folio_settings_destroy(settings);
    }
    expect_refusal("{\"version\":7,\"number\":true,\"theme\":\"dark\",\"language\":\"en\","
                   "\"minimap\":false,\"note_order\":\"manual\",\"motion\":false,"
                   "\"note_header\":true}",
                   FOLIO_SETTINGS_MALFORMED, "version seven does not carry the note header key");
}

static void verify_header_refusals(void)
{
    const char *suffixes[] = {"",
                              ",\"note_header\":1",
                              ",\"note_header\":null",
                              ",\"note_header\":\"true\"",
                              ",\"Note_header\":true",
                              ",\"note_header\":true,\"note_header\":false",
                              ",\"note_header\":true,\"extra\":false"};
    const char *prefix = "{\"version\":8,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
                         "\"minimap\":true,\"note_order\":\"manual\",\"motion\":true";
    for (size_t at = 0; at < sizeof suffixes / sizeof suffixes[0]; ++at)
    {
        char text[256];
        size_t count = strlen(prefix);
        memcpy(text, prefix, count);
        memcpy(text + count, suffixes[at], strlen(suffixes[at]));
        count += strlen(suffixes[at]);
        text[count++] = '}';
        text[count] = '\0';
        expect_refusal(text, FOLIO_SETTINGS_MALFORMED,
                       "version eight note header has one exact shape");
    }
    expect_refusal("{\"version\":8,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
                   "\"minimap\":true,\"note_order\":\"manual\",\"note_header\":true,"
                   "\"motion\":true}",
                   FOLIO_SETTINGS_MALFORMED, "the note header cannot precede motion");
    expect_refusal("{\"version\":8,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
                   "\"minimap\":true,\"note_order\":\"manual\",\"note_header\":true}",
                   FOLIO_SETTINGS_MALFORMED, "version eight still requires motion");
    expect_refusal("{\"version\":11,\"number\":false}", FOLIO_SETTINGS_UNSUPPORTED_VERSION,
                   "a later schema is not interpreted as version eight");
}

static void verify_header_copies(const struct folio_settings *_Nonnull settings)
{
    struct folio_settings *copies[6] = {nullptr};
    require(folio_settings_with_number(settings, false, &copies[0]) == FOLIO_SETTINGS_READY &&
                folio_settings_with_minimap(settings, true, &copies[1]) == FOLIO_SETTINGS_READY &&
                folio_settings_with_theme(settings, FOLIO_THEME_CHOICE_LIGHT, &copies[2]) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_with_language(settings, FOLIO_LANGUAGE_JA, &copies[3]) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_with_note_order(settings, NOTE_ORDER_FAVORITES_FIRST, &copies[4]) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_with_motion(settings, true, &copies[5]) == FOLIO_SETTINGS_READY,
            "existing setting changes can derive from a hidden note header");
    for (size_t at = 0; at < sizeof copies / sizeof copies[0]; ++at)
    {
        require(!folio_settings_note_header(copies[at]),
                "every other setting copy keeps the note header hidden");
        folio_settings_destroy(copies[at]);
    }
}

static void verify_header_roundtrip(void)
{
    const char *raw = "{\"version\":8,\"number\":true,\"theme\":\"dark\",\"language\":\"en\","
                      "\"minimap\":false,\"note_order\":\"manual\",\"motion\":false,"
                      "\"note_header\":false}";
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(raw, strlen(raw), &settings) == FOLIO_SETTINGS_READY &&
                !folio_settings_note_header(settings),
            "a persisted hidden note header is restored");
    verify_header_copies(settings);
    struct folio_settings *shown = nullptr;
    require(folio_settings_with_note_header(settings, true, &shown) == FOLIO_SETTINGS_READY &&
                folio_settings_note_header(shown) && !folio_settings_note_header(settings) &&
                !folio_settings_motion(shown) && !folio_settings_minimap(shown),
            "showing the note header copies every other preference");
    folio_settings_destroy(shown);
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "note header writer");
    folio_settings_write(settings, writer);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "note header document is complete");
    const char *motion = strstr(json_writer_text(writer), "\"motion\": false");
    const char *header = strstr(json_writer_text(writer), "\"note_header\": false");
    const char *caret = strstr(json_writer_text(writer), "\"caret_motion\": false");
    require(motion != nullptr && header != nullptr && motion < header && caret != nullptr &&
                header < caret && strstr(json_writer_text(writer), "\"version\": 10") != nullptr,
            "a version eight file is written as version ten, with the caret defaults after it");
    struct folio_settings *reread = nullptr;
    require(folio_settings_parse(json_writer_text(writer), json_writer_length(writer), &reread) ==
                    FOLIO_SETTINGS_READY &&
                !folio_settings_note_header(reread) && !folio_settings_motion(reread) &&
                folio_settings_number(reread) && !folio_settings_minimap(reread) &&
                folio_settings_theme(reread) == FOLIO_THEME_CHOICE_DARK &&
                folio_settings_language(reread) == FOLIO_LANGUAGE_EN &&
                folio_settings_note_order(reread) == NOTE_ORDER_MANUAL,
            "version eight roundtrip keeps every preference");
    folio_settings_destroy(reread);
    json_writer_destroy(writer);
    verify_token_insertions(raw);
    folio_settings_destroy(settings);
}

static void verify_header_allocation(void)
{
    struct folio_settings *original = nullptr;
    require(folio_settings_default(&original) == FOLIO_SETTINGS_READY, "note header source");
    require(folio_settings_note_header(original), "the note header is shown by default");
    struct folio_settings *changed = original;
    allocation_probe_fail_at(1);
    enum folio_settings_outcome result = folio_settings_with_note_header(original, false, &changed);
    size_t calls = allocation_probe_calls();
    allocation_probe_fail_at(0);
    if (calls != 0)
        require(result == FOLIO_SETTINGS_OUT_OF_MEMORY && changed == original,
                "note header allocation refusal preserves the caller's old owner");
    if (calls == 0)
    {
        require(result == FOLIO_SETTINGS_READY && !folio_settings_note_header(changed),
                "note header copy commits the new preference");
        folio_settings_destroy(changed);
    }
    require(folio_settings_note_header(original), "note header factory never mutates its source");
    folio_settings_destroy(original);
}

/* #1414: 版1〜8はキャレットの 3 つを持たず、読むと 動き false・時間 120・粒 false になる。 */
static void verify_caret_legacy(void)
{
    const char *legacy[] = {
        version_one, version_three,
        "{\"version\":8,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false,"
        "\"note_order\":\"manual\",\"motion\":false,\"note_header\":false}"};
    for (size_t at = 0; at < sizeof legacy / sizeof legacy[0]; ++at)
    {
        struct folio_settings *settings = nullptr;
        require(folio_settings_parse(legacy[at], strlen(legacy[at]), &settings) ==
                    FOLIO_SETTINGS_READY,
                "legacy schemas still load");
        struct caret_effects caret = folio_settings_caret(settings);
        require(!caret.motion && caret.duration == 120 && !caret.sparks,
                "legacy schemas gain the caret defaults: still, 120 ms, no sparks");
        folio_settings_destroy(settings);
    }
    expect_refusal(
        "{\"version\":8,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false,"
        "\"note_order\":\"manual\",\"motion\":false,\"note_header\":true,"
        "\"caret_motion\":true,\"caret_motion_time\":120,\"caret_sparks\":true}",
        FOLIO_SETTINGS_MALFORMED, "version eight does not carry the caret keys");
}

static void verify_caret_refusals(void)
{
    const char *suffixes[] = {
        "",
        ",\"caret_motion\":true",
        ",\"caret_motion\":true,\"caret_motion_time\":120",
        ",\"caret_motion\":1,\"caret_motion_time\":120,\"caret_sparks\":true",
        ",\"caret_motion\":true,\"caret_motion_time\":\"120\",\"caret_sparks\":true",
        ",\"caret_motion\":true,\"caret_motion_time\":39,\"caret_sparks\":true",
        ",\"caret_motion\":true,\"caret_motion_time\":301,\"caret_sparks\":true",
        ",\"caret_motion\":true,\"caret_motion_time\":120.5,\"caret_sparks\":true",
        ",\"caret_motion\":true,\"caret_motion_time\":-120,\"caret_sparks\":true",
        ",\"caret_motion\":true,\"caret_motion_time\":120,\"caret_sparks\":null",
        ",\"caret_sparks\":true,\"caret_motion_time\":120,\"caret_motion\":true",
        ",\"caret_motion\":true,\"caret_motion_time\":120,\"caret_sparks\":true,\"extra\":1"};
    const char *prefix = "{\"version\":9,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
                         "\"minimap\":true,\"note_order\":\"manual\",\"motion\":true,"
                         "\"note_header\":true";
    for (size_t at = 0; at < sizeof suffixes / sizeof suffixes[0]; ++at)
    {
        char text[320];
        size_t count = strlen(prefix);
        memcpy(text, prefix, count);
        memcpy(text + count, suffixes[at], strlen(suffixes[at]));
        count += strlen(suffixes[at]);
        text[count++] = '}';
        text[count] = '\0';
        expect_refusal(text, FOLIO_SETTINGS_MALFORMED,
                       "version nine caret keys have one exact shape and range");
    }
}

static void verify_caret_roundtrip(void)
{
    const char *raw = "{\"version\":9,\"number\":true,\"theme\":\"dark\",\"language\":\"en\","
                      "\"minimap\":false,\"note_order\":\"manual\",\"motion\":false,"
                      "\"note_header\":false,\"caret_motion\":true,\"caret_motion_time\":40,"
                      "\"caret_sparks\":true}";
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(raw, strlen(raw), &settings) == FOLIO_SETTINGS_READY,
            "a version nine file loads");
    struct caret_effects caret = folio_settings_caret(settings);
    require(caret.motion && caret.duration == 40 && caret.sparks,
            "the saved caret choices are restored");
    struct folio_settings *changed = nullptr;
    require(folio_settings_with_caret(settings,
                                      (struct caret_effects){.motion = false, .duration = 9999},
                                      &changed) == FOLIO_SETTINGS_READY &&
                !folio_settings_caret(changed).motion &&
                folio_settings_caret(changed).duration == 300 &&
                !folio_settings_caret(changed).sparks &&
                folio_settings_caret(settings).duration == 40 && folio_settings_number(changed) &&
                !folio_settings_note_header(changed) &&
                folio_settings_theme(changed) == FOLIO_THEME_CHOICE_DARK,
            "a caret change clamps the time and copies every other preference");
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "caret writer");
    folio_settings_write(changed, writer);
    folio_settings_destroy(changed);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "caret document is complete");
    const char *header = strstr(json_writer_text(writer), "\"note_header\": false");
    const char *glide = strstr(json_writer_text(writer), "\"caret_motion\": false");
    const char *length = strstr(json_writer_text(writer), "\"caret_motion_time\": 300");
    const char *sparks = strstr(json_writer_text(writer), "\"caret_sparks\": false");
    const char *outline = strstr(json_writer_text(writer), "\"outline\": false");
    require(header != nullptr && glide != nullptr && length != nullptr && sparks != nullptr &&
                outline != nullptr && header < glide && glide < length && length < sparks &&
                sparks < outline,
            "the three caret keys are written in order, before the outline key");
    struct folio_settings *reread = nullptr;
    require(folio_settings_parse(json_writer_text(writer), json_writer_length(writer), &reread) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_caret(reread).duration == 300,
            "the written document reads back");
    folio_settings_destroy(reread);
    json_writer_destroy(writer);
    folio_settings_destroy(settings);
}

/* #1512: 版1〜9は outline を持たず、読むと false（見出しの欄は閉じている）になる。 */
static const char *_Nonnull const outline_body =
    ",\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false,"
    "\"note_order\":\"manual\",\"motion\":false,\"note_header\":false,\"caret_motion\":true,"
    "\"caret_motion_time\":40,\"caret_sparks\":true";

/* `{"version":<version>` と版 9 のキーの並び、suffix、`}` をつなぐ。長さを返す。 */
static size_t outline_document(char *_Nonnull text, size_t capacity, const char *_Nonnull version,
                               const char *_Nonnull suffix)
{
    const char *parts[] = {"{\"version\":", version, outline_body, suffix, "}"};
    size_t count = 0;
    for (size_t at = 0; at < sizeof parts / sizeof parts[0]; ++at)
    {
        size_t length = strlen(parts[at]);
        require(count + length < capacity, "the outline document fits");
        memcpy(text + count, parts[at], length);
        count += length;
    }
    text[count] = '\0';
    return count;
}

static void verify_outline_legacy(void)
{
    char nine[320];
    (void)outline_document(nine, sizeof nine, "9", "");
    const char *legacy[] = {
        version_one,
        version_two,
        version_three,
        "{\"version\":4,\"number\":true,\"theme\":\"dark\",\"language\":\"en\"}",
        "{\"version\":5,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false}",
        "{\"version\":6,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false,"
        "\"note_order\":\"manual\"}",
        "{\"version\":7,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false,"
        "\"note_order\":\"manual\",\"motion\":false}",
        "{\"version\":8,\"number\":true,\"theme\":\"dark\",\"language\":\"en\",\"minimap\":false,"
        "\"note_order\":\"manual\",\"motion\":false,\"note_header\":false}",
        nine};
    for (size_t at = 0; at < sizeof legacy / sizeof legacy[0]; ++at)
    {
        struct folio_settings *settings = nullptr;
        require(folio_settings_parse(legacy[at], strlen(legacy[at]), &settings) ==
                        FOLIO_SETTINGS_READY &&
                    !folio_settings_outline(settings),
                "all nine legacy schemas load with the headings column closed");
        folio_settings_destroy(settings);
    }
    struct folio_settings *kept = nullptr;
    require(folio_settings_parse(nine, strlen(nine), &kept) == FOLIO_SETTINGS_READY &&
                folio_settings_caret(kept).sparks && !folio_settings_note_header(kept),
            "version nine keeps its other preferences while gaining the closed column");
    folio_settings_destroy(kept);
    struct folio_settings *fresh = nullptr;
    require(folio_settings_default(&fresh) == FOLIO_SETTINGS_READY &&
                !folio_settings_outline(fresh),
            "the headings column is closed by default");
    folio_settings_destroy(fresh);
}

static void verify_outline_refusals(void)
{
    const char *suffixes[] = {",\"outline\":true", ",\"outline\":true,\"outline\":false"};
    for (size_t at = 0; at < sizeof suffixes / sizeof suffixes[0]; ++at)
    {
        char text[400];
        (void)outline_document(text, sizeof text, "9", suffixes[at]);
        expect_refusal(text, FOLIO_SETTINGS_MALFORMED,
                       "version nine does not carry the outline key");
    }
    char text[400];
    size_t length = outline_document(text, sizeof text, "10", ",\"outline\":true");
    struct folio_settings *settings = nullptr;
    require(folio_settings_parse(text, length, &settings) == FOLIO_SETTINGS_READY &&
                folio_settings_outline(settings) && folio_settings_caret(settings).sparks &&
                !folio_settings_note_header(settings),
            "the same keys as version ten restore an open column");
    folio_settings_destroy(settings);
    (void)outline_document(text, sizeof text, "10", ",\"outline\":true,\"outline\":false");
    expect_refusal(text, FOLIO_SETTINGS_MALFORMED, "version ten has one outline key");
    const char *bad[] = {"",
                         ",\"outline\":1",
                         ",\"outline\":null",
                         ",\"outline\":\"true\"",
                         ",\"Outline\":true",
                         ",\"outline\":true,\"extra\":false"};
    const char *prefix =
        "{\"version\":10,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
        "\"minimap\":true,\"note_order\":\"manual\",\"motion\":true,"
        "\"note_header\":true,\"caret_motion\":false,\"caret_motion_time\":120,"
        "\"caret_sparks\":false";
    for (size_t at = 0; at < sizeof bad / sizeof bad[0]; ++at)
    {
        char shape[400];
        size_t count = strlen(prefix);
        memcpy(shape, prefix, count);
        memcpy(shape + count, bad[at], strlen(bad[at]));
        count += strlen(bad[at]);
        shape[count++] = '}';
        shape[count] = '\0';
        expect_refusal(shape, FOLIO_SETTINGS_MALFORMED, "version ten outline has one exact shape");
    }
    expect_refusal("{\"version\":10,\"number\":false,\"theme\":\"system\",\"language\":\"ja\","
                   "\"minimap\":true,\"note_order\":\"manual\",\"motion\":true,"
                   "\"note_header\":true,\"outline\":true,\"caret_motion\":false,"
                   "\"caret_motion_time\":120,\"caret_sparks\":false}",
                   FOLIO_SETTINGS_MALFORMED, "the outline key cannot precede the caret keys");
    expect_refusal("{\"version\":11,\"number\":false}", FOLIO_SETTINGS_UNSUPPORTED_VERSION,
                   "a later schema is not interpreted as version ten");
}

static void verify_outline_roundtrip(void)
{
    struct folio_settings *source = nullptr;
    require(folio_settings_default(&source) == FOLIO_SETTINGS_READY, "outline source");
    struct folio_settings *opened = nullptr;
    require(folio_settings_with_outline(source, true, &opened) == FOLIO_SETTINGS_READY &&
                folio_settings_outline(opened) && !folio_settings_outline(source) &&
                folio_settings_minimap(opened) && folio_settings_note_header(opened),
            "opening the column copies every other preference and leaves the source closed");
    struct folio_settings *copies[7] = {nullptr};
    require(folio_settings_with_number(opened, true, &copies[0]) == FOLIO_SETTINGS_READY &&
                folio_settings_with_minimap(opened, false, &copies[1]) == FOLIO_SETTINGS_READY &&
                folio_settings_with_theme(opened, FOLIO_THEME_CHOICE_DARK, &copies[2]) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_with_language(opened, FOLIO_LANGUAGE_EN, &copies[3]) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_with_note_order(opened, NOTE_ORDER_MANUAL, &copies[4]) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_with_motion(opened, false, &copies[5]) == FOLIO_SETTINGS_READY &&
                folio_settings_with_note_header(opened, false, &copies[6]) == FOLIO_SETTINGS_READY,
            "other setting changes derive from an open column");
    for (size_t at = 0; at < sizeof copies / sizeof copies[0]; ++at)
    {
        require(folio_settings_outline(copies[at]),
                "every other setting copy keeps the column open");
        folio_settings_destroy(copies[at]);
    }
    struct json_writer *writer = nullptr;
    require(json_writer_create(&writer) == JSON_WRITER_ACCEPTED, "outline writer");
    folio_settings_write(opened, writer);
    require(json_writer_finish(writer) == JSON_WRITER_ACCEPTED, "outline document is complete");
    const char *sparks = strstr(json_writer_text(writer), "\"caret_sparks\": false");
    const char *outline = strstr(json_writer_text(writer), "\"outline\": true");
    require(sparks != nullptr && outline != nullptr && sparks < outline &&
                strchr(outline, ',') == nullptr &&
                strstr(json_writer_text(writer), "\"version\": 10") != nullptr,
            "version ten writes the outline key last");
    struct folio_settings *reread = nullptr;
    require(folio_settings_parse(json_writer_text(writer), json_writer_length(writer), &reread) ==
                    FOLIO_SETTINGS_READY &&
                folio_settings_outline(reread),
            "an open column reads back open");
    folio_settings_destroy(reread);
    json_writer_destroy(writer);
    struct folio_settings *closed = nullptr;
    require(folio_settings_with_outline(opened, false, &closed) == FOLIO_SETTINGS_READY &&
                !folio_settings_outline(closed) && folio_settings_outline(opened),
            "closing the column is a new copy too");
    folio_settings_destroy(closed);
    folio_settings_destroy(opened);
    folio_settings_destroy(source);
}

static void verify_outline_allocation(void)
{
    struct folio_settings *original = nullptr;
    require(folio_settings_default(&original) == FOLIO_SETTINGS_READY, "outline source");
    struct folio_settings *changed = original;
    allocation_probe_fail_at(1);
    enum folio_settings_outcome result = folio_settings_with_outline(original, true, &changed);
    size_t calls = allocation_probe_calls();
    allocation_probe_fail_at(0);
    if (calls != 0)
        require(result == FOLIO_SETTINGS_OUT_OF_MEMORY && changed == original,
                "outline allocation refusal preserves the caller's old owner");
    if (calls == 0)
    {
        require(result == FOLIO_SETTINGS_READY && folio_settings_outline(changed),
                "outline copy commits the new preference");
        folio_settings_destroy(changed);
    }
    require(!folio_settings_outline(original), "outline factory never mutates its source");
    folio_settings_destroy(original);
}

void run_settings_tests(void)
{
    verify_outline_legacy();
    verify_outline_refusals();
    verify_outline_roundtrip();
    verify_outline_allocation();
    verify_caret_legacy();
    verify_caret_refusals();
    verify_caret_roundtrip();
    verify_header_legacy();
    verify_header_refusals();
    verify_header_roundtrip();
    verify_header_allocation();
    verify_motion_legacy();
    verify_motion_refusals();
    verify_motion_roundtrip();
    verify_motion_allocation();
    verify_note_order_settings();
    verify_fixed_tokens();
    verify_minimap_schema();
    verify_catalog_schema();
    verify_default();
    verify_language_count();
    verify_font_faces();
    verify_font_pick();
    verify_parse();
    verify_migration();
    verify_round_trip(true, FOLIO_THEME_CHOICE_DARK, FOLIO_LANGUAGE_ZH_HANS, false);
    verify_round_trip(false, FOLIO_THEME_CHOICE_LIGHT, FOLIO_LANGUAGE_EN, true);
    verify_round_trip(true, FOLIO_THEME_CHOICE_SYSTEM, FOLIO_LANGUAGE_JA, false);
    for (size_t index = 0; index < folio_theme_choice_count(); ++index)
    {
        verify_round_trip(true, folio_theme_choice_at(index), FOLIO_LANGUAGE_EN, index % 2 == 0);
    }
    verify_refusals();
    verify_resolve();
}
