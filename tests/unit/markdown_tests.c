#include "allocation_probe.h"
#include "folio_language.h"
#include "markdown_autolink.h"
#include "markdown_character_reference.h"
#include "markdown_containers.h"
#include "markdown_destination.h"
#include "markdown_inline_tokens.h"
#include "markdown_line.h"
#include "markdown_media.h"
#include "markdown_rtf.h"
#include "markdown_table.h"
#include "note_text.h"
#include "rtf_palette.h"
#include "rtf_text.h"
#include "text_buffer.h"
#include "ui_font.h"
#include "unit_tests.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IMAGE0                                                                                     \
    "{\\v <nenefolio:image:0>}{\\pict\\pngblip\\picw16\\pich16\\picwgoal240\\pichgoal240 "         \
    "89504e470d0a1a0a0000000d49484452000000100000001008060000001ff3ff610000003f49444154789c6360a0" \
    "06c8"                                                                                         \
    "ab68fa4f0e4631801c4b470da08501a41884d300428660b50cdd005c8620cb113400dd107471a20cc06730f56381" \
    "a2cc"                                                                                         \
    "44090000b793b8fce98c622c0000000049454e44ae426082} "

static const char header[] =
    "{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0\\fnil Noto Sans JP;}{\\f1\\fmodern\\fprq1 IBM Plex Mono;}}"
    "{\\colortbl;\\red36\\green19\\blue24;\\red44\\green0\\blue30;\\red106\\green96\\blue92;"
    "\\red178\\green60\\blue18;\\red237\\green225\\blue232;\\red44\\green0\\blue30;"
    "\\red198\\green152\\blue236;\\red164\\green217\\blue163;"
    "\\red154\\green165\\blue181;\\red240\\green198\\blue125;\\red255\\green255\\blue255;}"
    "{\\stylesheet{\\s0 Normal;}{\\s1 heading 1;}{\\s2 heading 2;}{\\s3 heading 3;}"
    "{\\s4 heading 4;}{\\s5 heading 5;}{\\s6 heading 6;}}"
    "\\f0\\fs22\\cf1";

/* markdown を変換し、文書の頭と末尾を除いた本体が expected と同じか。 */
static void expect_body(const char *_Nonnull markdown, const char *_Nonnull expected)
{
    struct note_text *text = nullptr;
    require(note_text_create(markdown, strlen(markdown), &text) == NOTE_TEXT_ACCEPTED, markdown);
    struct markdown_rtf *rtf = nullptr;
    require(markdown_rtf_create(
                text, folio_theme_palette(FOLIO_THEME_LIGHT),
                (struct markdown_rtf_locale){ui_font_face(FOLIO_LANGUAGE_JA), FOLIO_LANGUAGE_JA},
                &rtf) == MARKDOWN_RTF_CONVERTED,
            "convert");
    const char *whole = markdown_rtf_text(rtf);
    size_t length = markdown_rtf_length(rtf);
    size_t head = strlen(header);
    require(length >= head + 1 && memcmp(whole, header, head) == 0 && whole[length - 1] == '}',
            "document frame");
    char body[2048];
    size_t body_length = length - head - 1;
    require(body_length < sizeof body, "body fits");
    memcpy(body, whole + head, body_length);
    body[body_length] = '\0';
    if (!same_text(body, expected))
    {
        fprintf(stderr, "  markdown: %s\n", markdown);
        require(false, "rtf body");
    }
    markdown_rtf_destroy(rtf);
    note_text_destroy(text);
}

static void verify_paragraphs(void)
{
    expect_body("one\rtwo", "\\pard\\sa80\\sl240\\slmult1\\cf1 one two\\par\n");
    expect_body("", "");
    expect_body("hello", "\\pard\\sa80\\sl240\\slmult1\\cf1 hello\\par\n");
    expect_body("one\ntwo\n\nthree\n", "\\pard\\sa80\\sl240\\slmult1\\cf1 one "
                                       "two\\par\n\\pard\\sa80\\sl240\\slmult1\\cf1 three\\par\n");
    expect_body("a\r\nb\r\n", "\\pard\\sa80\\sl240\\slmult1\\cf1 a b\\par\n");
    expect_body("  \n\t\n", "");
    expect_body("x \\ { }", "\\pard\\sa80\\sl240\\slmult1\\cf1 x \\\\ \\{ \\}\\par\n");
}

