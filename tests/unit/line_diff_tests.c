/* #1413 / ADR 0131: 行ごとの違い。 */
#include "line_diff.h"
#include "line_diff_text.h"
#include "unit_tests.h"

#include <stdlib.h>
#include <string.h>

static struct line_diff *_Nonnull diff_of(const char *_Nonnull older, const char *_Nonnull newer)
{
    struct line_diff_text left = {older, strlen(older)};
    struct line_diff_text right = {newer, strlen(newer)};
    struct line_diff *_Nullable diff = nullptr;
    require(line_diff_create(&left, &right, &diff) == LINE_DIFF_READY && diff != nullptr,
            "the two texts are compared");
    return diff;
}

/* 行の並びを「=行」「-行」「+行」を「|」でつないだ 1 行に写して比べる。 */
static void expect_rows(const char *_Nonnull older, const char *_Nonnull newer,
                        const char *_Nonnull expected)
{
    struct line_diff *diff = diff_of(older, newer);
    char shown[512] = {0};
    size_t used = 0;
    size_t changes = 0;
    for (size_t index = 0; index < line_diff_count(diff); ++index)
    {
        struct line_diff_row row = {0};
        require(line_diff_at(diff, index, &row), "every counted row is readable");
        const char *source = row.kind == LINE_DIFF_ONLY_NEW ? newer : older;
        const char marks[] = {'=', '-', '+'};
        shown[used++] = marks[row.kind];
        memcpy(shown + used, source + row.offset, row.length);
        used += row.length;
        shown[used++] = '|';
        changes += row.kind == LINE_DIFF_SAME ? 0U : 1U;
    }
    struct line_diff_row beyond = {0};
    require(strcmp(shown, expected) == 0, expected);
    require(line_diff_changes(diff) == changes &&
                !line_diff_at(diff, line_diff_count(diff), &beyond),
            "the change count matches the rows and the end is closed");
    line_diff_destroy(diff);
}

static void verify_same_and_empty(void)
{
    expect_rows("", "", "");
    expect_rows("a\nb\n", "a\nb\n", "=a|=b|");
    expect_rows("a\nb", "a\nb\n", "=a|=b|");
    expect_rows("a\r\nb\r\n", "a\nb\n", "=a|=b|");
    expect_rows("", "a\nb\n", "+a|+b|");
    expect_rows("a\nb\n", "", "-a|-b|");
    expect_rows("\n\n", "\n", "=|-|");
}

static void verify_changes(void)
{
    expect_rows("a\nb\nc\n", "a\nx\nc\n", "=a|-b|+x|=c|");
    expect_rows("a\nb\nc\n", "a\nc\n", "=a|-b|=c|");
    expect_rows("a\nc\n", "a\nb\nc\n", "=a|+b|=c|");
    expect_rows("a\nb\nc\nd\n", "b\nd\ne\n", "-a|=b|-c|=d|+e|");
    expect_rows("x\na\nb\n", "a\nb\ny\n", "-x|=a|=b|+y|");
    /* 同じ行が繰り返すときも、古い側・新しい側の順を保つ。 */
    expect_rows("a\na\nb\n", "a\nb\na\n", "=a|-a|=b|+a|");
    expect_rows("one\ntwo\n", "three\nfour\n", "-one|-two|+three|+four|");
}

/* 残りの升目が上限を超えると対応を取らない。先頭と末尾の同じ行は升目に数えない。 */
static void verify_limit(void)
{
    constexpr size_t many = 1001;
    char *older = calloc(many * 2 + 8, 1);
    char *newer = calloc(many * 2 + 8, 1);
    require(older != nullptr && newer != nullptr, "limit fixture");
    for (size_t line = 0; line < many; ++line)
    {
        memcpy(older + line * 2, "a\n", 2);
        memcpy(newer + line * 2, "b\n", 2);
    }
    struct line_diff_text left = {older, many * 2};
    struct line_diff_text right = {newer, many * 2};
    struct line_diff *diff = nullptr;
    require(line_diff_create(&left, &right, &diff) == LINE_DIFF_TOO_DIFFERENT && diff == nullptr,
            "1001 x 1001 differing lines are over the cell limit");
    left.length = right.length = 1000 * 2;
    require(line_diff_create(&left, &right, &diff) == LINE_DIFF_READY &&
                line_diff_changes(diff) == 2000,
            "1000 x 1000 differing lines are compared");
    line_diff_destroy(diff);
    diff = nullptr;
    right.bytes = older;
    right.length = left.length = many * 2;
    require(line_diff_create(&left, &right, &diff) == LINE_DIFF_READY &&
                line_diff_changes(diff) == 0 && line_diff_count(diff) == many,
            "identical long texts never reach the table");
    line_diff_destroy(diff);
    line_diff_destroy(nullptr);
    free(older);
    free(newer);
}