static void verify_unicode(void)
{
    expect_body("\xE6\x97\xA5\xE6\x9C\xAC",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 \xE6\x97\xA5\xE6\x9C\xAC\\par\n");
    expect_body("\xC3\xA9", "\\pard\\sa80\\sl240\\slmult1\\cf1 \xC3\xA9\\par\n");
    expect_body("\xEF\xBF\xBD", "\\pard\\sa80\\sl240\\slmult1\\cf1 \xEF\xBF\xBD\\par\n");
    expect_body("\xF0\x9F\x98\x80", "\\pard\\sa80\\sl240\\slmult1\\cf1 \xF0\x9F\x98\x80\\par\n");
    expect_body("A\xEF\xBF\xBD\vB", "\\pard\\sa80\\sl240\\slmult1\\cf1 A\xEF\xBF\xBD\vB\\par\n");
    expect_body(
        "`{\xEF\xBF\xBD}\\`",
        "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\f1\\fs20\\cf4 \\{\xEF\xBF\xBD\\}\\\\}\\par\n");
}

/* The closing run of `#`: it goes when a space or a tab comes before it, or when it is all
 * there is; otherwise it is text (CommonMark 4.2). */
static void verify_heading_closers(void)
{
    expect_body("# title ##", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title\\b0\\cf1\\fs22\\par\n");
    expect_body("# title #", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title\\b0\\cf1\\fs22\\par\n");
    expect_body("# title   ###   ",
                "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title\\b0\\cf1\\fs22\\par\n");
    expect_body("# title\t##", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title\\b0\\cf1\\fs22\\par\n");
    expect_body("# title \t##\t",
                "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title\\b0\\cf1\\fs22\\par\n");
    expect_body("# title#", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title#\\b0\\cf1\\fs22\\par\n");
    expect_body("# title ## x",
                "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title ## x\\b0\\cf1\\fs22\\par\n");
    expect_body("# title \\#",
                "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title #\\b0\\cf1\\fs22\\par\n");
    expect_body("# #title", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 #title\\b0\\cf1\\fs22\\par\n");
    expect_body("## ##", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 \\b0\\cf1\\fs22\\par\n");
    expect_body("# #", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body("## ##  ", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 \\b0\\cf1\\fs22\\par\n");
    /* From the independent review: an escaped hash before the run, only the last run goes,
     * several blanks after the opener, a run longer or shorter than the opener, CRLF. */
    expect_body("## foo #\\##",
                "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 foo ###\\b0\\cf1\\fs22\\par\n");
    expect_body("### foo \\###",
                "\\pard\\s3\\sb200\\sa80\\b\\cf2\\fs28 foo ###\\b0\\cf1\\fs22\\par\n");
    expect_body("# a ## ##", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 a ##\\b0\\cf1\\fs22\\par\n");
    expect_body("#   ###", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body("#\t#", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body("# \t", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body("# title#  ", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title#\\b0\\cf1\\fs22\\par\n");
    expect_body("# title ##################################",
                "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title\\b0\\cf1\\fs22\\par\n");
    expect_body("##### foo ##", "\\pard\\s5\\sb160\\sa60\\b0\\cf2\\fs22 foo\\b0\\cf1\\fs22\\par\n");
    expect_body("# title ##\r\n",
                "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title\\b0\\cf1\\fs22\\par\n");
}

/* A line of one to six `#` and nothing else is an empty heading; a `#` run followed by a
 * letter or a digit, or longer than six, is text (CommonMark 4.2, ADR 0121). */
static void verify_hash_only_headings(void)
{
    expect_body("#", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body("##", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 \\b0\\cf1\\fs22\\par\n");
    expect_body("######", "\\pard\\s6\\sb160\\sa60\\b0\\cf2\\fs22 \\b0\\cf1\\fs22\\par\n");
    expect_body("   ###", "\\pard\\s3\\sb200\\sa80\\b\\cf2\\fs28 \\b0\\cf1\\fs22\\par\n");
    expect_body("#######", "\\pard\\sa80\\sl240\\slmult1\\cf1 #######\\par\n");
    expect_body("#5 bolt", "\\pard\\sa80\\sl240\\slmult1\\cf1 #5 bolt\\par\n");
    expect_body("#hashtag", "\\pard\\sa80\\sl240\\slmult1\\cf1 #hashtag\\par\n");
    expect_body(
        "text\n#\nmore",
        "\\pard\\sa80\\sl240\\slmult1\\cf1 text\\par\n\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 "
        "\\b0\\cf1\\fs22\\par\n\\pard\\sa80\\sl240\\slmult1\\cf1 more\\par\n");
    /* From the independent review: line endings and trailing blanks, four spaces of indent
     * (indented code since #1192, CommonMark 4.4; a paragraph before), and what the line now
     * ends: it is no setext heading's text, and it closes a quote and a list instead of
     * continuing their paragraph. */
    expect_body("#\n", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body("#\r\n", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body("#   ", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body("#\t", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body("    #",
                "{\\f1\\fs20\\cf5\\highlight6\\pard\\li180\\ri180\\sb120\\sa0\\sl240\\slmult1 "
                "#\\sa120\\par\n}");
    expect_body("#\n===", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 "
                          "\\b0\\cf1\\fs22\\par\n\\pard\\sa80\\sl240\\slmult1\\cf1 ===\\par\n");
    expect_body("> text\n#",
                "\\pard\\li480\\sa80\\sl240\\slmult1\\cf3 "
                "text\\cf1\\par\n\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
    expect_body(
        "- item\n#",
        "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 {\\f0\\fs22\\cf1\\b0\\highlight0 "
        "\\bullet\\tab }item\\par\n\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 \\b0\\cf1\\fs22\\par\n");
}

static void verify_headings(void)
{
    verify_hash_only_headings();
    verify_heading_closers();
    expect_body("# Title", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 Title\\b0\\cf1\\fs22\\par\n");
    expect_body("## Sub", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 Sub\\b0\\cf1\\fs22\\par\n");
    expect_body("### Third", "\\pard\\s3\\sb200\\sa80\\b\\cf2\\fs28 Third\\b0\\cf1\\fs22\\par\n");
    expect_body("#### Four", "\\pard\\s4\\sb160\\sa60\\b0\\cf2\\fs22 Four\\b0\\cf1\\fs22\\par\n");
    expect_body("##### Five", "\\pard\\s5\\sb160\\sa60\\b0\\cf2\\fs22 Five\\b0\\cf1\\fs22\\par\n");
    expect_body("###### Six", "\\pard\\s6\\sb160\\sa60\\b0\\cf2\\fs22 Six\\b0\\cf1\\fs22\\par\n");
    expect_body("####### Seven", "\\pard\\sa80\\sl240\\slmult1\\cf1 ####### Seven\\par\n");
    expect_body("#NoSpace", "\\pard\\sa80\\sl240\\slmult1\\cf1 #NoSpace\\par\n");
    expect_body("# *Em*", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 {\\i "
                          "Em}\\b0\\cf1\\fs22\\par\n");
}

static void verify_emphasis(void)
{
    expect_body("**bold** text", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\b bold} text\\par\n");
    expect_body("__bold__", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\b bold}\\par\n");
    expect_body("*em* and _em_", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\i em} and {\\i em}\\par\n");
    expect_body("snake_case_name", "\\pard\\sa80\\sl240\\slmult1\\cf1 snake_case_name\\par\n");
    expect_body("**unclosed", "\\pard\\sa80\\sl240\\slmult1\\cf1 **unclosed\\par\n");
    expect_body("*open", "\\pard\\sa80\\sl240\\slmult1\\cf1 *open\\par\n");
    expect_body("\\*literal\\*", "\\pard\\sa80\\sl240\\slmult1\\cf1 *literal*\\par\n");
    expect_body("trailing\\", "\\pard\\sa80\\sl240\\slmult1\\cf1 trailing\\\\\\par\n");
    expect_body("A_B 1_2 x_9 Z_z", "\\pard\\sa80\\sl240\\slmult1\\cf1 A_B 1_2 x_9 Z_z\\par\n");
    expect_body("\\~ \\@ \\[x] \\{ \\a",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 ~ @ [x] \\{ \\\\a\\par\n");
    expect_body("a\rb", "\\pard\\sa80\\sl240\\slmult1\\cf1 a b\\par\n");
}

/* Edges of the inline grammar, each as CommonMark defines it . */
static void verify_inline_edges(void)
{
    /* A delimiter run next to punctuation opens only after a space or more punctuation. */
    expect_body("a.*(b)*", "\\pard\\sa80\\sl240\\slmult1\\cf1 a.{\\i (b)}\\par\n");
    expect_body("a*(b)*", "\\pard\\sa80\\sl240\\slmult1\\cf1 a*(b)*\\par\n");
    expect_body("*(a)*", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\i (a)}\\par\n");
    /* The inner run of the other width stays text. */
    expect_body("**a*b**", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\b a*b}\\par\n");
    expect_body("*a**b*", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\i a**b}\\par\n");
    /* An even number of backslashes leaves the delimiter alone; an odd number escapes it. */
    expect_body("\\\\*a*", "\\pard\\sa80\\sl240\\slmult1\\cf1 \\\\{\\i a}\\par\n");
    expect_body("\\\\\\*a*", "\\pard\\sa80\\sl240\\slmult1\\cf1 \\\\*a*\\par\n");
    /* A destination in angle brackets may hold a space, never another `<`. */
    expect_body("[a](<b c>)", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0}\\par\n");
    expect_body("[a](<b<c>)", "\\pard\\sa80\\sl240\\slmult1\\cf1 [a](<b<c>)\\par\n");
    /* A title is quoted or parenthesized, closed, and the last thing before the `)`. */
    expect_body("[a](b \"t\")", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0}\\par\n");
    expect_body("[a](b 't')", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0}\\par\n");
    expect_body("[a](b (t))", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0}\\par\n");
    expect_body("[a](b \"t\\\"u\")", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0}\\par\n");
    expect_body("[a](b \"t\" x)", "\\pard\\sa80\\sl240\\slmult1\\cf1 [a](b \"t\" x)\\par\n");
    expect_body("[a](b \"t)", "\\pard\\sa80\\sl240\\slmult1\\cf1 [a](b \"t)\\par\n");
    expect_body("[a](b  )", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0}\\par\n");
    expect_body("[a]( b)", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0}\\par\n");
    /* An escaped `)` does not close the destination. */
    expect_body("[a](b\\)", "\\pard\\sa80\\sl240\\slmult1\\cf1 [a](b)\\par\n");
    /* A code span loses one space at each end only when it has one at both and is not all spaces.
     */
    expect_body("`` ` ``", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\f1\\fs20\\cf4 `}\\par\n");
    expect_body("` a `", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\f1\\fs20\\cf4 a}\\par\n");
    expect_body("` a`", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\f1\\fs20\\cf4  a}\\par\n");
    expect_body("`  `", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\f1\\fs20\\cf4   }\\par\n");
}

/* コードブロックの見出し行に置くコピーの操作（ADR0098）。slot はノート内の通し番号。 */
#define CODE_OPEN "{\\f1\\fs20\\cf5\\highlight6"
/* #1205: the uncoloured row between two code blocks with nothing shown between them. */
#define CODE_PART "{\\pard\\sb0\\sa0\\sl-120\\slmult0\\fs2\\highlight0\\par}\n"
#define CODE_HEAD "\\pard\\li180\\ri180\\sb120\\sa80\\sl240\\slmult1 "
#define CODE_HEAD_RIGHT "\\pard\\qr\\li180\\ri0\\sb40\\sa60\\sl-260\\slmult0 "
#define CODE_FIRST "\\pard\\li180\\ri180\\sb100\\sa0\\sl240\\slmult1 "
#define CODE_LINE "\\pard\\li180\\ri180\\sb0\\sa0\\sl240\\slmult1 "
#define CODE_COPY_OPEN "{\\field{\\*\\fldinst{HYPERLINK \"nenefolio-code:"
#define CODE_COPY_CLOSE                                                                            \
    "\"}}{\\fldrslt{\\f0\\fs18\\cf9\\ul0 "                                                         \
    "\\~\\~\\~\\~\\~\\~\\~\\~\\~\\~\\~\\~\xE3\x82\xB3\xE3\x83\x94\xE3\x83\xBC\\~\\~\\~\\~}}}"

static void verify_code(void)
{
    expect_body("use `x_y` here", "\\pard\\sa80\\sl240\\slmult1\\cf1 use "
                                  "{\\f1\\fs20\\cf4 x_y} here\\par\n");
    expect_body("`unclosed", "\\pard\\sa80\\sl240\\slmult1\\cf1 `unclosed\\par\n");
    /* 言語の無いブロックも見出し行を持ち、最初のコード行は見出し行に続く段落になる。 */
    expect_body("```\nint a;\n\n  b\n```\nafter", CODE_OPEN CODE_HEAD_RIGHT CODE_COPY_OPEN
                "0" CODE_COPY_CLOSE "\\par\n" CODE_FIRST "int a;\\par\n" CODE_LINE
                "\\par\n" CODE_LINE "  b\\sa120\\par\n}"
                "\\pard\\sa80\\sl240\\slmult1\\cf1 after\\par\n");
    expect_body("```c\n*raw*\n", CODE_OPEN CODE_HEAD_RIGHT
                "{\\f0\\fs18\\cf9 c}{\\f0\\fs18\\cf9 \\u8195?}" CODE_COPY_OPEN "0" CODE_COPY_CLOSE
                "\\par\n" CODE_FIRST "*raw*\\sa120\\par\n}");
    expect_body(
        "text\n```\ncode\n```",
        "\\pard\\sa80\\sl240\\slmult1\\cf1 text\\par\n" CODE_OPEN CODE_HEAD_RIGHT CODE_COPY_OPEN
        "0" CODE_COPY_CLOSE "\\par\n" CODE_FIRST "code\\sa120\\par\n}");
    /* コピーする文字の無いブロックは従来のまま（操作も見出し行も足さない）。 */
    expect_body("```\n```", "{\\f1\\fs20\\cf5\\highlight6}");
    expect_body("```", "{\\f1\\fs20\\cf5\\highlight6}");
    expect_body("```\n\n```", "{\\f1\\fs20\\cf5\\highlight6\\pard\\li180\\ri180\\sb120\\sa0\\sl240"
                              "\\slmult1 \\sa120\\par\n}");
    expect_body("```c\n```", CODE_OPEN CODE_HEAD "{\\f0\\fs18\\cf9 c}\\sa120\\par\n}");
    expect_body("```\na\n```\n```\nb\n```", CODE_OPEN CODE_HEAD_RIGHT CODE_COPY_OPEN
                "0" CODE_COPY_CLOSE "\\par\n" CODE_FIRST
                "a\\sa120\\par\n}" CODE_OPEN CODE_PART CODE_HEAD_RIGHT CODE_COPY_OPEN
                "1" CODE_COPY_CLOSE "\\par\n" CODE_FIRST "b\\sa120\\par\n}");
}

static void verify_lists_quotes_links(void)
{
    expect_body("- one\n* two\n+ three",
                "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }one\\par\n"
                "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }two\\par\n"
                "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }three\\par\n");
    expect_body("1. first\n12. twelfth",
                "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 1.\\tab }first\\par\n"
                "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 2.\\tab }twelfth\\par\n");
    expect_body("1.nospace", "\\pard\\sa80\\sl240\\slmult1\\cf1 1.nospace\\par\n");
    expect_body("1.", "\\pard\\li440\\fi-220\\tx440\\sb0\\sa0\\sl240\\slmult1 "
                      "{\\f0\\fs22\\cf1\\b0\\highlight0 1.\\tab }\\par\n");
    expect_body("12x", "\\pard\\sa80\\sl240\\slmult1\\cf1 12x\\par\n");
    expect_body("-dash", "\\pard\\sa80\\sl240\\slmult1\\cf1 -dash\\par\n");
    expect_body("> quoted\n>bare",
                "\\pard\\li480\\sa80\\sl240\\slmult1\\cf3 quoted bare\\cf1\\par\n");
    expect_body("see [docs](https://x.example/) now",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 see "
                "{\\field{\\*\\fldinst{HYPERLINK \"HTTPS://x.example/\"}}"
                "{\\fldrslt{{\\cf4\\ul docs\\ul0}}}}{\\v  } now\\par\n");
    expect_body("[no url]", "\\pard\\sa80\\sl240\\slmult1\\cf1 [no url]\\par\n");
    expect_body("[open](", "\\pard\\sa80\\sl240\\slmult1\\cf1 [open](\\par\n");
    expect_body("[a]b", "\\pard\\sa80\\sl240\\slmult1\\cf1 [a]b\\par\n");
    expect_body("para\n- item", "\\pard\\sa80\\sl240\\slmult1\\cf1 para\\par\n"
                                "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }item\\par\n");
}

static void verify_note_text(void)
{
    struct note_text *text = nullptr;
    require(note_text_create("\xEF\xBB\xBFhi", 5, &text) == NOTE_TEXT_ACCEPTED &&
                note_text_length(text) == 2 && same_text(note_text_bytes(text), "hi"),
            "bom stripped");
    note_text_destroy(text);
    require(note_text_create("\xC3", 1, &text) == NOTE_TEXT_INVALID_UTF8, "invalid note");
    require(note_text_create("", 0, &text) == NOTE_TEXT_ACCEPTED && note_text_length(text) == 0,
            "empty note");
    note_text_destroy(text);
    note_text_destroy(nullptr);
    struct markdown_rtf *rtf = nullptr;
    require(markdown_rtf_empty(folio_theme_palette(FOLIO_THEME_LIGHT),
                               ui_font_face(FOLIO_LANGUAGE_JA), &rtf) == MARKDOWN_RTF_CONVERTED &&
                markdown_rtf_length(rtf) == strlen(header) + 1 &&
                same_text(markdown_rtf_text(rtf) + strlen(header), "}"),
            "empty document");
    markdown_rtf_destroy(rtf);
    require(markdown_rtf_empty(folio_theme_palette(FOLIO_THEME_DARK),
                               ui_font_face(FOLIO_LANGUAGE_JA), &rtf) == MARKDOWN_RTF_CONVERTED &&
                strstr(markdown_rtf_text(rtf), "\\red239\\green228\\blue234;") != nullptr,
            "dark palette in the color table");
    markdown_rtf_destroy(rtf);
    markdown_rtf_destroy(nullptr);
    struct rtf_palette dark = rtf_palette_for(FOLIO_THEME_DARK);
    struct rtf_palette light = rtf_palette_for(FOLIO_THEME_LIGHT);
    require(dark.heading.red == 0xFF && light.heading.red == 0x2C &&
                dark.code_background.red == 0x16 && light.code_background.red == 0x2C,
            "palettes differ by theme");
}

static void verify_text_buffer(void)
{
    struct text_buffer *buffer = nullptr;
    require(text_buffer_create(&buffer) == TEXT_BUFFER_ACCEPTED, "buffer");
    for (size_t index = 0; index < 100; ++index)
    {
        text_buffer_append_text(buffer, "0123456789");
    }
    text_buffer_append(buffer, "ab", 1);
    require(text_buffer_finish(buffer) == TEXT_BUFFER_ACCEPTED &&
                text_buffer_length(buffer) == 1001 && text_buffer_bytes(buffer)[1000] == 'a' &&
                text_buffer_bytes(buffer)[1001] == '\0',
            "buffer grows");
    text_buffer_destroy(buffer);
    text_buffer_destroy(nullptr);
}

/* fonttbl の \\f0 は引数で受けた face で、コードの \\f1 は同梱の等幅の face（#1223）。 */
static void expect_face(enum folio_language language)
{
    const char *face = ui_font_face(language);
    char wanted[64];
    int written = snprintf(wanted, sizeof wanted, "{\\f0\\fnil %s;}", face);
    require(written > 0 && (size_t)written < sizeof wanted, "the fonttbl entry fits");
    struct markdown_rtf *rtf = nullptr;
    require(markdown_rtf_empty(folio_theme_palette(FOLIO_THEME_LIGHT), face, &rtf) ==
                MARKDOWN_RTF_CONVERTED,
            "the empty document is built with the face");
    require(strstr(markdown_rtf_text(rtf), wanted) != nullptr, "the face is in the fonttbl");
    require(strstr(markdown_rtf_text(rtf), "{\\f1\\fmodern\\fprq1 IBM Plex Mono;}") != nullptr,
            "the code font is the bundled monospace face");
    markdown_rtf_destroy(rtf);
}

static void verify_fonttbl(void)
{
    for (size_t index = 0; index < folio_language_count; ++index)
    {
        expect_face((enum folio_language)index);
    }
    struct note_text *text = nullptr;
    require(note_text_create("abc", 3, &text) == NOTE_TEXT_ACCEPTED, "note");
    struct markdown_rtf *rtf = nullptr;
    require(markdown_rtf_create(text, folio_theme_palette(FOLIO_THEME_DARK),
                                (struct markdown_rtf_locale){ui_font_face(FOLIO_LANGUAGE_ZH_HANS),
                                                             FOLIO_LANGUAGE_ZH_HANS},
                                &rtf) == MARKDOWN_RTF_CONVERTED,
            "a document with a body is built with the face too");
    note_text_destroy(text);
    require(strstr(markdown_rtf_text(rtf), "Noto Sans SC;") != nullptr,
            "the simplified Chinese face reaches the fonttbl");
    markdown_rtf_destroy(rtf);
}

static const char plain_start[] = "\\pard\\sb0\\sa0\\sl240\\slmult1\\cf1 ";

/* 編集用の RTF（#250）が頭 + 段落の書式 + expected と完全に一致するか。 */
static void expect_plain(const char *_Nonnull input, size_t input_length,
                         const char *_Nonnull expected)
{
    struct note_text *text = nullptr;
    require(note_text_create(input, input_length, &text) == NOTE_TEXT_ACCEPTED, "plain note");
    struct markdown_rtf *rtf = nullptr;
    require(markdown_rtf_plain(text, folio_theme_palette(FOLIO_THEME_LIGHT),
                               ui_font_face(FOLIO_LANGUAGE_JA), &rtf) == MARKDOWN_RTF_CONVERTED,
            "plain convert");
    const char *whole = markdown_rtf_text(rtf);
    size_t head = strlen(header);
    size_t start = strlen(plain_start);
    require(markdown_rtf_length(rtf) == head + start + strlen(expected) &&
                memcmp(whole, header, head) == 0 && memcmp(whole + head, plain_start, start) == 0,
            "plain frame");
    if (!same_text(whole + head + start, expected))
    {
        fprintf(stderr, "  plain: %s\n  got: %s\n", input, whole + head + start);
        require(false, "plain body");
    }
    bool escaped = strchr(input, '\\') != nullptr; /* `\\b` は escape した字で、書式ではない */
    require((escaped || strstr(whole + head, "\\b") == nullptr) &&
                strstr(whole + head, "\\f1") == nullptr &&
                strstr(whole + head, "\\fs") == nullptr && strstr(whole + head, "\\ul") == nullptr,
            "the plain body has no markdown formatting");
    markdown_rtf_destroy(rtf);
    note_text_destroy(text);
}

static void verify_plain(void)
{
    /* 改行の 3 形はどれも \par 1 つ。CRLF を 2 つにしない。 */
    expect_plain("A\nB", 3, "A\\par B\\par }");
    expect_plain("A\r\nB", 4, "A\\par B\\par }");
    expect_plain("A\rB", 3, "A\\par B\\par }");
    expect_plain("A\r\n\r\nB", 6, "A\\par \\par B\\par }");
    expect_plain("A\n\rB", 4, "A\\par \\par B\\par }");
    /* 構文記号だけ escape し、TAB・VT・制御文字・UTF-8 は生のまま。 */
    expect_plain("a\\b{c}d", 7, "a\\\\b\\{c\\}d\\par }");
    expect_plain("A\tB\vC\x01"
                 "D",
                 7,
                 "A\tB\vC\x01"
                 "D\\par }");
    expect_plain("\xE6\x97\xA5\xE6\x9C\xAC", 6, "\xE6\x97\xA5\xE6\x9C\xAC\\par }");
    /* 末尾の改行を保つ。 */
    expect_plain("A\n", 2, "A\\par \\par }");
    expect_plain("A\r", 2, "A\\par \\par }");
    expect_plain("A\r\n", 3, "A\\par \\par }");
    /* Markdown の記法を解釈しない。 */
    expect_plain("# H\n- x\n`c`\n**b** [l](u)", 24,
                 "# H\\par - x\\par `c`\\par **b** [l](u)\\par }");
    expect_plain("```\ncode\n```", 12, "```\\par code\\par ```\\par }");
    /* 空の本文は頭 + \par + }。頭は閲覧の空の文書と同じバイト列で始まる。 */
    expect_plain("", 0, "\\par }");
    struct markdown_rtf *view = nullptr;
    require(markdown_rtf_empty(folio_theme_palette(FOLIO_THEME_LIGHT),
                               ui_font_face(FOLIO_LANGUAGE_JA), &view) == MARKDOWN_RTF_CONVERTED,
            "empty view");
    struct note_text *text = nullptr;
    require(note_text_create("", 0, &text) == NOTE_TEXT_ACCEPTED, "empty plain note");
    struct markdown_rtf *plain = nullptr;
    require(markdown_rtf_plain(text, folio_theme_palette(FOLIO_THEME_LIGHT),
                               ui_font_face(FOLIO_LANGUAGE_JA), &plain) == MARKDOWN_RTF_CONVERTED,
            "empty plain");
    size_t shared = markdown_rtf_length(view) - 1;
    require(memcmp(markdown_rtf_text(view), markdown_rtf_text(plain), shared) == 0,
            "the plain header is the view header");
    markdown_rtf_destroy(plain);
    markdown_rtf_destroy(view);
    note_text_destroy(text);
}

static struct markdown_rtf *_Nonnull convert_syntax(const char *_Nonnull source)
{
    struct note_text *text = nullptr;
    require(note_text_create(source, strlen(source), &text) == NOTE_TEXT_ACCEPTED, "syntax source");
    struct markdown_rtf *rtf = nullptr;
    require(markdown_rtf_create(text, folio_theme_palette(FOLIO_THEME_LIGHT),
                                (struct markdown_rtf_locale){"Noto Sans JP", FOLIO_LANGUAGE_JA},
                                &rtf) == MARKDOWN_RTF_CONVERTED,
            "syntax conversion");
    note_text_destroy(text);
    return rtf;
}

static void expect_same_rendering(const char *_Nonnull source, const char *_Nonnull canonical)
{
    struct markdown_rtf *actual = convert_syntax(source);
    struct markdown_rtf *expected = convert_syntax(canonical);
    if (markdown_rtf_length(actual) != markdown_rtf_length(expected) ||
        memcmp(markdown_rtf_text(actual), markdown_rtf_text(expected),
               markdown_rtf_length(expected)) != 0)
    {
        fprintf(stderr, "source=%s\nRTF=%s\n", source, markdown_rtf_text(actual));
        require(false, "logical line endings produce identical RTF");
    }
    markdown_rtf_destroy(actual);
    markdown_rtf_destroy(expected);
}

static void expect_breaks(const char *_Nonnull canonical, const char *_Nonnull ending)
{
    struct text_buffer *source = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "line-ending source");
    for (size_t index = 0; canonical[index] != '\0'; ++index)
    {
        if (canonical[index] == '\n')
            text_buffer_append_text(source, ending);
        else
            text_buffer_append(source, canonical + index, 1);
    }
    require(text_buffer_finish(source) == TEXT_BUFFER_ACCEPTED, "line-ending source complete");
    expect_same_rendering(text_buffer_bytes(source), canonical);
    text_buffer_destroy(source);
}

static void verify_line_endings(void)
{
    const char *canonical =
        "# first\n# second\n\nsoft\nwrap  \nhard\\\nbreak\n\n"
        "setext\n===\n\n1. item\n   continued\n2. next\n\n> quote\n> continued\n\n"
        "----\n\n~~~c\n\xE6\x97\xA5\xE6\x9C\xAC \xF0\x9F\x98\x80 {\\}\n\ncode\n~~~\n\n"
        "A | B\n--- | ---\n\xE6\x97\xA5\xE6\x9C\xAC | `a\\|b`\n\n"
        "\xF0\x9F\x98\x80 \\{brace\\} \\\\ tail\n\n~~~\nunclosed\n";
    expect_breaks(canonical, "\r");
    expect_breaks(canonical, "\r\n");
    expect_same_rendering("# first\r\n# second\r\n\rone\ntwo  \rthree\\\r\nfour\r",
                          "# first\n# second\n\none\ntwo  \nthree\\\nfour\n");
    expect_same_rendering("one\n\rtwo", "one\n\ntwo");
    expect_same_rendering("one\r\rtwo", "one\n\ntwo");
    expect_same_rendering("\r", "\n");
    expect_same_rendering("\r\n\r\n", "\n\n");
}

static void verify_line_sample(size_t offset, size_t count, const char *_Nonnull ending)
{
    size_t ending_length = strlen(ending);
    size_t length = offset + count + ending_length;
    char *source = malloc(length);
    if (source == nullptr)
        test_failure("exact-sized ordinary line storage");
    memset(source, 'x', offset + count);
    memcpy(source + offset + count, ending, ending_length);
    struct markdown_line line = markdown_line_read(source, length, offset);
    require(line.bytes == source + offset && line.length == count && line.next == length,
            "all ordinary offsets and line endings retain exact borrowed ranges");
    require(line.content == 0 && line.indent == 0 && line.prefix == 0 && line.column == 0 &&
                line.padding == 0 && line.marker == 0 && line.marker_columns == 0 &&
                line.number == 0 && line.delimiter == 0 && !line.ordered,
            "ordinary line metadata stays initialized");
    for (size_t index = 0; index < offset + count; ++index)
        require(source[index] == 'x', "borrowed source text is unchanged");
    require(memcmp(source + offset + count, ending, ending_length) == 0,
            "borrowed source ending is unchanged");
    line = markdown_line_read(source, length, line.next);
    require(line.bytes == source + length && line.length == 0 && line.next == length,
            "end query has an empty borrowed range");
    free(source);
}

static void verify_line_byte_ranges(void)
{
    const char *const endings[] = {"", "\r", "\n", "\r\n"};
    for (size_t offset = 0; offset < 8; ++offset)
        for (size_t count = 1; count <= 24; ++count)
            for (size_t index = 0; index < sizeof endings / sizeof endings[0]; ++index)
                verify_line_sample(offset, count, endings[index]);
    const char source[] = " \t日本語 😀\r\nnext";
    struct markdown_line line = markdown_line_read(source, sizeof source - 1, 0);
    require(line.content == 2 && line.indent == 4 && line.length == strlen(" \t日本語 😀") &&
                line.next == strlen(" \t日本語 😀\r\n"),
            "Unicode bytes and tab columns keep their original meanings");
}

static void verify_line_bounds(void)
{
    const char terminal[] = {'a', '\r'};
    struct markdown_line line = markdown_line_read(terminal, sizeof terminal, 0);
    require(line.length == 1 && line.next == sizeof terminal && line.bytes[0] == 'a',
            "terminal CR ends a bounded source without reading beyond it");
    line = markdown_line_read(terminal, sizeof terminal, line.next);
    require(line.length == 0 && line.next == sizeof terminal, "EOF after terminal CR is empty");
    const char sliced[] = {'a', '\r', '\n', 'b'};
    line = markdown_line_read(sliced, 2, 0);
    require(line.length == 1 && line.next == 2, "CRLF is not consumed beyond the declared length");
    const char crlf[] = {'\r', '\n'};
    line = markdown_line_read(crlf, sizeof crlf, 0);
    require(line.length == 0 && line.next == sizeof crlf, "CRLF is one empty logical line");
    const char lfcr[] = {'\n', '\r'};
    line = markdown_line_read(lfcr, sizeof lfcr, 0);
    require(line.length == 0 && line.next == 1, "LFCR starts with a separate LF boundary");
    line = markdown_line_read(lfcr, sizeof lfcr, line.next);
    require(line.length == 0 && line.next == sizeof lfcr, "LFCR has a second CR boundary");
}

static void expect_fragment(const char *_Nonnull source, const char *_Nonnull included,
                            const char *_Nonnull excluded)
{
    struct markdown_rtf *rtf = convert_syntax(source);
    const char *body = markdown_rtf_text(rtf) + strlen(header);
    if (strstr(body, included) == nullptr ||
        (excluded[0] != '\0' && strstr(body, excluded) != nullptr))
    {
        fprintf(stderr, "source=%s\nRTF=%s\n", source, body);
        require(false, "syntax fragment and forbidden interpretation");
    }
    markdown_rtf_destroy(rtf);
}

static size_t fragment_count(const char *_Nonnull text, const char *_Nonnull fragment)
{
    size_t count = 0;
    const char *cursor = text;
    while ((cursor = strstr(cursor, fragment)) != nullptr)
    {
        ++count;
        cursor += strlen(fragment);
    }
    return count;
}

static void verify_container_paths(void)
{
    expect_fragment("7. parent\n   > quote\n\n   continued\n1. next",
                    "\\li440\\sa40\\sl240\\slmult1\\cf1 continued", "1.\\tab }next");
    expect_fragment("7. parent\n   > quote\n\n   continued\n1. next", "8.\\tab }next", "");
    expect_fragment("7. parent\n   > quote\n   continued\n1. next", "quote continued\\cf1", "");
    expect_fragment("> 7. parent\n>    > quote\n>\n>    continued\n> 2. next", "8.\\tab }next",
                    "2.\\tab }next");
    expect_fragment("7. parent\n   > 2. child\n   >    continued\n\n   parent again\n2. next",
                    "8.\\tab }next", "3.\\tab }next");
    expect_fragment("- parent\n  - child\n    > quote\n\n  parent again\n- next",
                    "\\li440\\sa40\\sl240\\slmult1\\cf1 parent again", "");
    expect_fragment("7. parent\n> outside\n\n1. next", "1.\\tab }next", "8.\\tab }next");
    expect_fragment("> quote\nplain", "quote plain\\cf1", "\\cf1 plain");
    expect_fragment("> quote\n\nplain", "\\cf1 plain", "quote plain");
    expect_fragment("> quote\n# heading", "\\fs44 heading", "quote heading");
    expect_fragment("> quote\n---", "\\sl-20", "\\fs34");
    expect_fragment("> quote\nA | B\n-- | --", "\\trowd", "quote A | B");
    expect_fragment("paragraph\n+\nnext", "paragraph + next", "\\bullet");
    expect_fragment("paragraph\n2. literal", "paragraph 2. literal", "\\tab");
    expect_fragment("7. item\n2.\n3. next", "9.\\tab }next", "3.\\tab }next");
    expect_fragment("-\n  text", "\\li440\\sa40\\sl240\\slmult1\\cf1 text", "- text");
    expect_fragment("-\n\n  text", "\\pard\\sa80\\sl240\\slmult1\\cf1 text", "\\li440\\sa40");
    expect_fragment("7. first\n 1. next", "8.\\tab }next", "1.\\tab }next");
    expect_fragment("7. first\n   1. child\n1. next", "\\li880\\fi-220\\tx880", "1.\\tab }next");
    expect_fragment("7.\n\n1. next", "8.\\tab }next", "1.\\tab }next");
    expect_fragment("7.\n\n   text\n1. next", "1.\\tab }next", "8.\\tab }next");
    expect_fragment("> 7.\n>\n> 1. next", "8.\\tab }next", "1.\\tab }next");
    expect_fragment("> 7.\n\n> 1. next", "1.\\tab }next", "8.\\tab }next");
    expect_same_rendering("7. parent\r   > quote\r\r   continued\r1. next",
                          "7. parent\n   > quote\n\n   continued\n1. next");
}

static void verify_container_markers(void)
{
    expect_fragment("7. > quote\n\n   continued\n1. next", "\\li920\\fi-700\\tx920", "");
    expect_fragment("7. # heading\n1. next", "\\pard\\s1\\sb0\\sa80\\b\\cf2\\fs44\\li440",
                    "\\sb200");
    expect_fragment("7. ~~~\n   code\n   ~~~\n1. next", "7.\\tab }\\par\n{\\f1", "1.\\tab }next");
    expect_fragment("7. ~~~\n   ~~~\n1. next", "{\\f1\\fs20\\cf5\\highlight6}", "\\li620");
    expect_fragment("7. >\n1. next", "7.\\tab }\\par\n", "1.\\tab }next");
    expect_fragment("7. - child\n1. next", "7.\\tab }\\par\n\\pard\\li880\\fi-220\\tx880", "");
    expect_fragment("7. ----\n1. next", "7.\\tab }\\par\n{\\pard", "7.----");
    struct markdown_rtf *rtf = convert_syntax("7. > quote\n\n   continued\n1. next");
    require(fragment_count(markdown_rtf_text(rtf), "7.\\tab ") == 1 &&
                fragment_count(markdown_rtf_text(rtf), "8.\\tab ") == 1,
            "each item marker is emitted once across quote and parent continuation");
    markdown_rtf_destroy(rtf);
}

static void verify_container_leaves(void)
{
    expect_fragment("- A | B\n  -- | --\n  x | y\noutside", "\\cf1 outside", "{outside}\\cell");
    expect_fragment("- A | B\n-- | --", "A | B", "\\trowd");
    expect_fragment("> A | B\n> -- | --\nx | y", "\\cf1 x | y", "{x}\\cell");
    expect_fragment("- A | B\n  -- | --\n- next", "\\bullet\\tab }next", "{next}\\cell");
    expect_fragment("7. > ~~~\n   > code\n\n   continued\n1. next", "8.\\tab }next", "");
    expect_fragment("- ~~~\n  > literal\noutside", "> literal\\sa120\\par\n}", "\\cf3");
    expect_fragment("- ~~~\n\tcode\n  ~~~", "  code\\sa120", "\\cf1 code");
    expect_fragment(">\t~~~\n>\t\tcode\n>\t~~~", "\tcode\\sa120", "    code");
    expect_fragment(">    ~~~\n>\t\tcode\n>    ~~~", "   code\\sa120", "\tcode");
    expect_fragment("- ~~~\n  code\n- next", "\\bullet\\tab }next", "code next");
}

static void verify_literal_container_table(void)
{
    struct text_buffer *source = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "wide container table source");
    text_buffer_append_text(source, "7. > ");
    for (size_t column = 0; column < 64; ++column)
        text_buffer_append_text(source, "| **head** ");
    text_buffer_append_text(source, "|\n   > ");
    for (size_t column = 0; column < 64; ++column)
        text_buffer_append_text(source, "| -- ");
    text_buffer_append_text(source, "|\n   > ");
    for (size_t column = 0; column < 64; ++column)
        text_buffer_append_text(source, "| cell ");
    text_buffer_append_text(source, "|\n1. next");
    struct markdown_rtf *rtf = convert_syntax(text_buffer_bytes(source));
    const char *body = markdown_rtf_text(rtf);
    require(strstr(body, "7. > | **head**") != nullptr && strstr(body, "   > | --") != nullptr &&
                strstr(body, "   > | cell") != nullptr && fragment_count(body, "**head**") == 64 &&
                strstr(body, "\\trowd") == nullptr,
            "literal table retains every column and original nested prefix");
    require(fragment_count(body, "7.") == 1 && strstr(body, "7.\\tab ") == nullptr &&
                strstr(body, "8.\\tab }next") != nullptr,
            "literal source marker replaces synthesis while the owner sequence continues");
    markdown_rtf_destroy(rtf);
    text_buffer_destroy(source);
}

static void verify_container_columns(void)
{
    struct markdown_line line = markdown_line_read("\tcode", 5, 0);
    require(markdown_line_skip(&line, 2) && line.prefix == 1 && line.padding == 2 &&
                line.column == 2 && line.indent == 2,
            "list continuation consumes only two columns of a tab");
    require(markdown_line_skip(&line, 1) && line.padding == 1 && line.column == 3,
            "fence deindent consumes virtual padding before source bytes");
    line = markdown_line_read(">\t\tcode", 7, 0);
    require(markdown_line_quote(&line) && line.padding == 2 && line.indent == 6,
            "optional quote spacing consumes one column of a tab");
    require(markdown_line_skip(&line, 3) && line.prefix == 3 && line.padding == 3,
            "the next partial tab retains its remaining columns");
    struct markdown_line column = {.bytes = "x", .length = 1, .column = SIZE_MAX};
    require(!markdown_line_valid(column),
            "a visual column cannot exceed its consumed prefix bytes");
    struct markdown_line invalid = {.bytes = " ", .length = 1, .indent = 8};
    require(!markdown_line_skip(&invalid, 8) && invalid.prefix == 0 && invalid.column == 0,
            "an inconsistent indent cannot make column consumption exceed borrowed bytes");
    invalid = (struct markdown_line){.bytes = "x", .length = 1, .padding = 1};
    require(!markdown_line_valid(invalid), "virtual tab padding requires its source tab");
}

static void verify_container_queries(void)
{
    struct markdown_containers *owner = nullptr;
    require(markdown_containers_create(&owner) == MARKDOWN_RTF_CONVERTED, "container owner");
    require(markdown_line_valid(markdown_containers_line(owner)) &&
                markdown_containers_line(owner).bytes[0] == '\0',
            "a newly created owner exposes a valid empty borrowed line");
    struct markdown_line parent = markdown_line_read("7. parent", 9, 0);
    struct markdown_line next = markdown_line_read("2. next", 7, 0);
    require(markdown_containers_accept(owner, parent, next, MARKDOWN_PARAGRAPH_STATE_NONE) ==
                MARKDOWN_RTF_CONVERTED,
            "initial parent item");
    struct markdown_line matching = markdown_line_read("   payload", 10, 0);
    size_t calls = allocation_probe_calls();
    require(markdown_containers_match(owner, &matching) == MARKDOWN_CONTAINER_MATCH_MATCHED &&
                matching.content == 3 && allocation_probe_calls() == calls &&
                markdown_containers_marker_number(owner) == 7,
            "strict lookahead allocates nothing and does not advance the item");
    struct markdown_line outside = markdown_line_read("outside", 7, 0);
    require(markdown_containers_match(owner, &outside) == MARKDOWN_CONTAINER_MATCH_LEFT &&
                outside.prefix == 0 && markdown_containers_marker_number(owner) == 7,
            "strict scope mismatch leaves query and owner unchanged");
    require(markdown_containers_accept(owner, next, outside, MARKDOWN_PARAGRAPH_STATE_OPEN) ==
                    MARKDOWN_RTF_CONVERTED &&
                markdown_containers_event(owner) == MARKDOWN_CONTAINER_EVENT_FLUSH_REQUIRED &&
                markdown_containers_line(owner).bytes == parent.bytes &&
                markdown_containers_marker_number(owner) == 7,
            "a sibling requests flush before replacing the old item or accepted line");
    markdown_containers_consume_marker(owner);
    require(markdown_containers_accept(owner, next, outside, MARKDOWN_PARAGRAPH_STATE_NONE) ==
                    MARKDOWN_RTF_CONVERTED &&
                markdown_containers_marker_number(owner) == 8,
            "an existing sibling advances even when its source number is two");
    struct markdown_line invalid = {.bytes = "x", .length = 1, .content = 2};
    require(markdown_containers_match(owner, &invalid) == MARKDOWN_CONTAINER_MATCH_INVALID_INPUT,
            "strict mismatch and malformed borrowed query are different outcomes");
    require(markdown_containers_accept(owner, invalid, outside, MARKDOWN_PARAGRAPH_STATE_NONE) ==
                MARKDOWN_RTF_INVALID_INPUT,
            "normal acceptance validates borrowed bounds");
    markdown_containers_destroy(owner);
}

static void verify_container_style_boundaries(void)
{
    expect_fragment("7. ordered\n- bullet\n1. ordered again", "1.\\tab }ordered again", "8.\\tab ");
    expect_fragment("7. first\n3) changed\n1) next", "4)\\tab }next", "8)\\tab ");
    expect_fragment("7. parent\n   > 3. inside\n   > - bullet\n\n   resumed\n1. next",
                    "8.\\tab }next", "4.\\tab }next");
    expect_fragment("paragraph\n1.\nnext", "paragraph 1. next", "\\tab");
    expect_fragment("123456789. max\n1. next", "123456790.\\tab }next", "1.\\tab }next");
    expect_fragment("1234567890. literal", "1234567890. literal", "\\tab");
    expect_fragment("7. # title ###  \n1. next", "}title\\b0", "title ###");
    expect_fragment("# title###", "title###", "title\\b0");
}

static void verify_empty_owner_queries(void)
{
    struct markdown_containers *owner = nullptr;
    require(markdown_containers_create(&owner) == MARKDOWN_RTF_CONVERTED, "empty query owner");
    require(markdown_containers_indent(owner) == 0 && markdown_containers_quote_depth(owner) == 0 &&
                !markdown_containers_in_list(owner) && !markdown_containers_task_start(owner) &&
                markdown_containers_pending(owner) == 0,
            "empty owner has root scope and no task or pending marker");
    require(markdown_containers_marker_indent(owner) == 0 &&
                markdown_containers_marker_number(owner) == 0 &&
                markdown_containers_marker_delimiter(owner) == '.' &&
                !markdown_containers_marker_ordered(owner),
            "optional marker queries are safe before the first accepted item");
    markdown_containers_consume_marker(owner);
    struct markdown_line root = markdown_line_read("root", 4, 0);
    require(markdown_containers_match(owner, &root) == MARKDOWN_CONTAINER_MATCH_MATCHED &&
                root.prefix == 0,
            "empty scope strictly matches a root line without altering its prefix");
    require(markdown_containers_accept(owner, root, root, (enum markdown_paragraph_state)99) ==
                    MARKDOWN_RTF_INVALID_INPUT &&
                markdown_containers_line(owner).length == 0,
            "invalid paragraph enum is rejected before the accepted line changes");
    struct markdown_line invalid = {.bytes = "x", .length = 1, .content = 2};
    require(markdown_containers_accept(owner, root, invalid, MARKDOWN_PARAGRAPH_STATE_NONE) ==
                    MARKDOWN_RTF_INVALID_INPUT &&
                markdown_containers_line(owner).length == 0,
            "malformed lookahead is rejected before root scope is committed");
    markdown_containers_destroy(owner);
    markdown_containers_destroy(nullptr);
}

static void verify_borrowed_column_rejections(void)
{
    struct markdown_line line = {.bytes = "x", .length = 1, .prefix = 1};
    require(!markdown_line_valid(line), "a consumed prefix cannot be beyond the content start");
    line = (struct markdown_line){.bytes = "x", .length = 1, .marker = 2};
    require(!markdown_line_valid(line), "marker bytes must fit the remaining borrowed content");
    line = (struct markdown_line){.bytes = "x", .length = 1, .padding = 4};
    require(!markdown_line_valid(line), "one partial tab cannot retain four virtual columns");
    line = (struct markdown_line){.bytes = "x", .length = 1, .column = SIZE_MAX, .indent = 1};
    require(!markdown_line_valid(line), "visual column plus remaining indent cannot overflow");
    line = (struct markdown_line){.bytes = "x",
                                  .length = 1,
                                  .prefix = 1,
                                  .content = 1,
                                  .column = 3,
                                  .padding = 1,
                                  .indent = 1};
    require(!markdown_line_valid(line), "virtual padding requires a preceding source tab");
    line = (struct markdown_line){.bytes = "\t",
                                  .length = 1,
                                  .prefix = 1,
                                  .content = 1,
                                  .column = 2,
                                  .padding = 2,
                                  .indent = 1};
    require(!markdown_line_valid(line), "virtual padding cannot exceed the remaining indent");
    line.column = 1;
    line.padding = 1;
    require(!markdown_line_valid(line), "partial tab suffix must reach the physical tab stop");
    line = markdown_line_read("  x", 3, 0);
    require(!markdown_line_skip(&line, 3) && line.prefix == 0,
            "column removal cannot exceed known whitespace");
    line = (struct markdown_line){.bytes = "x", .length = 1, .indent = 1};
    require(!markdown_line_skip(&line, 1) && line.prefix == 0,
            "inconsistent indent metadata cannot consume a nonspace byte");
    line = markdown_line_read("    > literal", 13, 0);
    require(!markdown_line_quote(&line) && line.prefix == 0,
            "four residual columns do not open a quote");
}

static void verify_borrowed_marker_rejections(void)
{
    struct markdown_line line = {.bytes = "x", .length = 1, .content = 2};
    require(!markdown_line_quote(&line) && !markdown_line_enter_list(&line),
            "quote and item consumers reject inconsistent content bounds");
    markdown_line_list(&line);
    require(line.marker == 0, "list classification checks bounds before looking for a marker");
    line = markdown_line_read("plain", 5, 0);
    require(!markdown_line_enter_list(&line), "ordinary text cannot be entered as a list item");
    line = (struct markdown_line){.bytes = "- x", .length = 3, .marker = 1, .marker_columns = 1};
    require(!markdown_line_enter_list(&line) && line.prefix == 0,
            "marker padding must contain at least one column");
    line = (struct markdown_line){.bytes = "-x", .length = 2, .marker = 1, .marker_columns = 3};
    require(!markdown_line_enter_list(&line) && line.prefix == 0,
            "padding metadata cannot strip the nonspace body after a marker");
    line = (struct markdown_line){
        .bytes = " - x", .length = 4, .content = 1, .indent = 2, .marker = 1, .marker_columns = 2};
    require(!markdown_line_enter_list(&line) && line.prefix == 0,
            "inconsistent marker indentation is rejected without changing the query");
}

static void verify_table_query_rejections(void)
{
    struct text_buffer *out = nullptr;
    require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "table rejection output");
    struct markdown_line header_line = markdown_line_read("A | B", 5, 0);
    struct markdown_media *images = nullptr;
    require(markdown_media_create(header_line.bytes, &images) == IMAGE_READY,
            "direct image collector");
    struct markdown_render render = {.text = out, .media = images, .half_points = 22};
    struct markdown_line delimiter = markdown_line_read("-- | --", 7, 0);
    struct markdown_line invalid = {.bytes = "x", .length = 1, .content = 2};
    require(markdown_table_columns(invalid) == 0 && !markdown_table_delimiter(invalid) &&
                !markdown_table_starts(invalid, delimiter) &&
                !markdown_table_starts(header_line, invalid),
            "borrowed table classifiers reject malformed header and delimiter queries");
    require(
        markdown_table_row(render, invalid, delimiter,
                           (struct markdown_table_format){.kind = MARKDOWN_ROW_KIND_HEADER}) ==
                MARKDOWN_RTF_INVALID_INPUT &&
            markdown_table_row(render, header_line, invalid,
                               (struct markdown_table_format){.kind = MARKDOWN_ROW_KIND_BODY}) ==
                MARKDOWN_RTF_INVALID_INPUT &&
            text_buffer_length(out) == 0,
        "native row rejects malformed queries before appending partial RTF");
    struct text_buffer *wide = nullptr;
    require(text_buffer_create(&wide) == TEXT_BUFFER_ACCEPTED, "native ceiling delimiter");
    for (size_t column = 0; column < 64; ++column)
        text_buffer_append_text(wide, "| -- ");
    text_buffer_append_text(wide, "|");
    delimiter = markdown_line_read(text_buffer_bytes(wide), text_buffer_length(wide), 0);
    require(markdown_table_row(render, header_line, delimiter,
                               (struct markdown_table_format){.kind = MARKDOWN_ROW_KIND_HEADER}) ==
                    MARKDOWN_RTF_INVALID_INPUT &&
                text_buffer_length(out) == 0,
            "native row API rejects more than sixty-three columns rather than truncating");
    text_buffer_destroy(wide);
    markdown_media_destroy(images);
    text_buffer_destroy(out);
}

static void verify_nested_leaf_boundaries(void)
{
    expect_fragment("~~~\ncode\n~~~ \t\noutside", "\\cf1 outside", "~~~");
    expect_fragment("~~~\ncode\n    ~~~\n~~~\noutside", "    ~~~\\sa120", "code outside");
    expect_fragment("   ~~~\ncode\n~~~", " code\\sa120", "   code");
    expect_fragment("> A | B\n> -- | --\n> > nested", "\\li960\\sa80", "{> nested}\\cell");
    expect_fragment("7. parent\n   > A | B\n   > -- | --\n\n   resumed\n1. next", "8.\\tab }next",
                    "1.\\tab }next");
    expect_fragment("> A | B\n-- | --", "A | B", "\\trowd");
    expect_fragment("A | B\n--x | --", "--x | --", "\\trowd");
    struct markdown_rtf *rtf = convert_syntax("| \tA\t | B\t |\n| -- | -- |\n| \tx\t | y\t |");
    const char *body = markdown_rtf_text(rtf);
    require(strchr(body, '\t') == nullptr && strstr(body, "{\\b A}\\cell") != nullptr &&
                strstr(body, "{x}\\cell") != nullptr,
            "table cell leading and trailing tabs are trimmed as syntactic whitespace");
    markdown_rtf_destroy(rtf);
}

static void verify_new_blocks(void)
{
    expect_fragment("----", "\\sl-20\\slmult0\\fs2\\highlight3\\par}", "----");
    expect_fragment("- - -", "\\sl-20", "\\bullet");
    expect_fragment("* * *", "\\sl-20", "\\bullet");
    expect_fragment("_ _ _", "\\sl-20", "\\i ");
    expect_fragment("title\n----", "\\fs34 title", "\\sl-20");
    expect_fragment("title\n===", "\\fs44 title", "===");
    expect_fragment("a  \nb\\\nc\nd", "a\\line b\\line c d", "  ");
    expect_fragment("1) one\n9) two", "2)\\tab }two", "9)");
    expect_fragment("0. zero\n4. next", "1.\\tab }next", "4.");
    expect_fragment("paragraph\n2. literal", "paragraph 2. literal", "\\tab");
    expect_fragment("paragraph\n1. item", "1.\\tab }item", "paragraph 1.");
    expect_fragment("- parent\n  - child\n- next", "\\li880\\fi-220", "child next");
    expect_fragment("1. one\n\n   continued\n\n2. two", "2.\\tab }two", "1.\\tab }two");
    expect_fragment("> - item\n>   continued", "\\li920\\fi-220", "\\cf3 continued");
    expect_fragment("> > ## nested", "\\fs34\\li960 nested", "> ##");
}

static void verify_image_alt_literal(void)
{
    expect_body("![**alt**](**destination**)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 " IMAGE0 "**alt**\\par\n");
    expect_body("![**alt**](destination)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 " IMAGE0 "**alt**\\par\n");
    expect_body("![alt](**destination**)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 " IMAGE0 "alt\\par\n");
    expect_body("![**alt** and ~~strike~~ and `code` and [link](url)](destination)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 " IMAGE0 "**alt** and ~~strike~~ and `code` and "
                "[link](url)\\par\n");
    expect_body("**before   ![**inside**](url) after**",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\b before   " IMAGE0
                "**inside** after}\\par\n");
    expect_body("**outside ![inside**](url) tail**",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\b outside " IMAGE0 "inside** tail}\\par\n");
    expect_body("[before   ![**inside**](url) after](outer)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul before   " IMAGE0 "**inside** "
                "after\\ul0}\\par\n");
    expect_body("![escaped \\*mark* and 日本 {x}](url)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 " IMAGE0
                "escaped \\\\*mark* and 日本 \\{x\\}\\par\n");
    expect_body("![line\nbreak](url)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 " IMAGE0 "line break\\par\n");
    expect_body("![**a](u)**", "\\pard\\sa80\\sl240\\slmult1\\cf1 " IMAGE0 "**a**\\par\n");
    expect_fragment("![**open**](url", "{\\b open}", "![**open**](url)");
    expect_fragment("| ![a\\|b](url) |\n|---|\n| c |", "" IMAGE0 "a|b", "\\\\|");
}

static void verify_image_boundaries(void)
{
    expect_body("[\\![**a**](u)](v)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul ![{\\b a}](u)\\ul0}\\par\n");
    expect_body("[\\\\![**a**](u)](v)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul \\\\" IMAGE0 "**a**\\ul0}\\par\n");
    expect_body("[![a](b](c))", "\\pard\\sa80\\sl240\\slmult1\\cf1 [" IMAGE0 "a\\par\n");
    expect_body("[![a](b]x)", "\\pard\\sa80\\sl240\\slmult1\\cf1 [" IMAGE0 "a\\par\n");
    expect_body("[![a](b[c)](v)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul " IMAGE0 "a\\ul0}\\par\n");
    expect_body("[![a](b (title]x))](v)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul " IMAGE0 "a\\ul0}\\par\n");
    expect_body("[![a](b`x](c)) tail`",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 [" IMAGE0 "a tail`\\par\n");
    expect_body("[label]( ![hidden](url) )",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul label\\ul0}\\par\n");
    expect_body("![`[code](url)`](destination)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 " IMAGE0 "`[code](url)`\\par\n");
    expect_body("[label `![x](url)` after](outer)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul label "
                "{\\f1\\fs20\\cf4 ![x](url)} after\\ul0}\\par\n");
}

void run_markdown_link_tests(void)
{
    verify_image_alt_literal();
    verify_image_boundaries();
    expect_body("[a]([b) [x](v)](u)", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0} "
                                      "{\\cf4\\ul x\\ul0}](u)\\par\n");
    expect_body("[a]([b](u)) [x](v)", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0} "
                                      "{\\cf4\\ul x\\ul0}\\par\n");
    expect_body("[a](u)[x](v)", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0}"
                                "{\\cf4\\ul x\\ul0}\\par\n");
    expect_body("[**a**](u) plain",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul {\\b a}\\ul0} plain\\par\n");
    expect_body("**[a](u)** [x](v)", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\b {\\cf4\\ul a\\ul0}} "
                                     "{\\cf4\\ul x\\ul0}\\par\n");
    expect_body("`[a](u)` [x](v)", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\f1\\fs20\\cf4 [a](u)} "
                                   "{\\cf4\\ul x\\ul0}\\par\n");
    expect_body("[a](`u) tail`) [x](v)", "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\cf4\\ul a\\ul0} "
                                         "tail`) {\\cf4\\ul x\\ul0}\\par\n");
    expect_fragment("*before [x](foo*) after", "*before {\\cf4\\ul x\\ul0} after", "\\i ");
    expect_fragment("*before [x](foo) after*", "{\\i before {\\cf4\\ul x\\ul0} after}", "foo");
    expect_fragment("![alt](url)", "" IMAGE0 "alt", "\\ul");
    expect_body("\\![label](url)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 !{\\cf4\\ul label\\ul0}\\par\n");
    expect_body("\\\\![alt](url)", "\\pard\\sa80\\sl240\\slmult1\\cf1 \\\\" IMAGE0 "alt\\par\n");
    expect_body("\\\\\\![label](url)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 \\\\!{\\cf4\\ul label\\ul0}\\par\n");
    expect_body("! [label](url)",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 ! {\\cf4\\ul label\\ul0}\\par\n");
    expect_body("`\\![label](url)`",
                "\\pard\\sa80\\sl240\\slmult1\\cf1 {\\f1\\fs20\\cf4 \\\\![label](url)}\\par\n");
    expect_body("\\![label](url", "\\pard\\sa80\\sl240\\slmult1\\cf1 ![label](url\\par\n");
    expect_body("\\![label(url)", "\\pard\\sa80\\sl240\\slmult1\\cf1 ![label(url)\\par\n");
}

static void verify_new_inline(void)
{
    expect_fragment("*a **b* c**", "*a {\\b b* c}", "\\i ");
    expect_fragment("~~gone~~ tail", "{\\strike gone} tail", "~~");
    expect_fragment("~~unclosed", "~~unclosed", "\\strike");
    expect_fragment("``a`b``", "{\\f1\\fs20\\cf4 a`b}", "``");
    expect_fragment("` a `", "\\cf4 a}", " a ");
    expect_fragment("`  `", "\\cf4   }", "``");
    expect_fragment("`a\\`b`", "\\cf4 a\\\\}b`", "\\cf4 a`b");
    expect_fragment("\\\\`code`", "\\\\{\\f1\\fs20\\cf4 code}", "`code`");
    expect_fragment("\\`literal", "`literal", "\\f1");
    expect_fragment("``a\nb``", "\\cf4 a b}", "\\line");
    expect_fragment("# **bold** tail", "{\\b bold} tail", "\\b0  tail");
    run_markdown_link_tests();
    expect_fragment("\\~~literal\\~~", "~~literal~~", "\\strike");
    expect_fragment("~~~ lang\nraw\n```\n~~~~", "raw\\par\n", "~~~~");
    expect_fragment("````\na\n```\nb\n````", "```\\par\n", "\\cf1 b");
    expect_fragment("- item\n  ```\n  code\noutside", "\\cf1 outside", "code outside");
    expect_fragment("```\na\n``` trailing\nb\n```", "``` trailing\\par\n", "\\cf1 b");
}

void run_markdown_table_setext_tests(void)
{
    expect_body("a\\|b\n---", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 a|b\\b0\\cf1\\fs22\\par\n");
}

void run_markdown_table_bare_tests(void)
{
    expect_fragment("head\n|---|", "\\trowd", "\\cf1 head |---|");
}

static void verify_table_start_queries(void)
{
    struct markdown_line delimiter = markdown_line_read("|---|", 5, 0);
    static const char *_Nonnull const rejected[] = {"", "  ", "# title|", "***", "~~~lang|"};
    for (size_t index = 0; index < sizeof rejected / sizeof rejected[0]; ++index)
        require(!markdown_table_starts(
                    markdown_line_read(rejected[index], strlen(rejected[index]), 0), delimiter),
                "blank, heading, thematic and fence cannot start a table");
    struct markdown_line header_line = markdown_line_read("head", 4, 0);
    require(markdown_table_starts(header_line, delimiter), "one-column header needs no pipe");
    delimiter = markdown_line_read(":---:", 5, 0);
    require(markdown_table_starts(header_line, delimiter), "colon delimiter needs no pipe");
    delimiter = markdown_line_read("---", 3, 0);
    require(!markdown_table_starts(markdown_line_read("a\\|b", 4, 0), delimiter) &&
                !markdown_table_starts(markdown_line_read("|head|", 6, 0), delimiter),
            "setext delimiter wins independently of header pipe spelling");
}

static void verify_table_start_headings(void)
{
    run_markdown_table_setext_tests();
    expect_body("|head|\n---", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 "
                               "|head|\\b0\\cf1\\fs22\\par\n");
    expect_body("head\n--", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 head\\b0\\cf1\\fs22\\par\n");
    expect_body("head\n-", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 head\\b0\\cf1\\fs22\\par\n");
    expect_body("head\n===", "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 head\\b0\\cf1\\fs22\\par\n");
    expect_body("before\n|head|\n---", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 before "
                                       "|head|\\b0\\cf1\\fs22\\par\n");
    expect_body("before\n---\n|---|",
                "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 before\\b0\\cf1\\fs22\\par\n"
                "\\pard\\sa80\\sl240\\slmult1\\cf1 |---|\\par\n");
    expect_body("before\n===\n|---|",
                "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 before\\b0\\cf1\\fs22\\par\n"
                "\\pard\\sa80\\sl240\\slmult1\\cf1 |---|\\par\n");
    expect_fragment("===\n|---|", "{\\b ===}\\cell", "\\fs44");
}

static void verify_table_start_blocks(void)
{
    expect_body("# title|\n|---|",
                "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 title|\\b0\\cf1\\fs22\\par\n"
                "\\pard\\sa80\\sl240\\slmult1\\cf1 |---|\\par\n");
    expect_body("~~~lang|\n|---|\n~~~\ntail",
                "{\\f1\\fs20\\cf5\\highlight6\\pard\\qr\\li180\\ri0\\sb40\\sa60\\sl-260\\slmult0 "
                "{\\f0\\fs18\\cf9 lang|}{\\f0\\fs18\\cf9 \\u8195?}" CODE_COPY_OPEN
                "0" CODE_COPY_CLOSE "\\par\n\\pard\\li180\\ri180\\sb100\\sa0\\sl240\\slmult1 "
                "|---|\\sa120\\par\n}\\pard\\sa80\\sl240\\slmult1\\cf1 tail\\par\n");
    expect_body("***\n|---|", "{\\pard\\sb0\\sa0\\sl-240\\slmult0\\fs2\\highlight0\\par}\n{"
                              "\\pard\\sb0\\sa0\\sl-20\\slmult0\\fs2\\highlight3\\par}\n{"
                              "\\pard\\sb0\\sa0\\sl-240\\slmult0\\fs2\\highlight0\\par}\n"
                              "\\pard\\sa80\\sl240\\slmult1\\cf1 |---|\\par\n");
    expect_body("\n|---|", "\\pard\\sa80\\sl240\\slmult1\\cf1 |---|\\par\n");
}

static void verify_table_start_containers(void)
{
    expect_body("> a\\|b\n> ---", "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34\\li480 "
                                  "a|b\\b0\\cf1\\fs22\\par\n");
    expect_body("- a\\|b\n  ---", "\\pard\\s2\\sb0\\sa80\\b\\cf2\\fs34\\li440\\fi-220\\tx440 "
                                  "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }"
                                  "a|b\\b0\\cf1\\fs22\\par\n");
    expect_body("> quote\nlazy\\|text\n---",
                "\\pard\\li480\\sa80\\sl240\\slmult1\\cf3 quote lazy|text\\cf1\\par\n"
                "{\\pard\\sb0\\sa0\\sl-240\\slmult0\\fs2\\highlight0\\par}\n{\\pard\\sb0\\sa0\\sl-"
                "20\\slmult0\\fs2\\highlight3\\par}\n{\\pard\\sb0\\sa0\\sl-"
                "240\\slmult0\\fs2\\highlight0\\par}\n");
    expect_body("> a\n:---:", "\\pard\\li480\\sa80\\sl240\\slmult1\\cf3 a :---:\\cf1\\par\n");
    expect_fragment("> head\n> |---|\n> cell", "\\trleft480", "\\cf3 head");
    expect_fragment("- head\n  |---|\n  cell", "\\trleft440", "{\\b - head}");
    expect_fragment("> quote\nhead\n|---|", "\\trleft0", "\\trleft480");
}

void run_markdown_table_start_tests(void)
{
    verify_table_start_queries();
    verify_table_start_headings();
    verify_table_start_blocks();
    verify_table_start_containers();
    run_markdown_table_bare_tests();
    expect_fragment("head\n:---:", "\\qc {\\b head}\\cell", "\\cf1 head :---:");
    expect_fragment("a\\|b\n|---|", "{\\b a|b}\\cell", "\\\\|");
    expect_fragment("a"
                    "\\\\"
                    "\\|"
                    "b\n|---|",
                    "{\\b a\\\\|b}\\cell", "\\cellx4500");
    expect_fragment("a\\\\|b\n--- | ---", "{\\b a\\\\}\\cell", "a\\\\|b");
    expect_fragment("A | B\n--- | ---", "{\\b B}\\cell", "A | B");
    expect_body("A | B\n:---:", "\\pard\\sa80\\sl240\\slmult1\\cf1 A | B :---:\\par\n");
    expect_body("head\n|::|", "\\pard\\sa80\\sl240\\slmult1\\cf1 head |::|\\par\n");
}

static void verify_tables(void)
{
    run_markdown_table_start_tests();
    expect_fragment("A | B\n:--- | ---:\nx | y", "\\trowd", ":---");
    expect_fragment("| A | B |\n| :--: | -- |\n| x | y |", "\\qc {\\b A}", "| A");
    expect_fragment("A | B\n--- | ---\nx", "{x}\\cell ", "\\cf1 x");
    expect_fragment("A | B\n--- | ---\nx | y | ignored", "{y}\\cell ", "ignored");
    expect_fragment("A | B\n--- | ---\n`a\\|b` | ~~x~~", "\\cf4 a|b}", "a\\\\|b");
    expect_fragment("A | B\n--- | ---\n# heading | x", "\\fs44 heading | x", "{# heading");
    expect_fragment("A | B\n--- | ---\n~~~ lang | x\ncode\n~~~", "\\highlight6", "{~~~ lang");
    expect_fragment("A | B\n---", "A | B", "\\trowd");
}

static void verify_large_syntax(void)
{
    struct text_buffer *source = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "large source buffer");
    for (size_t index = 0; index < 20000; ++index)
        text_buffer_append_text(source, "[");
    text_buffer_append_text(source, "\ntext");
    expect_fragment(text_buffer_bytes(source), "text", "\\ul");
    text_buffer_destroy(source);
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "space source buffer");
    text_buffer_append_text(source, "text");
    for (size_t index = 0; index < 20000; ++index)
        text_buffer_append_text(source, " ");
    text_buffer_append_text(source, "\nnext");
    expect_fragment(text_buffer_bytes(source), "text\\line next", "  ");
    text_buffer_destroy(source);
}

static void verify_deep_and_wide(void)
{
    struct text_buffer *source = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "nested source");
    for (size_t depth = 0; depth < 512; ++depth)
    {
        for (size_t column = 0; column < depth; ++column)
            text_buffer_append_text(source, "  ");
        text_buffer_append_text(source, "- nested\n");
    }
    text_buffer_append_text(source, "\nend");
    expect_fragment(text_buffer_bytes(source), "end", "- nested");
    text_buffer_destroy(source);
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "wide source");
    for (size_t row = 0; row < 3; ++row)
    {
        for (size_t column = 0; column < 64; ++column)
            text_buffer_append_text(source, row == 1 ? "| --- " : "| **cell** ");
        text_buffer_append_text(source, "|\n");
    }
    expect_fragment(text_buffer_bytes(source), "**cell**", "\\trowd");
    expect_fragment(text_buffer_bytes(source), "|\\par\n", "\\b ");
    text_buffer_destroy(source);
}

static void verify_deep_mixed_containers(void)
{
    struct text_buffer *source = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "mixed depth source");
    for (size_t depth = 0; depth < 256; ++depth)
        text_buffer_append_text(source, "- > ");
    text_buffer_append_text(source, "deep\n\nroot");
    struct markdown_rtf *rtf = convert_syntax(text_buffer_bytes(source));
    require(strstr(markdown_rtf_text(rtf), "\\li235520") != nullptr &&
                strstr(markdown_rtf_text(rtf), "\\cf1 root\\par") != nullptr &&
                fragment_count(markdown_rtf_text(rtf), "\\bullet\\tab ") == 256,
            "512 ordered container frames terminate, retain every item, and return to root");
    markdown_rtf_destroy(rtf);
    text_buffer_destroy(source);
}

static void verify_wide_delimiter_cells(void)
{
    struct text_buffer *source = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "wide invalid delimiter source");
    for (size_t index = 0; index < 64; ++index)
        text_buffer_append_text(source, index == 63 ? "| :: " : "| --- ");
    text_buffer_append_text(source, "|");
    struct markdown_line line =
        markdown_line_read(text_buffer_bytes(source), text_buffer_length(source), 0);
    require(!markdown_table_delimiter(line), "invalid sixty-fourth delimiter cell is not a table");
    text_buffer_destroy(source);
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "wide empty delimiter source");
    for (size_t index = 0; index < 64; ++index)
        text_buffer_append_text(source, index == 63 ? "|  " : "| --- ");
    text_buffer_append_text(source, "|");
    line = markdown_line_read(text_buffer_bytes(source), text_buffer_length(source), 0);
    require(!markdown_table_delimiter(line), "empty sixty-fourth delimiter cell is not a table");
    text_buffer_destroy(source);
}

static size_t verify_render_allocation(const char *_Nonnull source)
{
    struct note_text *text = nullptr;
    require(note_text_create(source, strlen(source), &text) == NOTE_TEXT_ACCEPTED, "OOM source");
    struct markdown_rtf *sentinel = nullptr;
    require(markdown_rtf_empty(folio_theme_palette(FOLIO_THEME_LIGHT), "Noto Sans JP", &sentinel) ==
                MARKDOWN_RTF_CONVERTED,
            "OOM sentinel");
    bool finished = false;
    size_t rejected = 0;
    for (size_t fail = 1; fail < 200 && !finished; ++fail)
    {
        allocation_probe_fail_at(fail);
        struct markdown_rtf *out = sentinel;
        enum markdown_rtf_outcome result = markdown_rtf_create(
            text, folio_theme_palette(FOLIO_THEME_LIGHT),
            (struct markdown_rtf_locale){"Noto Sans JP", FOLIO_LANGUAGE_JA}, &out);
        size_t calls = allocation_probe_calls();
        allocation_probe_fail_at(0);
        if (calls == 0)
            printf("Markdown allocation injection inactive in canonical build\n");
        if (result == MARKDOWN_RTF_OUT_OF_MEMORY)
        {
            require(out == sentinel, "OOM keeps the output unchanged");
            ++rejected;
        }
        if (result == MARKDOWN_RTF_CONVERTED)
        {
            markdown_rtf_destroy(out);
            finished = true;
        }
    }
    require(finished, "syntax allocation exhaustion reaches success");
    printf("Markdown syntax allocation exhaustion completed: rejected=%zu\n", rejected);
    markdown_rtf_destroy(sentinel);
    note_text_destroy(text);
    return rejected;
}

static void verify_syntax_allocation(void)
{
    (void)verify_render_allocation("```python\ndef f():\n    return \"text\" # comment\n```\n\n"
                                   "```c\nint n = 42; /* block */\n```\n");
    (void)verify_render_allocation(
        "paragraph\nline2\nline3\nline4\nline5\nline6\nline7\nline8\nline9\nline10"
        "\n\n- parent\n  - child\n    > > > > > > > > > quote\n\nA | B\n-- | "
        "--\n`x` | ~~y~~\n\ntail");
    (void)verify_render_allocation("<https://example.com/a_b> **&amp;&#x1F600;**\n\n---\n\n"
                                   "| <mail@example.org> | &#123; |\n| -- | -- |\n"
                                   "| `&amp;` | ![&amp;](url) |");
}

static char *_Nonnull view_fixture_bytes(size_t length)
{
    char *bytes = malloc(length == 0 ? 1 : length);
    if (bytes == nullptr)
    {
        test_failure("borrowed view fixture allocation");
        exit(1);
    }
    return bytes;
}

static void verify_view_partition(const size_t *_Nonnull lengths, size_t count)
{
    require(count <= 64, "borrowed fixture span bound");
    struct markdown_span spans[64];
    char *sources[64];
    size_t length = count == 0 ? 0 : count - 1;
    for (size_t index = 0; index < count; ++index)
        length += lengths[index];
    char *expected = view_fixture_bytes(length);
    size_t offset = 0;
    const char pattern[] = "a日本語z";
    for (size_t index = 0; index < count; ++index)
    {
        char *bytes = view_fixture_bytes(lengths[index]);
        sources[index] = bytes;
        spans[index] =
            (struct markdown_span){.bytes = bytes, .length = lengths[index], .offset = offset};
        for (size_t local = 0; local < lengths[index]; ++local)
        {
            bytes[local] = pattern[(index + local) % (sizeof pattern - 1)];
            expected[offset++] = bytes[local];
        }
        if (index + 1 < count)
            expected[offset++] = '\n';
    }
    struct markdown_view view = {.spans = spans, .count = count, .length = length};
    require(offset == length, "independent concatenation has the expected length");
    require(markdown_view_valid(view), "independent concatenation forms a valid view");
    for (size_t index = 0; index < length; ++index)
    {
        require(markdown_view_at(view, index) == expected[index],
                "forward borrowed byte and virtual LF");
        size_t reverse = length - index - 1;
        require(markdown_view_at(view, reverse) == expected[reverse],
                "reverse borrowed byte and virtual LF");
    }
    require(markdown_view_at(view, length) == '\0', "view end never reads borrowed storage");
    require(markdown_view_at(view, SIZE_MAX) == '\0', "maximum index never reads borrowed storage");
    for (size_t index = 0; index < count; ++index)
    {
        require(memcmp(sources[index], expected + spans[index].offset, lengths[index]) == 0,
                "borrowed storage is unchanged");
        free(sources[index]);
    }
    free(expected);
}

static void verify_view_count(size_t count)
{
    const size_t widths[] = {0, 1, 2, 7, 31, 127, 511, 2047};
    size_t lengths[64] = {0};
    verify_view_partition(lengths, count);
    for (size_t index = 0; index < count; ++index)
        lengths[index] = 17;
    verify_view_partition(lengths, count);
    for (size_t index = 0; index < count; ++index)
        lengths[index] = widths[index % (sizeof widths / sizeof widths[0])];
    verify_view_partition(lengths, count);
    for (size_t index = 0; index < count; ++index)
        lengths[index] = 1;
    lengths[0] = 2047;
    verify_view_partition(lengths, count);
    lengths[0] = 1;
    if (count != 0)
        lengths[count - 1] = 2047;
    verify_view_partition(lengths, count);
    for (size_t index = 0; index < count; ++index)
        lengths[index] = 1;
    if (count > 2)
    {
        lengths[count / 2] = 2047;
        verify_view_partition(lengths, count);
        lengths[count / 2] = 0;
        verify_view_partition(lengths, count);
    }
}

static void verify_large_view_indices(void)
{
    struct markdown_span spans[32];
    size_t offset = 0;
    for (size_t index = 0; index < 32; ++index)
    {
        size_t length = index == 16 ? SIZE_MAX - 62 : 1;
        spans[index] = (struct markdown_span){.bytes = "x", .length = length, .offset = offset};
        offset += length;
        if (index + 1 < 32)
            ++offset;
    }
    struct markdown_view view = {.spans = spans, .count = 32, .length = SIZE_MAX};
    require(offset == SIZE_MAX && markdown_view_valid(view),
            "maximum length has consistent span offsets");
    require(markdown_view_at(view, SIZE_MAX - 30) == '\n',
            "large middle span is queried only at its virtual LF");
    require(markdown_view_at(view, SIZE_MAX - 29) == 'x',
            "large index reaches the small span after the middle");
    require(markdown_view_at(view, SIZE_MAX) == '\0', "maximum view end remains outside the input");
}

static void verify_view_partitions(void)
{
    const size_t counts[] = {0, 1, 2, 3, 4, 5, 7, 8, 9, 16, 31, 32, 33, 64};
    for (size_t sample = 0; sample < sizeof counts / sizeof counts[0]; ++sample)
        verify_view_count(counts[sample]);
    verify_large_view_indices();
    const struct markdown_span spans[] = {{.bytes = "", .length = SIZE_MAX - 2, .offset = 0},
                                          {.bytes = "Q", .length = 1, .offset = SIZE_MAX - 1}};
    struct markdown_view view = {.spans = spans, .count = 2, .length = SIZE_MAX};
    require(markdown_view_valid(view) && markdown_view_at(view, SIZE_MAX - 2) == '\n' &&
                markdown_view_at(view, SIZE_MAX - 1) == 'Q' &&
                markdown_view_at(view, SIZE_MAX) == '\0',
            "maximum length arithmetic reads only virtual LF and the small final span");
}

static void verify_borrowed_input(void)
{
    struct markdown_span span = {.bytes = "x", .length = 1, .offset = 2};
    struct markdown_view view = {.spans = &span, .count = 1, .length = 1};
    struct text_buffer *out = nullptr;
    require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "invalid input output");
    struct markdown_media *images = nullptr;
    require(markdown_media_create(span.bytes, &images) == IMAGE_READY, "direct image collector");
    struct markdown_render render = {.text = out, .media = images, .half_points = 22};
    require(markdown_inline_tokens_render(render, view) == MARKDOWN_RTF_INVALID_INPUT &&
                text_buffer_length(out) == 0,
            "inconsistent borrowed offsets are typed invalid input");
    view.count = 0;
    require(!markdown_view_valid(view) && markdown_view_at(view, 0) == '\0',
            "empty borrowed spans never access memory for a positive length");
    struct markdown_line line = {.bytes = "x", .length = 1, .content = 2};
    require(!markdown_line_valid(line) && markdown_line_heading(line) == 0,
            "line source bounds are checked before classification");
    struct markdown_line header_line = markdown_line_read("A | B", 5, 0);
    struct markdown_line delimiter = markdown_line_read("-- | --", 7, 0);
    require(
        markdown_table_row(render, header_line, delimiter,
                           (struct markdown_table_format){.kind = (enum markdown_row_kind)99}) ==
                MARKDOWN_RTF_INVALID_INPUT &&
            text_buffer_length(out) == 0,
        "invalid row enum is rejected before any RTF is appended");
    markdown_media_destroy(images);
    text_buffer_destroy(out);
}

static void expect_table_indent(const char *_Nonnull source, size_t indent_twips)
{
    struct markdown_rtf *rtf = convert_syntax(source);
    const char *body = markdown_rtf_text(rtf);
    char row[64];
    char first[64];
    char second[64];
    snprintf(row, sizeof row, "\\trowd\\trgaph80\\trleft%zu\\", indent_twips);
    snprintf(first, sizeof first, "\\cellx%zu\\", indent_twips + 4500);
    snprintf(second, sizeof second, "\\cellx%zu\\", indent_twips + 9000);
    require(fragment_count(body, row) == 2 && fragment_count(body, first) == 2 &&
                fragment_count(body, second) == 2,
            "header and body share canonical container indent and absolute cell edges");
    require(strstr(body, "\\pard\\sa80\\sl240\\slmult1\\cf1 Tail\\par") != nullptr,
            "following root paragraph restores ordinary indentation and cell style");
    markdown_rtf_destroy(rtf);
}

static void verify_table_indentation(void)
{
    expect_table_indent("H_A | H_B\n-- | --\nx | y\n\nTail", 0);
    expect_table_indent("> H_A | H_B\n> -- | --\n> x | y\n\nTail", 480);
    expect_table_indent("7. H_A | H_B\n   -- | --\n   x | y\n\nTail", 440);
    expect_table_indent("- > H_A | H_B\n  > -- | --\n  > x | y\n\nTail", 920);
    expect_table_indent("> - H_A | H_B\n>   -- | --\n>   x | y\n\nTail", 920);
    struct markdown_rtf *rtf =
        convert_syntax("7. H_A | H_B\n   -- | --\n   x | y\n1. next\n\nTail");
    const char *body = markdown_rtf_text(rtf);
    require(fragment_count(body, "7.\\tab ") == 1 && fragment_count(body, "8.\\tab }next") == 1 &&
                fragment_count(body, "\\trowd") == 2,
            "native table marker occurs once and following sibling retains numbering");
    markdown_rtf_destroy(rtf);
}

static void verify_table_format_limits(void)
{
    require(markdown_table_native(1, 0) && markdown_table_native(63, 32767) &&
                !markdown_table_native(0, 0) && !markdown_table_native(64, 0) &&
                !markdown_table_native(2, 32768) && !markdown_table_native(2, SIZE_MAX),
            "one product range predicate includes both boundaries and rejects excess");
    struct text_buffer *out = nullptr;
    require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "table format boundary output");
    struct markdown_line line = markdown_line_read("A | B", 5, 0);
    struct markdown_line delimiter = markdown_line_read("-- | --", 7, 0);
    struct markdown_media *images = nullptr;
    require(markdown_media_create(line.bytes, &images) == IMAGE_READY, "table image collector");
    struct markdown_render render = {.text = out, .media = images, .half_points = 22};
    struct markdown_table_format format = {.kind = MARKDOWN_ROW_KIND_HEADER, .indent_twips = 32768};
    require(markdown_table_row(render, line, delimiter, format) == MARKDOWN_RTF_INVALID_INPUT &&
                text_buffer_length(out) == 0,
            "above-policy indent is rejected before output or overflow");
    format.indent_twips = SIZE_MAX;
    require(markdown_table_row(render, line, delimiter, format) == MARKDOWN_RTF_INVALID_INPUT &&
                text_buffer_length(out) == 0,
            "an unrepresentable direct indent cannot wrap during cell edge addition");
    format.indent_twips = 32767;
    struct markdown_line malformed = markdown_line_read("bad | --", 8, 0);
    require(markdown_table_row(render, line, malformed, format) == MARKDOWN_RTF_INVALID_INPUT &&
                text_buffer_length(out) == 0,
            "direct row input requires actual delimiter syntax");
    require(markdown_table_row(render, line, delimiter, format) == MARKDOWN_RTF_CONVERTED &&
                strstr(text_buffer_bytes(out), "\\trleft32767\\") != nullptr &&
                strstr(text_buffer_bytes(out), "\\cellx37267\\") != nullptr &&
                strstr(text_buffer_bytes(out), "\\cellx41767\\") != nullptr,
            "inclusive policy boundary safely emits indent plus initial edges");
    markdown_media_destroy(images);
    text_buffer_destroy(out);
}

static void quoted_table_line(struct text_buffer *_Nonnull source, const char *_Nonnull lead,
                              size_t depth, const char *_Nonnull content)
{
    text_buffer_append_text(source, lead);
    for (size_t index = 0; index < depth; ++index)
        text_buffer_append_text(source, "> ");
    text_buffer_append_text(source, content);
    text_buffer_append_text(source, "\n");
}

static struct text_buffer *_Nonnull deep_table_source(size_t depth)
{
    struct text_buffer *source = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "deep table source");
    quoted_table_line(source, "7. ", depth, "**H_A** | [H_B](u)");
    quoted_table_line(source, "   ", depth, "-- | --");
    quoted_table_line(source, "   ", depth, "`x` | ~~y~~");
    text_buffer_append_text(source, "1. next\n\nTail");
    require(text_buffer_finish(source) == TEXT_BUFFER_ACCEPTED, "deep table source complete");
    return source;
}

static void verify_literal_lines(const char *_Nonnull rtf,
                                 const struct text_buffer *_Nonnull source)
{
    size_t start = 0;
    for (size_t row = 0; row < 3; ++row)
    {
        struct markdown_line line =
            markdown_line_read(text_buffer_bytes(source), text_buffer_length(source), start);
        char expected[512];
        require(line.length < sizeof expected, "literal source line fits");
        memcpy(expected, line.bytes, line.length);
        expected[line.length] = '\0';
        require(strstr(rtf, expected) != nullptr,
                "above-policy literal preserves the complete original line and every marker");
        start = line.next;
    }
}

static void verify_deep_table_policy(void)
{
    struct text_buffer *native = deep_table_source(67);
    expect_table_indent(text_buffer_bytes(native), 32600);
    text_buffer_destroy(native);
    struct text_buffer *literal = deep_table_source(68);
    struct markdown_rtf *rtf = convert_syntax(text_buffer_bytes(literal));
    const char *body = markdown_rtf_text(rtf);
    verify_literal_lines(body, literal);
    require(strstr(body, "\\trowd") == nullptr && fragment_count(body, "7.") == 1 &&
                strstr(body, "7.\\tab ") == nullptr && strstr(body, "8.\\tab }next") != nullptr,
            "literal fallback consumes the original item marker once and keeps following sequence");
    markdown_rtf_destroy(rtf);
    text_buffer_destroy(literal);
}

size_t run_markdown_table_allocation_tests(void)
{
    struct text_buffer *native = deep_table_source(67);
    struct text_buffer *literal = deep_table_source(68);
    size_t rejected = verify_render_allocation(text_buffer_bytes(native));
    rejected += verify_render_allocation(text_buffer_bytes(literal));
    text_buffer_destroy(native);
    text_buffer_destroy(literal);
    return rejected;
}

void run_markdown_table_indent_tests(void)
{
    verify_tables();
    verify_literal_container_table();
    verify_table_query_rejections();
    verify_borrowed_input();
    verify_table_indentation();
    verify_table_format_limits();
    verify_deep_table_policy();
}

void run_markdown_task_tests(void)
{
    expect_body("- [x]\ttext", "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                               "{\\f0\\fs22\\cf1\\b0\\highlight0 \\u9745?\\tab }text\\par\n");
    expect_fragment("- [ ] open\n- [x] done\n- [X] done", "\\u9744?\\tab }open", "[x]");
    expect_fragment("- [x] done", "\\u9745?\\tab }done", "[x]");
    expect_fragment("- [X] done", "\\u9745?\\tab }done", "[X]");
    expect_same_rendering("- [ ]\topen", "- [ ] open");
    expect_same_rendering("- [x]\tdone", "- [x] done");
    expect_same_rendering("- [X]\tdone", "- [X] done");
    expect_body("- [ ]\t", "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                           "{\\f0\\fs22\\cf1\\b0\\highlight0 \\u9744?\\tab }\\par\n");
    expect_body("- [x]\t \ttext  ",
                "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\u9745?\\tab } \ttext  \\par\n");
    expect_fragment("7. [x]\tdone\n1. next", "\\u9745?\\tab }done", "[x]");
    expect_fragment("7. [x]\tdone\n1. next", "8.\\tab }next", "1.\\tab }next");
    expect_fragment("> - [x] item", "\\u9745?\\tab }item", "[x]");
    expect_same_rendering("> - [x]\titem", "> - [x] item");
    expect_fragment("- > - [x] item", "\\u9745?\\tab }item", "[x]");
    expect_same_rendering("- > - [x]\titem", "- > - [x] item");

    expect_fragment("- > [x] quote", "[x] quote", "\\u9745?");
    expect_fragment("- > [x]\tquote", "[x]\tquote", "\\u9745?");
    expect_fragment("- item\n  [x] literal", "item [x] literal", "\\u9745?");
    expect_fragment("- item\n  [x]\tliteral", "item [x]\tliteral", "\\u9745?");
    expect_fragment("- [z] literal", "[z] literal", "\\u9745?");
    expect_fragment("- [z]\tliteral", "[z]\tliteral", "\\u9745?");
    expect_fragment("- [x) literal", "[x) literal", "\\u9745?");
    expect_fragment("- [x)\tliteral", "[x)\tliteral", "\\u9745?");
    expect_fragment("- [x]nospace", "[x]nospace", "\\u9745?");
    expect_fragment("- [x]", "[x]", "\\u9745?");
    expect_fragment("- [] literal", "[] literal", "\\u9744?");
    expect_fragment("- [\t]\ttext", "[\t]\ttext", "\\u9744?");
    expect_fragment("- [x]\xC2\xA0text", "[x]\xC2\xA0text", "\\u9745?");
    expect_fragment("- [\xC2\xA0]\ttext", "[\xC2\xA0]\ttext", "\\u9744?");
    expect_fragment("[x]\ttext", "[x]\ttext", "\\u9745?");
    expect_fragment("> [x]\ttext", "[x]\ttext", "\\u9745?");
    expect_fragment("- \\[x]\ttext", "[x]\ttext", "\\u9745?");
    expect_fragment("- `[x]\ttext`", "\\cf4 [x]\ttext}", "\\u9745?");

    /* #1517 / ADR0137: in a task list the mark is a field to press, named for its source line, and
     * `[-]` is the on-hold mark (U+25E7). Elsewhere nothing changes. */
    static const char tasks[] = "---\ntasks: true\n---\n- [ ] open\n- [-] held\n- [x] done";
    expect_fragment(tasks,
                    "{\\field{\\*\\fldinst{HYPERLINK \"nenefolio-task:4\"}}"
                    "{\\fldrslt{\\cf1\\ul0 \\u9744?}}}\\tab }open",
                    "[-]");
    expect_fragment(tasks, "\"nenefolio-task:5\"}}{\\fldrslt{\\cf1\\ul0 \\u9703?}}}\\tab }held",
                    "");
    expect_fragment(tasks, "\"nenefolio-task:6\"}}{\\fldrslt{\\cf1\\ul0 \\u9745?}}}\\tab }done",
                    "");
    expect_fragment("---\r\ntasks: true\r\n---\r\n\r\n- [x] a\r- [ ] b", "nenefolio-task:6\"", "");
    expect_fragment("---\ntasks: true\n---\n- a\n\n  - [ ] nested", "nenefolio-task:6\"", "");
    expect_fragment("- [-] held\n- [ ] open", "[-] held", "nenefolio-task");
    expect_fragment("- [-] held", "[-] held", "\\u9703?");
    expect_fragment("---\ntasks: false\n---\n- [ ] open", "\\u9744?\\tab }open", "nenefolio-task");
    expect_fragment("---\ntasks: maybe\n---\n- [-] held", "[-] held", "nenefolio-task");
    expect_fragment("---\ntasks: true\n---\n# [x] heading", "[x] heading", "nenefolio-task");
    expect_fragment("---\ntasks: true\n---\n- `[x] code`", "[x] code", "nenefolio-task");
}

static void expect_inline_view(struct markdown_view view, const char *_Nonnull expected,
                               size_t length)
{
    struct text_buffer *out = nullptr;
    require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "direct inline output");
    struct markdown_media *images = nullptr;
    require(markdown_media_create(view.spans[0].bytes, &images) == IMAGE_READY,
            "direct image collector");
    struct markdown_render render = {.text = out, .media = images, .half_points = 22};
    require(markdown_inline_tokens_render(render, view) == MARKDOWN_RTF_CONVERTED &&
                text_buffer_finish(out) == TEXT_BUFFER_ACCEPTED,
            "direct inline render");
    if (text_buffer_length(out) != length || memcmp(text_buffer_bytes(out), expected, length) != 0)
    {
        fprintf(stderr, "inline expected=%s\nactual=%s\n", expected, text_buffer_bytes(out));
        require(false, "direct inline bytes match expected RTF");
    }
    markdown_media_destroy(images);
    text_buffer_destroy(out);
}

static void expect_inline_text(const char *_Nonnull source, const char *_Nonnull expected)
{
    struct markdown_span span = {.bytes = source, .length = strlen(source)};
    struct markdown_view view = {.spans = &span, .count = 1, .length = span.length};
    expect_inline_view(view, expected, strlen(expected));
}

static void append_inline_run(struct text_buffer *_Nonnull buffer, char character, size_t length)
{
    for (size_t index = 0; index < length; ++index)
        text_buffer_append(buffer, &character, 1);
}

static void verify_plain_emission_allocation(const char *_Nonnull source)
{
    struct note_text *text = nullptr;
    struct markdown_rtf *kept = nullptr;
    const struct theme_palette *palette = folio_theme_palette(FOLIO_THEME_LIGHT);
    require(note_text_create(source, strlen(source), &text) == NOTE_TEXT_ACCEPTED &&
                markdown_rtf_empty(palette, ui_font_face(FOLIO_LANGUAGE_JA), &kept) ==
                    MARKDOWN_RTF_CONVERTED,
            "plain emission allocation inputs");
    bool completed = false;
    for (size_t fail = 1; fail < 64 && !completed; ++fail)
    {
        struct markdown_rtf *actual = kept;
        allocation_probe_fail_at(fail);
        enum markdown_rtf_outcome outcome =
            markdown_rtf_plain(text, palette, ui_font_face(FOLIO_LANGUAGE_JA), &actual);
        size_t calls = allocation_probe_calls();
        allocation_probe_fail_at(0);
        if (outcome == MARKDOWN_RTF_CONVERTED)
        {
            require(actual != kept, "complete plain emission adopts new output");
            markdown_rtf_destroy(actual);
            completed = true;
            printf("Plain emission OOM: %zu failed points, active=%d\n", fail - 1, calls != 0);
        }
        if (outcome == MARKDOWN_RTF_OUT_OF_MEMORY)
            require(actual == kept && markdown_rtf_length(kept) == strlen(header) + 1,
                    "failed plain emission retains the previous output");
        require(outcome == MARKDOWN_RTF_CONVERTED || outcome == MARKDOWN_RTF_OUT_OF_MEMORY,
                "plain emission has a typed allocation result");
    }
    require(completed, "all plain emission allocation points finish");
    markdown_rtf_destroy(kept);
    note_text_destroy(text);
}

static void expect_number_emission(size_t value, size_t prefix)
{
    char expected[1024];
    memset(expected, 'a', prefix);
    int written = snprintf(expected + prefix, sizeof expected - prefix, "%zu;", value);
    require(written > 0 && (size_t)written < sizeof expected - prefix,
            "standard decimal expectation fits the fixture");
    struct text_buffer *out = nullptr;
    require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "numeric output buffer");
    text_buffer_append(out, expected, prefix);
    rtf_text_number(out, value);
    text_buffer_append_text(out, ";");
    size_t length = prefix + (size_t)written;
    require(text_buffer_finish(out) == TEXT_BUFFER_ACCEPTED && text_buffer_length(out) == length &&
                memcmp(text_buffer_bytes(out), expected, length + 1) == 0,
            "RTF number retains all decimal digits, prefix, suffix and terminator");
    text_buffer_destroy(out);
}

static void verify_number_allocation(void)
{
    char prefix[255];
    memset(prefix, 'a', sizeof prefix);
    struct text_buffer *out = nullptr;
    require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "numeric OOM output buffer");
    text_buffer_append(out, prefix, sizeof prefix);
    allocation_probe_fail_at(1);
    rtf_text_number(out, SIZE_MAX);
    size_t calls = allocation_probe_calls();
    allocation_probe_fail_at(0);
    if (calls != 0)
    {
        require(text_buffer_finish(out) == TEXT_BUFFER_OUT_OF_MEMORY,
                "numeric buffer growth propagates allocation failure");
        size_t length = text_buffer_length(out);
        rtf_text_number(out, 0);
        require(text_buffer_finish(out) == TEXT_BUFFER_OUT_OF_MEMORY &&
                    text_buffer_length(out) == length,
                "later numeric output retains sticky failure without appending");
    }
    else
        require(text_buffer_finish(out) == TEXT_BUFFER_ACCEPTED,
                "uninstrumented numeric growth succeeds");
    text_buffer_destroy(out);
    printf("RTF numeric OOM: active=%d\n", calls != 0);
}

static void verify_numeric_emission(void)
{
    const size_t prefixes[] = {0, 235, 236, 254, 255, 256, 511, 512};
    for (size_t index = 0; index < sizeof prefixes / sizeof prefixes[0]; ++index)
    {
        expect_number_emission(0, prefixes[index]);
        expect_number_emission(SIZE_MAX, prefixes[index]);
        size_t power = 1;
        while (power <= SIZE_MAX / 10)
        {
            power *= 10;
            expect_number_emission(power - 1, prefixes[index]);
            expect_number_emission(power, prefixes[index]);
            expect_number_emission(power + 1, prefixes[index]);
        }
    }
    verify_number_allocation();
}

static void verify_emission_boundaries(void)
{
    const size_t lengths[] = {0, 1, 254, 255, 256, 257, 511, 512, 513};
    for (size_t index = 0; index < sizeof lengths / sizeof lengths[0]; ++index)
    {
        size_t length = lengths[index];
        char source[1024];
        char expected[1024];
        memset(source, 'a', length);
        memset(expected, 'a', length);
        snprintf(source + length, sizeof source - length, "%s",
                 "\xE6\x97\xA5&#123;&amp;&unknown;{x}\\q");
        snprintf(expected + length, sizeof expected - length, "%s",
                 "\xE6\x97\xA5\\{&&unknown;\\{x\\}\\\\q");
        expect_inline_text(source, expected);
        if (length == 513)
            (void)verify_render_allocation(source);

        snprintf(source + length, sizeof source - length, "%s", "\xF0\x9F\x98\x80\\{x}\r\nA\rB\n");
        snprintf(expected + length, sizeof expected - length, "%s",
                 "\xF0\x9F\x98\x80\\\\\\{x\\}\\par A\\par B\\par \\par }");
        expect_plain(source, strlen(source), expected);
        if (length == 513)
            verify_plain_emission_allocation(source);

        snprintf(source + length, sizeof source - length, "%s", "\\\r{}\r\n\xE6\x97\xA5");
        snprintf(expected + length, sizeof expected - length, "%s", "\\\\\\{\\}\n\xE6\x97\xA5");
        struct text_buffer *out = nullptr;
        require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "literal output buffer");
        rtf_text_append(out, source, strlen(source));
        require(text_buffer_finish(out) == TEXT_BUFFER_ACCEPTED &&
                    same_text(text_buffer_bytes(out), expected),
                "literal runs retain escaping, CR removal and UTF-8 bytes");
        text_buffer_destroy(out);

        source[0] = '`';
        memset(source + 1, 'a', length);
        snprintf(source + length + 1, sizeof source - length - 1, "%s", "\\|{x}&amp;`");
        const char *code = "{\\f1\\fs20\\cf4 ";
        snprintf(expected, sizeof expected, "%s", code);
        memset(expected + strlen(code), 'a', length);
        snprintf(expected + strlen(code) + length, sizeof expected - strlen(code) - length, "%s",
                 "|\\{x\\}&amp;}");
        struct markdown_span span = {.bytes = source, .length = strlen(source)};
        struct markdown_view view = {
            .spans = &span, .count = 1, .length = span.length, .table_cell = true};
        expect_inline_view(view, expected, strlen(expected));
    }
}

static void verify_inline_backtick_storage(void)
{
    struct text_buffer *source = nullptr;
    struct text_buffer *expected = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED &&
                text_buffer_create(&expected) == TEXT_BUFFER_ACCEPTED,
            "long backtick buffers");
    append_inline_run(source, '`', 513);
    text_buffer_append_text(source, "x");
    append_inline_run(source, '`', 513);
    text_buffer_append_text(source, "a");
    append_inline_run(source, '`', 514);
    text_buffer_append_text(source, "b");
    text_buffer_append_text(expected, "{\\f1\\fs20\\cf4 x}a");
    append_inline_run(expected, '`', 514);
    text_buffer_append_text(expected, "b");
    require(text_buffer_finish(source) == TEXT_BUFFER_ACCEPTED &&
                text_buffer_finish(expected) == TEXT_BUFFER_ACCEPTED,
            "long backtick bytes complete");
    struct markdown_span span = {.bytes = text_buffer_bytes(source),
                                 .length = text_buffer_length(source)};
    struct markdown_view view = {.spans = &span, .count = 1, .length = span.length};
    expect_inline_view(view, text_buffer_bytes(expected), text_buffer_length(expected));
    text_buffer_destroy(expected);
    text_buffer_destroy(source);
}

static void verify_inline_delimiter_storage(void)
{
    struct text_buffer *source = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED, "long delimiter source");
    text_buffer_append_text(source, "a");
    append_inline_run(source, '*', 1025);
    require(text_buffer_finish(source) == TEXT_BUFFER_ACCEPTED, "long delimiter bytes complete");
    struct markdown_span span = {.bytes = text_buffer_bytes(source),
                                 .length = text_buffer_length(source)};
    struct markdown_view view = {.spans = &span, .count = 1, .length = span.length};
    expect_inline_view(view, span.bytes, span.length);
    text_buffer_destroy(source);
}

static void verify_inline_coherent_storage(void)
{
    struct text_buffer *source = nullptr;
    struct text_buffer *expected = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED &&
                text_buffer_create(&expected) == TEXT_BUFFER_ACCEPTED,
            "nested inline buffers");
    for (size_t index = 0; index < 32; ++index)
    {
        text_buffer_append_text(source, "*a ");
        text_buffer_append_text(expected, "{\\i a ");
    }
    text_buffer_append_text(source, "z");
    text_buffer_append_text(expected, "z");
    for (size_t index = 0; index < 32; ++index)
    {
        text_buffer_append_text(source, " a*");
        text_buffer_append_text(expected, " a}");
    }
    require(text_buffer_finish(source) == TEXT_BUFFER_ACCEPTED &&
                text_buffer_finish(expected) == TEXT_BUFFER_ACCEPTED,
            "nested inline bytes complete");
    expect_inline_text(text_buffer_bytes(source), text_buffer_bytes(expected));
    text_buffer_destroy(expected);
    text_buffer_destroy(source);
}

static void verify_inline_literal_boundaries(void)
{
    expect_inline_text("ab![cd](u)ef", "ab" IMAGE0 "cdef");
    expect_inline_text("ab!/[cd](u)ef", "ab!/{\\cf4\\ul cd\\ul0}ef");
    expect_inline_text("日本!/{x}\\a", "日本!/\\{x\\}\\\\a");
    expect_inline_text("a\tb\rc", "a\tbc");
    expect_inline_text("a \nb", "a b");
    expect_inline_text("a  \nb", "a\\line b");
    expect_inline_text("a\\\nb", "a\\line b");
    expect_inline_text("a\\\\\nb", "a\\\\ b");
    expect_inline_text("\\`literal", "`literal");
}

static void verify_inline_destination_code(void)
{
    const char *sources[] = {
        "![x](images/a`b.png) `code`",           "![x](<images/a`b.png>) `code`",
        "![x](images/plain.png \"a`b\") `code`", "![x](images/plain.png 'a`b') `code`",
        "![x](images/plain.png (a`b)) `code`",   "![x](images/a``b.png) ``code``",
        "![x](images/a%60b.png) `code`",         "![x](images/a\\`b.png) `code`",
        "![x](images/a(`b).png) `code`",         "![x](images/日本`語.png) `code`",
    };
    for (size_t index = 0; index < sizeof sources / sizeof sources[0]; ++index)
        expect_inline_text(sources[index], IMAGE0 "x {\\f1\\fs20\\cf4 code}");
    expect_inline_text("![x](images/a`b.png) tail`", IMAGE0 "x tail`");
    expect_inline_text("![x](images/a`b.png) `![hidden](images/b.png)`",
                       IMAGE0 "x {\\f1\\fs20\\cf4 ![hidden](images/b.png)}");
    expect_inline_text("![x](images/a`b.png) `code` [y](u) `later`",
                       IMAGE0 "x {\\f1\\fs20\\cf4 code} {\\cf4\\ul y\\ul0} "
                              "{\\f1\\fs20\\cf4 later}");
    expect_inline_text("[x](u`v) `code`", "{\\cf4\\ul x\\ul0} {\\f1\\fs20\\cf4 code}");
    expect_inline_text("[x](u \"a`b\") `code`", "{\\cf4\\ul x\\ul0} {\\f1\\fs20\\cf4 code}");
    expect_inline_text("![x](images/unclosed `code`",
                       "![x](images/unclosed {\\f1\\fs20\\cf4 code}");
    expect_inline_text("![x](<images/unclosed `code`",
                       "![x](<images/unclosed {\\f1\\fs20\\cf4 code}");
    expect_inline_text("![x](images/plain.png \"unclosed `code`",
                       "![x](images/plain.png \"unclosed {\\f1\\fs20\\cf4 code}");
    expect_inline_text("![x`label](images/a.png) tail`",
                       "![x{\\f1\\fs20\\cf4 label](images/a.png) tail}");
}
static void verify_inline_borrowed_storage(void)
{
    const struct markdown_span spans[] = {{.bytes = "a  ", .length = 3},
                                          {.bytes = "", .length = 0, .offset = 4},
                                          {.bytes = "b", .length = 1, .offset = 5}};
    struct markdown_view view = {.spans = spans, .count = 3, .length = 6};
    expect_inline_view(view, "a\\line  b", strlen("a\\line  b"));
    struct markdown_span cell = {.bytes = "![a\\|b](u)", .length = strlen("![a\\|b](u)")};
    view = (struct markdown_view){
        .spans = &cell, .count = 1, .length = cell.length, .table_cell = true};
    expect_inline_view(view, "" IMAGE0 "a|b", strlen(IMAGE0 "a|b"));
    cell = (struct markdown_span){.bytes = "`a\\|b`", .length = strlen("`a\\|b`")};
    view.length = cell.length;
    expect_inline_view(view, "{\\f1\\fs20\\cf4 a|b}", strlen("{\\f1\\fs20\\cf4 a|b}"));
}

static void verify_inline_space_boundaries(void)
{
    expect_inline_text(" abc def  ", " abc def  ");
    expect_inline_text(" abc def\nq", " abc def q");
    expect_inline_text("a b \nc d  \ne f   \ng", "a b c d\\line e f\\line g");
    expect_inline_text("a b \\\nc", "a b \\line c");
    expect_inline_text("*a b* [c d](u) [e] (v)", "{\\i a b} {\\cf4\\ul c d\\ul0} [e] (v)");
    expect_inline_text("` a b ` / `  `", "{\\f1\\fs20\\cf4 a b} / {\\f1\\fs20\\cf4   }");
    expect_inline_text("x ![a b](u v) y", "x ![a b](u v) y");
}

static void verify_inline_space_borrowed(void)
{
    const struct markdown_span spans[] = {{.bytes = " a b  ", .length = 6},
                                          {.bytes = "", .length = 0, .offset = 7},
                                          {.bytes = "c d", .length = 3, .offset = 8}};
    struct markdown_view view = {.spans = spans, .count = 3, .length = 11};
    expect_inline_view(view, " a b\\line  c d", strlen(" a b\\line  c d"));
    struct markdown_span cell = {.bytes = "![a b\\|c](u)", .length = strlen("![a b\\|c](u)")};
    view = (struct markdown_view){
        .spans = &cell, .count = 1, .length = cell.length, .table_cell = true};
    expect_inline_view(view, "" IMAGE0 "a b|c", strlen(IMAGE0 "a b|c"));
    cell = (struct markdown_span){.bytes = "`a b\\|c`", .length = strlen("`a b\\|c`")};
    view.length = cell.length;
    expect_inline_view(view, "{\\f1\\fs20\\cf4 a b|c}", strlen("{\\f1\\fs20\\cf4 a b|c}"));
}

static void verify_inline_storage_guards(void)
{
    struct text_buffer *out = nullptr;
    require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "inline guard output");
    text_buffer_append_text(out, "kept");
    struct markdown_span span = {.bytes = "", .length = 0};
    struct markdown_view view = {.spans = &span, .count = 0, .length = 0};
    struct markdown_media *images = nullptr;
    require(markdown_media_create(span.bytes, &images) == IMAGE_READY, "direct image collector");
    struct markdown_render render = {.text = out, .media = images, .half_points = 22};
    allocation_probe_fail_at(0);
    require(markdown_inline_tokens_render(render, view) == MARKDOWN_RTF_CONVERTED,
            "empty view does not require token storage");
    view.count = 1;
    span.length = view.length = SIZE_MAX;
    require(markdown_inline_tokens_render(render, view) == MARKDOWN_RTF_OUT_OF_MEMORY,
            "SIZE_MAX guard precedes borrowed source scanning");
    span.length = view.length = SIZE_MAX - 1;
    require(markdown_inline_tokens_render(render, view) == MARKDOWN_RTF_OUT_OF_MEMORY,
            "existing allocation length ceiling precedes source scanning");
    span.length = 0;
    span.offset = 1;
    view.length = 0;
    require(markdown_inline_tokens_render(render, view) == MARKDOWN_RTF_INVALID_INPUT,
            "invalid offsets remain invalid input before planning");
    require(allocation_probe_calls() == 0 && text_buffer_length(out) == 4 &&
                same_text(text_buffer_bytes(out), "kept"),
            "empty and rejected views allocate nothing or change existing output");
    allocation_probe_fail_at(0);
    markdown_media_destroy(images);
    text_buffer_destroy(out);
}

static bool verify_inline_literal_storage(size_t length, const char *_Nonnull label,
                                          const char *_Nonnull pattern)
{
    size_t pattern_length = strlen(pattern);
    require(pattern_length != 0, "inline storage pattern is nonempty");
    struct text_buffer *source = nullptr;
    struct text_buffer *out = nullptr;
    require(text_buffer_create(&source) == TEXT_BUFFER_ACCEPTED &&
                text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED,
            "inline literal storage buffers");
    for (size_t index = 0; index < length; ++index)
        text_buffer_append(source, pattern + index % pattern_length, 1);
    require(text_buffer_finish(source) == TEXT_BUFFER_ACCEPTED, "inline literal source complete");
    struct markdown_span span = {.bytes = text_buffer_bytes(source), .length = length};
    struct markdown_view view = {.spans = &span, .count = 1, .length = length};
    struct markdown_media *images = nullptr;
    require(markdown_media_create(span.bytes, &images) == IMAGE_READY, "direct image collector");
    struct markdown_render render = {.text = out, .media = images, .half_points = 22};
    allocation_probe_fail_at(0);
    enum markdown_rtf_outcome rendered = markdown_inline_tokens_render(render, view);
    size_t calls = allocation_probe_calls();
    size_t maximum = allocation_probe_calloc_max_bytes();
    allocation_probe_fail_at(0);
    constexpr size_t limit = 4096;
    bool observed = calls != 0;
    printf(
        "INLINE_STORAGE,%s,source_bytes=%zu,calloc_max_bytes=%zu,limit=%zu,calls=%zu,active=%d\n",
        label, length, maximum, limit, calls, (int)observed);
    require(rendered == MARKDOWN_RTF_CONVERTED && text_buffer_finish(out) == TEXT_BUFFER_ACCEPTED &&
                text_buffer_length(out) == length &&
                memcmp(text_buffer_bytes(out), text_buffer_bytes(source), length) == 0,
            "direct literal RTF is exactly the unchanged source bytes");
    markdown_media_destroy(images);
    text_buffer_destroy(out);
    text_buffer_destroy(source);
    if (observed)
        require(maximum != 0 && maximum <= limit,
                "literal inline metadata calloc request is observed and stays within 4096 bytes");
    return observed;
}

bool run_markdown_inline_phrase_tests(void)
{
    bool short_observed = verify_inline_literal_storage(7, "phrase-short", "abc def ");
    bool long_observed = verify_inline_literal_storage(64 * 1024, "phrase-long", "abc def ");
    if (!short_observed || !long_observed)
        printf("Inline phrase allocation observation inactive in canonical build\n");
    return short_observed && long_observed;
}

static void verify_calloc_observation_overflow(void)
{
    allocation_probe_fail_at(1);
    char *rejected = folio_probe_calloc(SIZE_MAX, 2);
    size_t maximum = allocation_probe_calloc_max_bytes();
    allocation_probe_fail_at(0);
    require(rejected == nullptr && maximum == SIZE_MAX,
            "calloc observation saturates without sending an overflowing request to the CRT");
    require(allocation_probe_calloc_max_bytes() == 0, "calloc maximum resets with fail_at");
}

bool run_markdown_inline_storage_tests(void)
{
    bool phrase_observed = run_markdown_inline_phrase_tests();
    bool short_observed = verify_inline_literal_storage(7, "short", "a");
    bool long_observed = verify_inline_literal_storage(64 * 1024, "long", "a");
    verify_calloc_observation_overflow();
    verify_inline_backtick_storage();
    verify_inline_delimiter_storage();
    verify_inline_coherent_storage();
    verify_inline_literal_boundaries();
    verify_inline_destination_code();
    verify_inline_borrowed_storage();
    verify_inline_space_boundaries();
    verify_inline_space_borrowed();
    verify_inline_storage_guards();
    if (!short_observed || !long_observed)
        printf("Inline storage allocation observation inactive in canonical build\n");
    return phrase_observed && short_observed && long_observed;
}

static size_t verify_inline_metadata_allocation(void)
{
    const char *source = "literal **bold** `code` [label](url)";
    struct markdown_span span = {.bytes = source, .length = strlen(source)};
    struct markdown_view view = {.spans = &span, .count = 1, .length = span.length};
    size_t rejected = 0;
    for (size_t fail = 1; fail <= 2; ++fail)
    {
        struct text_buffer *out = nullptr;
        require(text_buffer_create(&out) == TEXT_BUFFER_ACCEPTED, "metadata OOM output");
        text_buffer_append_text(out, "kept");
        struct markdown_media *images = nullptr;
        require(markdown_media_create(source, &images) == IMAGE_READY, "direct image collector");
        struct markdown_render render = {.text = out, .media = images, .half_points = 22};
        allocation_probe_fail_at(fail);
        enum markdown_rtf_outcome result = markdown_inline_tokens_render(render, view);
        size_t calls = allocation_probe_calls();
        allocation_probe_fail_at(0);
        if (calls == 0)
        {
            require(result == MARKDOWN_RTF_CONVERTED &&
                        text_buffer_finish(out) == TEXT_BUFFER_ACCEPTED,
                    "unhooked direct render completes");
            markdown_media_destroy(images);
            text_buffer_destroy(out);
            return 0;
        }
        require(result == MARKDOWN_RTF_OUT_OF_MEMORY && text_buffer_length(out) == 4 &&
                    same_text(text_buffer_bytes(out), "kept"),
                "each inline metadata allocation failure keeps existing buffer bytes");
        markdown_media_destroy(images);
        text_buffer_destroy(out);
        ++rejected;
    }
    return rejected;
}

size_t run_markdown_inline_storage_allocation_tests(void)
{
    size_t metadata = verify_inline_metadata_allocation();
    size_t factory =
        verify_render_allocation("literal **bold** `code` [label](url) ![**alt**](url)\nnext");
    printf("INLINE_STORAGE_OOM,metadata_rejected=%zu,factory_rejected=%zu\n", metadata, factory);
    if (metadata != 0 || factory != 0)
        require(metadata == 2 && factory != 0,
                "inline metadata and public factory OOM are both injected");
    return metadata + factory;
}

static void verify_autolink_rendering(void)
{
    expect_same_rendering("<https://example.com/a_b?q=2>",
                          "[https://example.com/a_b?q=2](https://example.com/a_b?q=2)");
    expect_same_rendering("<name+tag@example-domain.org>", "[name+tag@example-domain.org](url)");
    expect_same_rendering("<AB+1.-:>", "[AB+1.-:](url)");
    expect_fragment("<https://example.com/**x**[a](b)>",
                    "{\\cf4\\ul https://example.com/**x**[a](b)\\ul0}", "{\\b x}");
    expect_fragment("<https://example.com/\\[\\>", "https://example.com/\\\\[\\\\\\ul0}", "{\\f1");
    expect_fragment("<https://example.com/&amp;>", "example.com/&amp;\\ul0}",
                    "example.com/&\\ul0}");
    expect_fragment("`<https://example.com/>`", "{\\f1\\fs20\\cf4 <https://example.com/>", "\\ul ");
    expect_fragment("\\<https://example.com/>", "<https://example.com/>", "\\ul ");
    expect_fragment("![<https://example.com/>](image)", "" IMAGE0 "<https://example.com/>",
                    "\\ul ");
    expect_fragment("<https://x/`raw>`after`", "{\\f1\\fs20\\cf4 after}", "{\\f1\\fs20\\cf4 raw");
    expect_fragment("`before <https://x/`>", "{\\f1\\fs20\\cf4 before <https://x/}>", "\\ul ");
    expect_fragment("**<https://x/>**", "{\\fldrslt{{\\cf4\\ul https://x/\\ul0}}}}{\\v  }}",
                    "<https:");
    expect_fragment("| <https://x/a\\|b> | &amp; |\n| -- | -- |", "https://x/a|b\\ul0}", "a\\\\|b");
    const char *const rejected[] = {"<>",
                                    "<h:x>",
                                    "<1x:y>",
                                    "<ab!c:d>",
                                    "<ab cd:e>",
                                    "<ab:c\t>",
                                    "<ab:c\177>",
                                    "<ab:c",
                                    "<@example.org>",
                                    "<x@>",
                                    "<x@a..b>",
                                    "<x@-host>",
                                    "<x@host->",
                                    "<x@host.>",
                                    "<x@y_>",
                                    "xhttps://example.com",
                                    "name@example.com"};
    for (size_t index = 0; index < sizeof rejected / sizeof rejected[0]; ++index)
        expect_fragment(rejected[index], "\\cf1 ", "\\ul ");
    /* ADR0099 replaced ADR0079's "bare URLs stay plain": the same field as <URL>. */
    expect_fragment("https://example.com", "{\\cf4\\ul https://example.com\\ul0}}}}{\\v  }",
                    "<https");
}

/* #853: inline code keeps the body's 20:22 ratio to the text around it. */
static void verify_heading_code_size(void)
{
    expect_fragment("# a `b`", "{\\f1\\fs40\\cf4 b}", "\\fs20\\cf4 b");
    expect_fragment("## a `b`", "{\\f1\\fs31\\cf4 b}", "\\fs20\\cf4 b");
    expect_fragment("### a `b`", "{\\f1\\fs25\\cf4 b}", "\\fs20\\cf4 b");
    expect_fragment("#### a `b`", "{\\f1\\fs20\\cf4 b}", "\\fs40");
    expect_fragment("a `b`\n===", "{\\f1\\fs40\\cf4 b}", "\\fs20\\cf4 b");
    expect_fragment("a `b`\n\n| `c` |\n| -- |", "{\\f1\\fs20\\cf4 c}", "\\fs40");
    expect_fragment("a `b`", "{\\f1\\fs20\\cf4 b}", "\\fs40");
}

static void verify_character_references(void)
{
    expect_same_rendering("&amp; &lt; &gt; &quot; &apos; &nbsp;", "& < > \" ' \xC2\xA0");
    expect_same_rendering("&#65; &#x41; &#X41; &#x65E5; &#128512;",
                          "A A A \xE6\x97\xA5 \xF0\x9F\x98\x80");
    expect_same_rendering("&#0; &#55296; &#xDFFF; &#1114112; &#9999999;",
                          "\xEF\xBF\xBD \xEF\xBF\xBD \xEF\xBF\xBD \xEF\xBF\xBD \xEF\xBF\xBD");
    expect_same_rendering("&#x10FFFF;", "\xF4\x8F\xBF\xBF");
    expect_same_rendering("&#123;&#92;&#125;", "{\\\\}");
    expect_same_rendering("&#42;plain&#42;", "\\*plain\\*");
    expect_same_rendering("A&#10;&#13;B", "A  B");
    expect_fragment("**&amp;** [&#65;](url)", "{\\b &} {\\cf4\\ul A\\ul0}", "&#65;");
    expect_fragment("`&amp;&#65;`", "{\\f1\\fs20\\cf4 &amp;&#65;}", "{\\f1\\fs20\\cf4 &A}");
    expect_fragment("```\n&amp;&#65;\n```", "&amp;&#65;", "&A");
    expect_fragment("![&amp;&#65;](image)", "" IMAGE0 "&amp;&#65;", "![&A]");
    expect_fragment("\\&amp; &amp;amp;", "&amp; &amp;", "& &");
    const char *const rejected[] = {"&",     "&#",     "&#;",         "&#x;",        "&#X;",
                                    "&#xG;", "&#-1;",  "&#12345678;", "&#x1234567;", "&#65",
                                    "&AMP;", "&copy;", "&am;",        "&amp"};
    for (size_t index = 0; index < sizeof rejected / sizeof rejected[0]; ++index)
        expect_fragment(rejected[index], rejected[index], "{\\b ");
}

static void verify_light_inline_bounds(void)
{
    const char *source = "<https://example.com>";
    struct markdown_span span = {.bytes = source, .length = strlen(source)};
    struct markdown_view view = {.spans = &span, .count = 1, .length = span.length};
    uint32_t value = 123;
    require(markdown_autolink_length(view, view.length) == 0 &&
                markdown_character_reference_read(view, view.length, &value) == 0 && value == 123,
            "inline matching at end leaves output unchanged");
    require(markdown_character_reference_read(view, 0, &value) == 0 && value == 123,
            "non-reference leaves output unchanged");
    char buffer[100];
    memset(buffer, 'a', sizeof buffer);
    buffer[0] = '<';
    buffer[33] = ':';
    buffer[34] = '>';
    buffer[35] = '\0';
    expect_fragment(buffer, "{\\cf4\\ul ", "<aaa");
    buffer[33] = 'a';
    buffer[34] = ':';
    buffer[35] = '>';
    buffer[36] = '\0';
    expect_fragment(buffer, "<aaa", "\\ul ");
    memset(buffer, 'a', sizeof buffer);
    buffer[0] = '<';
    buffer[1] = 'x';
    buffer[2] = '@';
    buffer[66] = '>';
    buffer[67] = '\0';
    expect_fragment(buffer, "{\\cf4\\ul x@", "<x@");
    buffer[66] = 'a';
    buffer[67] = '>';
    buffer[68] = '\0';
    expect_fragment(buffer, "<x@", "\\ul ");
    struct text_buffer *large = nullptr;
    require(text_buffer_create(&large) == TEXT_BUFFER_ACCEPTED, "long inline source");
    for (size_t index = 0; index < 4096; ++index)
        text_buffer_append_text(large, "<invalid-&unknown; ");
    text_buffer_append_text(large, "<https://valid/>");
    expect_fragment(text_buffer_bytes(large), "{\\cf4\\ul https://valid/\\ul0}", "{\\b ");
    text_buffer_destroy(large);
}

static void verify_rule_spacing(void)
{
    const char *const sources[] = {"***", "before\n\n***\n\nafter", "# Heading\n\n***\n\n## Next",
                                   "- item\n\n  ***\n\n  next", "***\n***"};
    for (size_t index = 0; index < sizeof sources / sizeof sources[0]; ++index)
        expect_fragment(sources[index], "{\\pard\\sb0\\sa0\\sl-240\\slmult0\\fs2\\highlight0\\par}",
                        "\\sa80\\sb120");
    expect_same_rendering("before\n***\nafter", "before\n\n***\n\nafter");
    expect_fragment("## Heading\n\nordinary", "\\sb200\\sa80", "\\sb240");
}

/* The destination of a link or an image, read on its own: what the part between the parentheses
 * means. `expected` is the decoded destination, or null when the text is no destination. */
static void expect_destination(const char *_Nonnull source, const char *_Nullable expected)
{
    struct markdown_span span = {.bytes = source, .length = strlen(source), .offset = 0};
    struct markdown_view view = {.spans = &span, .count = 1, .length = span.length};
    struct markdown_destination *_Nullable value = nullptr;
    enum image_outcome outcome =
        markdown_destination_create(view, (struct note_search_span){0, span.length}, &value);
    if (expected == nullptr)
    {
        if (outcome != IMAGE_UNSUPPORTED || value != nullptr)
            printf("destination accepted: [%s]\n", source);
        require(outcome == IMAGE_UNSUPPORTED && value == nullptr, "text that is no destination");
        return;
    }
    bool same = outcome == IMAGE_READY && value != nullptr &&
                markdown_destination_length(value) == strlen(expected) &&
                strcmp(markdown_destination_bytes(value), expected) == 0;
    if (!same)
        printf("destination [%s]: expected [%s], got [%s]\n", source, expected,
               value != nullptr ? markdown_destination_bytes(value) : "(none)");
    require(same, "the decoded destination");
    markdown_destination_destroy(value);
}

static void verify_destination_shapes(void)
{
    expect_destination("images/a.png", "images/a.png");
    expect_destination("  \t\r\nimages/a.png \n", "images/a.png");
    expect_destination("<images/my photo.png>", "images/my photo.png");
    expect_destination(" <a b> ", "a b");
    expect_destination("<a\\>b>", "a>b");
    expect_destination("<a b", nullptr);
    expect_destination("<>", nullptr);
    expect_destination("   ", nullptr);
    expect_destination("a.png \"title\"", "a.png");
    expect_destination("a.png 'title'", "a.png");
    expect_destination("a.png (title)", "a.png");
    expect_destination("a.png\t\"a (b) c\"  ", "a.png");
    expect_destination("<a b> \"title\"", "a b");
    expect_destination("a.png title", nullptr);
    expect_destination("a.png \"title", nullptr);
    expect_destination("a.png \"title'", nullptr);
    expect_destination("a.png (title", nullptr);
    expect_destination("a.png \"", nullptr);
    expect_destination("<a b>\"title\"", nullptr);
    expect_destination("<a b>x", nullptr);
    /* A backslash does not escape a space (#1158): the destination ends there, and what follows
     * has to be a title. Inside angle brackets a space needs no escape at all. */
    expect_destination("a\\ b", nullptr);
    expect_destination("a\\ \"t\"", "a\\");
    expect_destination("a\\\tb", nullptr);
    expect_destination("<a\\ b>", "a\\ b");
}

static void verify_destination_decoding(void)
{
    expect_destination("a\\)b", "a)b");
    expect_destination("a\\!b\\/c\\:d\\@e\\[f\\`g\\{h\\~i", "a!b/c:d@e[f`g{h~i");
    expect_destination("a\\zb\\0c\\Zd",
                       "a\\zb\\0c\\Zd"); /* letters and digits keep the backslash */
    expect_destination("a\\", "a\\");
    expect_destination("a&amp;b", "a&b");
    expect_destination("&#x41;&#66;", "AB");
    expect_destination("a&bogus;b&", "a&bogus;b&");
    expect_destination("caf\xC3\xA9.png", "caf\xC3\xA9.png");
    /* A span that ends inside a character reference: the reference is not read past the span. */
    const char cut[] = "a&amp;";
    struct markdown_span span = {.bytes = cut, .length = sizeof cut - 1, .offset = 0};
    struct markdown_view view = {.spans = &span, .count = 1, .length = span.length};
    struct markdown_destination *_Nullable value = nullptr;
    require(markdown_destination_create(view, (struct note_search_span){0, 4}, &value) ==
                    IMAGE_READY &&
                value != nullptr && strcmp(markdown_destination_bytes(value), "a&am") == 0,
            "a reference cut by the end of the span stays as it is written");
    markdown_destination_destroy(value);
    value = nullptr;
    require(markdown_destination_create(view, (struct note_search_span){1, 1}, &value) ==
                    IMAGE_UNSUPPORTED &&
                markdown_destination_create(view, (struct note_search_span){0, 7}, &value) ==
                    IMAGE_UNSUPPORTED &&
                value == nullptr,
            "an empty span and one past the text are no destination");
    const char angled[] = " <a b> 'x'";
    span = (struct markdown_span){.bytes = angled, .length = sizeof angled - 1, .offset = 0};
    view = (struct markdown_view){.spans = &span, .count = 1, .length = span.length};
    require(markdown_destination_create(view, (struct note_search_span){0, span.length}, &value) ==
                    IMAGE_READY &&
                value != nullptr && markdown_destination_span(value).start == 2 &&
                markdown_destination_span(value).end == 5,
            "the span of the destination is the part inside the angle brackets");
    markdown_destination_destroy(value);
}

/* Every allocation fails once: the destination is either whole or absent. */
static void verify_destination_allocations(void)
{
    const char source[] = "<images/a&amp;b.png> \"t\"";
    struct markdown_span span = {.bytes = source, .length = sizeof source - 1, .offset = 0};
    struct markdown_view view = {.spans = &span, .count = 1, .length = span.length};
    size_t allocations = 0;
    for (size_t nth = 0; nth <= allocations; ++nth)
    {
        struct markdown_destination *_Nullable value = nullptr;
        allocation_probe_fail_at(nth);
        enum image_outcome outcome =
            markdown_destination_create(view, (struct note_search_span){0, span.length}, &value);
        if (nth == 0)
            allocations = allocation_probe_calls();
        allocation_probe_fail_at(0);
        require(nth == 0 ? outcome == IMAGE_READY && value != nullptr &&
                               strcmp(markdown_destination_bytes(value), "images/a&b.png") == 0
                         : outcome == IMAGE_OUT_OF_MEMORY && value == nullptr,
                "a failed allocation leaves no partial destination");
        markdown_destination_destroy(value);
    }
}

/* #1192: indented code (CommonMark 0.31.2, 4.4). It looks like a fence with no language and has
 * no header line: no label, no colours, no Copy. */
#define CODE_TOP "\\pard\\li180\\ri180\\sb120\\sa0\\sl240\\slmult1 "
#define CODE_END "\\sa120\\par\n}"
#define PLAIN "\\pard\\sa80\\sl240\\slmult1\\cf1 "
#define ITEM_MARK(mark)                                                                            \
    "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "                                     \
    "{\\f0\\fs22\\cf1\\b0\\highlight0 " mark "\\tab }"
#define ITEM_CODE_TOP "\\pard\\li620\\ri180\\sb120\\sa0\\sl240\\slmult1 "
#define ITEM_CODE_LINE "\\pard\\li620\\ri180\\sb0\\sa0\\sl240\\slmult1 "
#define QUOTE_CODE_TOP "\\pard\\li660\\ri180\\sb120\\sa0\\sl240\\slmult1 "
#define QUOTE_CODE_LINE "\\pard\\li660\\ri180\\sb0\\sa0\\sl240\\slmult1 "

/* The specification's examples 107 to 118, in their order. */
static void verify_indented_code_examples(void)
{
    expect_body("    a simple\n      indented code block",
                CODE_OPEN CODE_TOP "a simple\\par\n" CODE_LINE "  indented code block" CODE_END);
    /* 108, 109: in a list item the four columns count from the item's body, so these are the
     * item's second paragraph and a nested list. */
    expect_body(
        "  - foo\n\n    bar",
        ITEM_MARK("\\bullet") "foo\\par\n\\pard\\li440\\sa40\\sl240\\slmult1\\cf1 bar\\par\n");
    expect_body("1.  foo\n\n    - bar",
                ITEM_MARK("1.") "foo\\par\n"
                                "\\pard\\li880\\fi-220\\tx880\\sa40\\sl240\\slmult1\\cf1 "
                                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }bar\\par\n");
    expect_body("    <a/>\n    *hi*\n\n    - one",
                CODE_OPEN CODE_TOP "<a/>\\par\n" CODE_LINE "*hi*\\par\n" CODE_LINE
                                   "\\par\n" CODE_LINE "- one" CODE_END);
    expect_body("    chunk1\n\n    chunk2\n  \n \n \n    chunk3", CODE_OPEN CODE_TOP
                "chunk1\\par\n" CODE_LINE "\\par\n" CODE_LINE "chunk2\\par\n" CODE_LINE
                "\\par\n" CODE_LINE "\\par\n" CODE_LINE "\\par\n" CODE_LINE "chunk3" CODE_END);
    expect_body("    chunk1\n      \n      chunk2", CODE_OPEN CODE_TOP
                "chunk1\\par\n" CODE_LINE "  \\par\n" CODE_LINE "  chunk2" CODE_END);
    expect_body("Foo\n    bar", PLAIN "Foo bar\\par\n");
    expect_body("    foo\nbar", CODE_OPEN CODE_TOP "foo" CODE_END PLAIN "bar\\par\n");
    static const char gap[] = "{\\pard\\sb0\\sa0\\sl-240\\slmult0\\fs2\\highlight0\\par}\n";
    char expected[1024];
    int written = snprintf(expected, sizeof expected, "%s%s%s%s%s%s%s",
                           "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 Heading\\b0\\cf1\\fs22\\par\n",
                           CODE_OPEN CODE_TOP "foo" CODE_END,
                           "\\pard\\s2\\sb200\\sa80\\b\\cf2\\fs34 Heading\\b0\\cf1\\fs22\\par\n",
                           CODE_OPEN CODE_TOP "foo" CODE_END, gap,
                           "{\\pard\\sb0\\sa0\\sl-20\\slmult0\\fs2\\highlight3\\par}\n", gap);
    require(written > 0 && (size_t)written < sizeof expected, "example 115 fits");
    expect_body("# Heading\n    foo\nHeading\n------\n    foo\n----", expected);
    expect_body("        foo\n    bar",
                CODE_OPEN CODE_TOP "    foo\\par\n" CODE_LINE "bar" CODE_END);
    expect_body("\n    \n    foo\n    \n", CODE_OPEN CODE_TOP "foo" CODE_END);
    expect_body("    foo  ", CODE_OPEN CODE_TOP "foo  " CODE_END);
}

/* In a list item and in a quote, the columns count from the body; the code's left edge is the
 * container's. A marker that waits is written on a line of its own, as before a fence. */
static void verify_indented_code_containers(void)
{
    expect_body("- a\n\n      code\n\n      more\n  b",
                ITEM_MARK("\\bullet") "a\\par\n" CODE_OPEN ITEM_CODE_TOP
                                      "code\\par\n" ITEM_CODE_LINE "\\par\n" ITEM_CODE_LINE
                                      "more" CODE_END
                                      "\\pard\\li440\\sa40\\sl240\\slmult1\\cf1 b\\par\n");
    /* Five columns after the marker: the body starts one column after it (CommonMark 5.2). */
    expect_body("-     code\n- next",
                "\\pard\\li440\\fi-220\\tx440\\sb0\\sa0\\sl240\\slmult1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }\\par\n" CODE_OPEN ITEM_CODE_TOP
                "code" CODE_END ITEM_MARK("\\bullet") "next\\par\n");
    /* An example of 5.2: code, the item's paragraph, code again. */
    expect_body("1.     indented code\n\n   paragraph\n\n       more code",
                "\\pard\\li440\\fi-220\\tx440\\sb0\\sa0\\sl240\\slmult1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 1.\\tab }\\par\n" CODE_OPEN ITEM_CODE_TOP
                "indented code" CODE_END
                "\\pard\\li440\\sa40\\sl240\\slmult1\\cf1 paragraph\\par\n" CODE_OPEN ITEM_CODE_TOP
                "more code" CODE_END);
    /* A line under an item's paragraph is more of the paragraph however far it is indented. */
    expect_body("- a\n      b", ITEM_MARK("\\bullet") "a b\\par\n");
    expect_body(">     code\n>\n>     more\n> text", CODE_OPEN QUOTE_CODE_TOP
                "code\\par\n" QUOTE_CODE_LINE "\\par\n" QUOTE_CODE_LINE "more" CODE_END
                "\\pard\\li480\\sa80\\sl240\\slmult1\\cf3 text\\cf1\\par\n");
    /* An example of 5.1: code has no lazy continuation; the second line is a block of its own. */
    expect_body(">     foo\n    bar", CODE_OPEN QUOTE_CODE_TOP
                "foo" CODE_END CODE_OPEN CODE_PART CODE_TOP "bar" CODE_END);
    /* A blank line that is not the quote's ends the code with the quote. */
    expect_body(">     a\n\n>     b", CODE_OPEN QUOTE_CODE_TOP
                "a" CODE_END CODE_OPEN CODE_PART QUOTE_CODE_TOP "b" CODE_END);
}

/* The content is as written: nothing in it starts a block or is read as inline syntax. */
static void verify_indented_code_content(void)
{
    expect_body(
        "    # h\n    - x\n    > q\n    ```\n    ---\n    | a |\n    | - |", CODE_OPEN CODE_TOP
        "# h\\par\n" CODE_LINE "- x\\par\n" CODE_LINE "> q\\par\n" CODE_LINE "```\\par\n" CODE_LINE
        "---\\par\n" CODE_LINE "| a |\\par\n" CODE_LINE "| - |" CODE_END);
    expect_body(
        "    *e* **b** `c` \\* &amp; [l](https://example.com/) <https://example.com/>",
        CODE_OPEN CODE_TOP
        "*e* **b** `c` \\\\* &amp; [l](https://example.com/) <https://example.com/>" CODE_END);
    /* A definition is indented three columns at most: this one is code, and defines nothing. */
    expect_body("    [a]: https://example.com/\n\n[a]",
                CODE_OPEN CODE_TOP "[a]: https://example.com/" CODE_END PLAIN "[a]\\par\n");
    /* Not yet as CommonMark has it (#1192, ADR 0121): a definition right after the code, with no
     * blank line between, is not read as one. The scan for definitions does not follow lists and
     * quotes, and telling code from a paragraph's indented line needs that. With a blank line
     * between, it is a definition. */
    expect_body("    code\n[a]: /u\n\n[a]",
                CODE_OPEN CODE_TOP "code" CODE_END PLAIN "[a]: /u\\par\n" PLAIN "[a]\\par\n");
    expect_body("    code\n\n[a]: /u\n\n[a]",
                CODE_OPEN CODE_TOP "code" CODE_END PLAIN "{\\cf4\\ul a\\ul0}\\par\n");
    /* From the independent review: the paragraph of a list item, then a footnote's definition.
     * The lines stay where they are written; nothing moves into the footnote. */
    expect_body("- a\n\n    b\n[^n]: note\n\n    more text",
                "\\pard\\li440\\fi-220\\tx440\\sa40\\sl240\\slmult1\\cf1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }a\\par\n"
                "\\pard\\li440\\sa40\\sl240\\slmult1\\cf1 b [^n]: note\\par\n"
                "\\pard\\li440\\sa40\\sl240\\slmult1\\cf1 more text\\par\n");
    /* Code ends where another block begins, with no blank line between. */
    expect_body("    code\n# h", CODE_OPEN CODE_TOP
                "code" CODE_END "\\pard\\s1\\sb200\\sa80\\b\\cf2\\fs44 h\\b0\\cf1\\fs22\\par\n");
    /* One to three columns of indent end the code as well as none does. */
    expect_body("    code\n   three", CODE_OPEN CODE_TOP "code" CODE_END PLAIN "three\\par\n");
    expect_body("    code\n one", CODE_OPEN CODE_TOP "code" CODE_END PLAIN "one\\par\n");
    /* A quote's code does not go on past the quote: the blank line of the quote is not kept for
     * a code line that is outside it. Two blocks, each with its own left edge. */
    expect_fragment(">     a\n>\n    b",
                    "\\li660\\ri180\\sb120\\sa0\\sl240\\slmult1 a\\sa120\\par\n"
                    "}" CODE_OPEN CODE_PART "\\pard\\li180\\ri180\\sb120\\sa0\\sl240\\slmult1 "
                    "b\\sa120\\par\n",
                    "");
    /* Under a paragraph the indented line is more of the paragraph, and the next line too. */
    expect_body("text\n    more\n[a]: /u\n\n[a]",
                PLAIN "text more [a]: /u\\par\n" PLAIN "[a]\\par\n");
    /* #878 comes first: right after a footnote, indented lines are the footnote's. */
    expect_fragment("a[^x]\n\n[^x]: first\n    second\n\n    third", "first second\\line third",
                    "\\highlight6");
    /* A term's description is indented three columns at most (#971); under a term the line is
     * more of the term's paragraph, and after a blank line it is code. */
    expect_body("term\n    : text", PLAIN "term : text\\par\n");
    expect_body("term\n\n    : text", PLAIN "term\\par\n" CODE_OPEN CODE_TOP ": text" CODE_END);
}

/* Tabs stop at every fourth column; line endings; the end of the note; the blocks around. */
static void verify_indented_code_edges(void)
{
    expect_body("\tcode\n  \tsecond\n\t\tthird\n     fourth",
                CODE_OPEN CODE_TOP "code\\par\n" CODE_LINE "second\\par\n" CODE_LINE
                                   "\tthird\\par\n" CODE_LINE " fourth" CODE_END);
    /* Examples 5 to 7: a tab that is partly the container's leaves its other columns as spaces. */
    expect_body("- foo\n\n\t\tbar",
                ITEM_MARK("\\bullet") "foo\\par\n" CODE_OPEN ITEM_CODE_TOP "  bar" CODE_END);
    expect_body(">\t\tfoo", CODE_OPEN QUOTE_CODE_TOP "  foo" CODE_END);
    expect_body("-\t\tfoo",
                "\\pard\\li440\\fi-220\\tx440\\sb0\\sa0\\sl240\\slmult1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }\\par\n" CODE_OPEN ITEM_CODE_TOP
                "  foo" CODE_END);
    expect_body("    a\r\n\r\n    b\r\nc\r\n", CODE_OPEN CODE_TOP
                "a\\par\n" CODE_LINE "\\par\n" CODE_LINE "b" CODE_END PLAIN "c\\par\n");
    expect_body("    a\r\r    b\r",
                CODE_OPEN CODE_TOP "a\\par\n" CODE_LINE "\\par\n" CODE_LINE "b" CODE_END);
    expect_body("    code", CODE_OPEN CODE_TOP "code" CODE_END);
    expect_body("    code\n", CODE_OPEN CODE_TOP "code" CODE_END);
    expect_body("    code\n\n\n", CODE_OPEN CODE_TOP "code" CODE_END);
    /* The blank lines after the code are not in it; three columns are no code. */
    expect_body("    code\n\n\n   text", CODE_OPEN CODE_TOP "code" CODE_END PLAIN "text\\par\n");
    expect_body("   text", PLAIN "text\\par\n");
    /* No copy slot is taken: the fence after the indented code is still the note's first. */
    expect_body("    a\n\n```\nb\n```",
                CODE_OPEN CODE_TOP "a" CODE_END CODE_OPEN CODE_PART CODE_HEAD_RIGHT CODE_COPY_OPEN
                                   "0" CODE_COPY_CLOSE "\\par\n" CODE_FIRST "b" CODE_END);
    /* A fence is opened three columns in at most, and closed the same: inside one, an indented
     * line is its content and keeps its indent; an indented fence line is code. */
    expect_body("```\n    a\n    ```\n```", CODE_OPEN CODE_HEAD_RIGHT CODE_COPY_OPEN
                "0" CODE_COPY_CLOSE "\\par\n" CODE_FIRST "    a\\par\n" CODE_LINE
                "    ```" CODE_END);
    expect_body("    ```\n    a", CODE_OPEN CODE_TOP "```\\par\n" CODE_LINE "a" CODE_END);
}

/* #1205: two code blocks with nothing shown between them are parted by an uncoloured row, or
 * the highlight in their spacing would make them one box. The row is the second block's first
 * paragraph: before its header line, or before its first line when it has none. */
#define FENCE_A CODE_HEAD_RIGHT CODE_COPY_OPEN "0" CODE_COPY_CLOSE "\\par\n" CODE_FIRST "a" CODE_END
static void verify_adjacent_code(void)
{
    /* A fence then indented code (the note hide saw), and the other way round. */
    expect_body("```\na\n```\n\n    b",
                CODE_OPEN FENCE_A CODE_OPEN CODE_PART CODE_TOP "b" CODE_END);
    expect_body("    b\n```c\n```", CODE_OPEN CODE_TOP "b" CODE_END CODE_OPEN CODE_PART CODE_HEAD
                                                       "{\\f0\\fs18\\cf9 c}\\sa120\\par\n}");
    /* A fence with lines and no header line (its only line is blank): before the first line. */
    expect_body("    b\n```\n\n```",
                CODE_OPEN CODE_TOP "b" CODE_END CODE_OPEN CODE_PART CODE_TOP "\\sa120\\par\n}");
    /* Indented code goes on over blank lines, so two of them meet only across what shows
     * nothing: a link reference definition, an empty fence. */
    expect_body("    a\n\n    b",
                CODE_OPEN CODE_TOP "a\\par\n" CODE_LINE "\\par\n" CODE_LINE "b" CODE_END);
    expect_body("    a\n\n[r]: https://example.com\n\n    b",
                CODE_OPEN CODE_TOP "a" CODE_END CODE_OPEN CODE_PART CODE_TOP "b" CODE_END);
    /* An empty fence shows nothing and writes no row; the blocks around it still meet, once. */
    expect_body("    a\n```\n```\n\n    b", CODE_OPEN CODE_TOP
                "a" CODE_END CODE_OPEN "}" CODE_OPEN CODE_PART CODE_TOP "b" CODE_END);
    expect_body("    a\n```\n```\n```\n```\n\n    b", CODE_OPEN CODE_TOP
                "a" CODE_END CODE_OPEN "}" CODE_OPEN "}" CODE_OPEN CODE_PART CODE_TOP "b" CODE_END);
    expect_body("```\n```\n\n    b", CODE_OPEN "}" CODE_OPEN CODE_TOP "b" CODE_END);
    /* The first block of the note, and a block after anything shown, have no row. */
    expect_body("    a\n\ntext\n\n    b", CODE_OPEN CODE_TOP
                "a" CODE_END PLAIN "text\\par\n" CODE_OPEN CODE_TOP "b" CODE_END);
    expect_body("    a\n```\n```\ntext\n\n    b", CODE_OPEN CODE_TOP
                "a" CODE_END CODE_OPEN "}" PLAIN "text\\par\n" CODE_OPEN CODE_TOP "b" CODE_END);
    /* In a list item: the item's code blocks meet; a new item's marker line is between. */
    expect_body(
        "- x\n\n  ```\n  a\n  ```\n\n      b",
        ITEM_MARK("\\bullet") "x\\par\n" CODE_OPEN
                              "\\pard\\qr\\li620\\ri0\\sb40\\sa60\\sl-260\\slmult0 " CODE_COPY_OPEN
                              "0" CODE_COPY_CLOSE "\\par\n"
                              "\\pard\\li620\\ri180\\sb100\\sa0\\sl240\\slmult1 a" CODE_END
                                  CODE_OPEN CODE_PART ITEM_CODE_TOP "b" CODE_END);
    expect_body("-     a\n-     b",
                "\\pard\\li440\\fi-220\\tx440\\sb0\\sa0\\sl240\\slmult1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }\\par\n" CODE_OPEN ITEM_CODE_TOP
                "a" CODE_END "\\pard\\li440\\fi-220\\tx440\\sb0\\sa0\\sl240\\slmult1 "
                "{\\f0\\fs22\\cf1\\b0\\highlight0 \\bullet\\tab }\\par\n" CODE_OPEN ITEM_CODE_TOP
                "b" CODE_END);
    /* A fence that shows its label only is a block too; fences in one quote meet. */
    expect_body(
        "```c\n```\n```\nb\n```", CODE_OPEN CODE_HEAD
        "{\\f0\\fs18\\cf9 c}\\sa120\\par\n}" CODE_OPEN CODE_PART CODE_HEAD_RIGHT CODE_COPY_OPEN
        "0" CODE_COPY_CLOSE "\\par\n" CODE_FIRST "b" CODE_END);
    expect_fragment("> ```\n> a\n> ```\n> ```\n> b\n> ```", "a" CODE_END CODE_OPEN CODE_PART, "");
    /* A diagram is not shaded: no row before it or after it. An empty fence left open at the
     * note's end writes none. */
    expect_fragment("```\na\n```\n```mermaid\ngraph LR\n```\n```\nb\n```", "b" CODE_END, CODE_PART);
    expect_body("    a\n```", CODE_OPEN CODE_TOP "a" CODE_END CODE_OPEN "}");
}

void run_markdown_tests(void)
{
    verify_adjacent_code();
    verify_indented_code_examples();
    verify_indented_code_containers();
    verify_indented_code_content();
    verify_indented_code_edges();
    verify_destination_shapes();
    verify_destination_decoding();
    verify_destination_allocations();
    verify_view_partitions();
    verify_numeric_emission();
    verify_emission_boundaries();
    verify_autolink_rendering();
    verify_heading_code_size();
    verify_character_references();
    verify_light_inline_bounds();
    verify_rule_spacing();
    (void)run_markdown_inline_storage_tests();
    (void)run_markdown_inline_storage_allocation_tests();
    verify_line_endings();
    verify_line_bounds();
    verify_line_byte_ranges();
    run_markdown_source_state_tests();
    run_markdown_table_indent_tests();
    verify_container_paths();
    verify_container_markers();
    verify_container_leaves();
    verify_container_columns();
    verify_container_queries();
    verify_container_style_boundaries();
    run_markdown_task_tests();
    verify_empty_owner_queries();
    verify_borrowed_column_rejections();
    verify_borrowed_marker_rejections();
    verify_nested_leaf_boundaries();
    verify_new_blocks();
    verify_new_inline();
    verify_large_syntax();
    verify_deep_and_wide();
    verify_deep_mixed_containers();
    verify_wide_delimiter_cells();
    verify_syntax_allocation();
    (void)run_markdown_table_allocation_tests();
    verify_plain();
    verify_paragraphs();
    verify_fonttbl();
    verify_unicode();
    verify_headings();
    verify_emphasis();
    verify_inline_edges();
    verify_code();
    verify_lists_quotes_links();
    verify_note_text();
    verify_text_buffer();
}