/* 要約を「=行」「-行」「+行」「~省いた数」に写して比べる。行番号は、その側での番号。 */
static void expect_digest(const char *_Nonnull older, const char *_Nonnull newer,
                          const char *_Nonnull expected)
{
    struct line_diff *diff = diff_of(older, newer);
    char shown[512] = {0};
    size_t used = 0;
    size_t gaps = 0;
    for (size_t index = 0; index < line_diff_digest_count(diff); ++index)
    {
        struct line_diff_row row = {0};
        require(line_diff_digest_at(diff, index, &row), "every digest row is readable");
        const char marks[] = {'=', '-', '+', '~'};
        shown[used++] = marks[row.kind];
        gaps += row.kind == LINE_DIFF_GAP ? 1U : 0U;
        size_t number = row.kind == LINE_DIFF_GAP ? row.length : row.line;
        shown[used++] = (char)('0' + number % 10);
    }
    struct line_diff_row beyond = {0};
    require(strcmp(shown, expected) == 0, expected);
    require(line_diff_kind_count(diff, LINE_DIFF_GAP) == gaps &&
                !line_diff_digest_at(diff, line_diff_digest_count(diff), &beyond),
            "the gap count matches and the digest end is closed");
    line_diff_destroy(diff);
}

static void verify_digest(void)
{
    expect_digest("a\nb\n", "a\nb\n", "");
    expect_digest("a\nb\nc\n", "a\nx\nc\n", "=1-2+2=3");
    /* 違う行の前後 2 行を残し、その外を 1 行の区切りにまとめる。 */
    expect_digest("1\n2\n3\n4\nX\n6\n7\n8\n9\n", "1\n2\n3\n4\nY\n6\n7\n8\n9\n", "~2=3=4-5+5=6=7~2");
    expect_digest("X\n2\n3\n4\n5\n6\n7\nZ\n", "Y\n2\n3\n4\n5\n6\n7\nW\n", "-1+1=2=3~2=6=7-8+8");
    expect_digest("X\n2\n3\n4\n5\nZ\n", "Y\n2\n3\n4\n5\nW\n", "-1+1=2=3=4=5-6+6");
    struct line_diff *diff = diff_of("a\nb\nc\n", "b\nd\n");
    require(line_diff_kind_count(diff, LINE_DIFF_SAME) == 1 &&
                line_diff_kind_count(diff, LINE_DIFF_ONLY_OLD) == 2 &&
                line_diff_kind_count(diff, LINE_DIFF_ONLY_NEW) == 1,
            "each kind is counted");
    line_diff_destroy(diff);
}

static void verify_text_lines(void)
{
    const char *body = "one\r\n\nthree";
    struct line_diff_text text = {body, strlen(body)};
    struct line_diff_row row = {0};
    require(line_diff_text_lines(&text) == 3, "three lines without a final newline");
    require(line_diff_text_line(&text, 0, &row) && row.offset == 0 && row.length == 3 &&
                row.line == 1 && row.kind == LINE_DIFF_SAME,
            "the first line drops its carriage return");
    require(line_diff_text_line(&text, 1, &row) && row.length == 0 && row.line == 2,
            "an empty line is a line");
    require(line_diff_text_line(&text, 2, &row) && row.offset == 6 && row.length == 5,
            "the last line needs no newline");
    require(!line_diff_text_line(&text, 3, &row) && row.offset == 6,
            "past the end nothing is read and the output is untouched");
    struct line_diff_text ended = {"a\n", 2};
    struct line_diff_text empty = {"", 0};
    require(line_diff_text_lines(&ended) == 1 && !line_diff_text_line(&ended, 1, &row) &&
                line_diff_text_lines(&empty) == 0 && !line_diff_text_line(&empty, 0, &row),
            "a final newline starts no line and an empty text has none");
}

void run_line_diff_tests(void)
{
    verify_text_lines();
    verify_digest();
    verify_same_and_empty();
    verify_changes();
    verify_limit();
}
