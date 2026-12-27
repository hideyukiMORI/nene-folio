#include "markdown_blocks.h"
#include "code_copy_target.h"
#include "code_syntax.h"
#include "diagram_limits.h"
#include "footnote_target.h"
#include "markdown_code_state.h"
#include "markdown_containers.h"
#include "markdown_definition_part.h"
#include "markdown_inline_tokens.h"
#include "markdown_media.h"
#include "markdown_references.h"
#include "markdown_source_map.h"
#include "markdown_table.h"
#include "markdown_table_state.h"
#include "markdown_task_kind.h"
#include "note_metadata.h"
#include "note_text.h"
#include "rtf_text.h"
#include "task_mark_target.h"
#include "text_buffer.h"
#include "ui_text.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* #1205: no code block has been written, or something else was written after the last one. */
constexpr size_t code_end_none = SIZE_MAX;

struct markdown_blocks
{
    struct text_buffer *_Nonnull out;
    struct markdown_media *_Nonnull media;
    struct markdown_references *_Nullable references;
    const char *_Nonnull source;
    size_t length;
    size_t next; /* 処理中の行の次の行の開始byte。fenceの先読みが使う。 */
    enum folio_language language;
    enum folio_contrast contrast;
    enum markdown_rtf_outcome outcome;
    struct markdown_span *_Nullable spans;
    size_t span_count;
    size_t span_capacity;
    size_t inline_length;
    struct markdown_containers *_Nullable containers;
    size_t paragraph_indent;
    size_t heading;
    bool paragraph_quote;
    bool paragraph_item;
    /* #971 / ADR0113: what the open paragraph is in a definition list, if anything. */
    enum markdown_definition_part definition;
    /* The last thing written was a description's row: a table that follows needs a paragraph
     * between, or RichEdit joins the two into one table. */
    bool after_description;
    enum markdown_task_kind task;
    /* #1521: where the text of the list item the open paragraph opens starts, or none. */
    size_t item;
    /* #1517 / ADR0137: the note is a task list (`tasks: true`): `[-]` is a mark too, and a
     * paragraph's mark is a link to its source line (`task_line`). `counted` is how far the
     * source lines have been counted, and `lines` the line that byte is on. */
    bool tasks;
    size_t task_line;
    size_t counted;
    size_t lines;
    char fence;
    size_t fence_length;
    size_t fence_indent;
    size_t code_indent;
    enum markdown_code_state code_state;
    /* #1192: the open code is an indented one (CommonMark 4.4): no fence closes it, a line
     * indented less does. `code_until` is the start of the line known to continue it, so the
     * blank lines before that one are its content without looking ahead again. */
    bool indented;
    size_t code_until;
    /* #1205: where the RTF of the last code block that showed something ends (past the empty
     * fences right after it, which show nothing). A code block that starts right there (only
     * blank or hidden lines between) is `parting`: its first paragraph writes an uncoloured row
     * first, or the two would look like one box. */
    size_t code_end;
    bool parting;
    struct code_syntax *_Nullable syntax;
    bool diagram;
    size_t diagram_slot;
    bool copyable; /* このfenceの原文をcode_slotへ集めている（ADR0098）。 */
    bool tabbed;   /* 直前が操作の札のある見出し行。最初のコード行が上の間隔を受け持つ。 */
    size_t code_slot;
    enum markdown_table_state table_state;
    struct markdown_line delimiter;
    /* #1008 / ADR0116: where each block came from, or none when not asked for. */
    struct markdown_source_map *_Nullable map;
    size_t group;    /* the code block or table being written; groups count from 1 */
    bool map_failed; /* an entry could not be kept; the render fails at its end */
    const char *_Nullable setext_end; /* the end of the underline of the heading being closed */
};

/* #1008: the start of the source line that holds `at`, and the end of the one that holds
 * `end` (its newline not included). */
static size_t line_begin(const struct markdown_blocks *_Nonnull parser, size_t at)
{
    while (at > 0 && parser->source[at - 1] != '\n' && parser->source[at - 1] != '\r')
        --at;
    return at;
}

static size_t line_end(const struct markdown_blocks *_Nonnull parser, size_t at)
{
    while (at < parser->length && parser->source[at] != '\n' && parser->source[at] != '\r')
        ++at;
    return at;
}

/* #1008: the kinds that belong to a fence (code or diagram) or a table. */
static bool grouped(enum markdown_source_kind kind)
{
    switch (kind)
    {
    case MARKDOWN_SOURCE_CODE_HEADER:
    case MARKDOWN_SOURCE_CODE_LINE:
    case MARKDOWN_SOURCE_CODE_END:
    case MARKDOWN_SOURCE_DIAGRAM:
    case MARKDOWN_SOURCE_TABLE_ROW:
    case MARKDOWN_SOURCE_LITERAL_ROW:
        return true;
    case MARKDOWN_SOURCE_PARAGRAPH:
    case MARKDOWN_SOURCE_HEADING:
    case MARKDOWN_SOURCE_RULE:
    case MARKDOWN_SOURCE_DEFINITION:
    case MARKDOWN_SOURCE_SEPARATOR:
    case MARKDOWN_SOURCE_FOOTNOTE:
        return false;
    }
    return false;
}

/* #1008: records a block that starts in the RTF here: the source lines from the line of
 * `first` to the line of `last`, its content at `caret` (all byte pointers into the source). */
static void record(struct markdown_blocks *_Nonnull parser, enum markdown_source_kind kind,
                   struct markdown_span lines, const char *_Nonnull caret)
{
    if (parser->map == nullptr || parser->map_failed)
        return;
    size_t first = (size_t)(lines.bytes - parser->source);
    struct markdown_source_entry entry = {
        .rtf = text_buffer_length(parser->out),
        .begin = line_begin(parser, first),
        .end = line_end(parser, first + lines.length),
        .caret = (size_t)(caret - parser->source),
        .kind = kind,
        .group = grouped(kind) ? parser->group : 0,
        .item = kind == MARKDOWN_SOURCE_PARAGRAPH ? parser->item : markdown_source_none,
        .level = markdown_containers_items(parser->containers),
        .item_end = parser->length};
    /* Not the outcome: the next step of the traversal would write over it. */
    parser->map_failed = !markdown_source_map_add(parser->map, entry);
}

/* The source of the open paragraph's spans, from the first to the end of the last. */
static struct markdown_span spans_source(const struct markdown_blocks *_Nonnull parser)
{
    const struct markdown_span *first = &parser->spans[0];
    const struct markdown_span *last = &parser->spans[parser->span_count - 1];
    return (struct markdown_span){.bytes = first->bytes,
                                  .length = (size_t)(last->bytes + last->length - first->bytes)};
}

static struct markdown_span line_source(struct markdown_line line)
{
    return (struct markdown_span){.bytes = line.bytes, .length = line.length};
}

static bool reserve_spans(struct markdown_blocks *_Nonnull parser)
{
    if (parser->span_count < parser->span_capacity)
        return true;
    size_t capacity = parser->span_capacity == 0 ? 8 : parser->span_capacity * 2;
    if (capacity < parser->span_capacity || capacity > SIZE_MAX / sizeof *parser->spans)
        return false;
    struct markdown_span *grown = realloc(parser->spans, capacity * sizeof *parser->spans);
    if (grown == nullptr)
        return false;
    parser->spans = grown;
    parser->span_capacity = capacity;
    return true;
}

static bool add_span(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    if (!markdown_line_valid(line))
    {
        parser->outcome = MARKDOWN_RTF_INVALID_INPUT;
        return false;
    }
    if (!reserve_spans(parser))
        return false;
    size_t length = line.length - line.content;
    if (parser->inline_length > SIZE_MAX - length - 1)
        return false;
    if (parser->span_count == 0)
    {
        parser->paragraph_indent = markdown_containers_indent(parser->containers);
        parser->paragraph_quote = markdown_containers_quote_depth(parser->containers) != 0;
        parser->paragraph_item = markdown_containers_pending(parser->containers) != 0;
    }
    if (parser->span_count != 0)
        ++parser->inline_length;
    parser->spans[parser->span_count++] = (struct markdown_span){
        .bytes = line.bytes + line.content, .length = length, .offset = parser->inline_length};
    parser->inline_length += length;
    return true;
}

static void indent(struct text_buffer *_Nonnull out, size_t value)
{
    if (value == 0)
        return;
    text_buffer_append_text(out, "\\li");
    rtf_text_number(out, value);
}

/* The check's glyph: an empty box, a box with a check, and (#1517) a box with a bar for on hold,
 * so the three states differ by shape alone, in the text colour. */
static const char *_Nullable task_glyph(enum markdown_task_kind task)
{
    switch (task)
    {
    case MARKDOWN_TASK_KIND_NONE:
        return nullptr;
    case MARKDOWN_TASK_KIND_OPEN:
        return "\\u9744?"; /* U+2610 BALLOT BOX */
    case MARKDOWN_TASK_KIND_DONE:
        return "\\u9745?"; /* U+2611 BALLOT BOX WITH CHECK */
    case MARKDOWN_TASK_KIND_HOLD:
        return "\\u9703?"; /* U+25E7 SQUARE WITH LEFT HALF BLACK: as wide as the ballot boxes */
    }
    return nullptr;
}

/* #1517 / ADR0137 decision 3: in a task list the glyph is a link to the mark's source line, so
 * a click, the link key and the reader's link all reach the one change. It keeps the text colour
 * and no underline: it looks like every other check. */
static bool task_label(struct markdown_blocks *_Nonnull parser, enum markdown_task_kind task,
                       bool linked)
{
    const char *_Nullable glyph = task_glyph(task);
    if (glyph == nullptr)
        return false;
    if (linked)
    {
        text_buffer_append_text(parser->out, "{\\field{\\*\\fldinst{HYPERLINK \"");
        task_mark_target_append(parser->out, parser->task_line);
        text_buffer_append_text(parser->out, "\"}}{\\fldrslt{\\cf1\\ul0 ");
    }
    text_buffer_append_text(parser->out, glyph);
    if (linked)
        text_buffer_append_text(parser->out, "}}}");
    text_buffer_append_text(parser->out, "\\tab ");
    return true;
}

static void marker_label(struct markdown_blocks *_Nonnull parser, enum markdown_task_kind task,
                         bool linked)
{
    text_buffer_append_text(parser->out, "{\\f0\\fs22\\cf1\\b0\\highlight0 ");
    bool labelled = task_label(parser, task, linked);
    if (!labelled && !markdown_containers_marker_ordered(parser->containers))
        text_buffer_append_text(parser->out, "\\bullet\\tab ");
    if (!labelled && markdown_containers_marker_ordered(parser->containers))
    {
        rtf_text_number(parser->out, markdown_containers_marker_number(parser->containers));
        char delimiter = markdown_containers_marker_delimiter(parser->containers);
        rtf_text_append(parser->out, &delimiter, 1);
        text_buffer_append_text(parser->out, "\\tab ");
    }
    text_buffer_append_text(parser->out, "}");
    markdown_containers_consume_marker(parser->containers);
}

static void marker_position(struct markdown_blocks *_Nonnull parser, size_t body)
{
    size_t marker = markdown_containers_marker_indent(parser->containers) - 220;
    text_buffer_append_text(parser->out, "\\fi-");
    rtf_text_number(parser->out, body - marker);
    text_buffer_append_text(parser->out, "\\tx");
    rtf_text_number(parser->out, body);
}

static void marker_paragraph(struct markdown_blocks *_Nonnull parser)
{
    size_t body = markdown_containers_marker_indent(parser->containers);
    text_buffer_append_text(parser->out, "\\pard");
    indent(parser->out, body);
    marker_position(parser, body);
    text_buffer_append_text(parser->out, "\\sb0\\sa0\\sl240\\slmult1 ");
    marker_label(parser, MARKDOWN_TASK_KIND_NONE, false);
    text_buffer_append_text(parser->out, "\\par\n");
}

static void outer_markers(struct markdown_blocks *_Nonnull parser, size_t remaining)
{
    while (markdown_containers_pending(parser->containers) > remaining)
        marker_paragraph(parser);
}

/* Body text is 22 half-points (11 pt); headings h1-h3 are larger and h4-h6 keep the body size. */
static size_t text_half_points(size_t heading)
{
    static const size_t sizes[] = {22, 44, 34, 28, 22, 22, 22};
    return sizes[heading];
}

static void heading_header(struct markdown_blocks *_Nonnull parser)
{
    /* #975 / ADR0114: the paragraph's style is its heading level (the document's stylesheet
     * names \\s1-\\s6 "heading 1"-"heading 6"); the pane reads it back to find the headings. */
    text_buffer_append_text(parser->out, "\\pard\\s");
    rtf_text_number(parser->out, parser->heading);
    text_buffer_append_text(parser->out, "\\sb");
    rtf_text_number(parser->out, parser->paragraph_item ? 0 : (parser->heading <= 3 ? 200 : 160));
    text_buffer_append_text(parser->out,
                            parser->heading <= 3 ? "\\sa80\\b\\cf2\\fs" : "\\sa60\\b0\\cf2\\fs");
    rtf_text_number(parser->out, text_half_points(parser->heading));
    indent(parser->out, parser->paragraph_indent);
    if (markdown_containers_pending(parser->containers) != 0)
    {
        marker_position(parser, parser->paragraph_indent);
        text_buffer_append_text(parser->out, " ");
        marker_label(parser, parser->task, false);
    }
    else
        text_buffer_append_text(parser->out, " ");
}

static void paragraph_header(struct markdown_blocks *_Nonnull parser)
{
    if (parser->heading != 0)
    {
        heading_header(parser);
        return;
    }
    text_buffer_append_text(parser->out, "\\pard");
    indent(parser->out, parser->paragraph_indent);
    bool marker = markdown_containers_pending(parser->containers) != 0;
    if (marker)
        marker_position(parser, parser->paragraph_indent);
    text_buffer_append_text(parser->out,
                            markdown_containers_in_list(parser->containers) ? "\\sa40" : "\\sa80");
    text_buffer_append_text(parser->out, "\\sl240\\slmult1");
    text_buffer_append_text(parser->out, parser->paragraph_quote ? "\\cf3 " : "\\cf1 ");
    if (marker)
        marker_label(parser, parser->task, parser->tasks);
}

/* #971 / ADR0113: a term is a line in the link colour; a description is a one-cell table row
 * whose only border is its left one (RichEdit draws no paragraph borders, ADR0005), so the
 * thin rule runs beside every line of it. The pane fits the cell to its width like any table. */
static void definition_header(struct markdown_blocks *_Nonnull parser)
{
    switch (parser->definition)
    {
    case MARKDOWN_DEFINITION_NONE:
        return;
    case MARKDOWN_DEFINITION_TERM:
        text_buffer_append_text(parser->out, "\\pard\\sa20\\sl240\\slmult1\\cf4 ");
        return;
    case MARKDOWN_DEFINITION_DESCRIPTION:
        text_buffer_append_text(
            parser->out, "\\trowd\\trgaph120\\trleft80"
                         "\\clbrdrt\\brdrs\\brdrw1\\brdrcf11\\clbrdrb\\brdrs\\brdrw1\\brdrcf11"
                         "\\clbrdrl\\brdrs\\brdrw15\\brdrcf4\\clbrdrr\\brdrs\\brdrw1\\brdrcf11"
                         "\\cellx9000\\pard\\intbl\\sa0\\sl240\\slmult1\\cf1\\fs22 ");
        return;
    }
}

static void definition_end(struct markdown_blocks *_Nonnull parser)
{
    switch (parser->definition)
    {
    case MARKDOWN_DEFINITION_NONE:
        return;
    case MARKDOWN_DEFINITION_TERM:
        text_buffer_append_text(parser->out, "\\cf1\\par\n");
        return;
    case MARKDOWN_DEFINITION_DESCRIPTION:
        text_buffer_append_text(parser->out, "\\cell\\row\n");
        return;
    }
}

static bool flush_definition(struct markdown_blocks *_Nonnull parser)
{
    record(parser, MARKDOWN_SOURCE_DEFINITION, spans_source(parser), parser->spans[0].bytes);
    definition_header(parser);
    parser->outcome = markdown_inline_tokens_render(
        (struct markdown_render){parser->out, parser->media, 22, parser->references},
        (struct markdown_view){
            .spans = parser->spans, .count = parser->span_count, .length = parser->inline_length});
    if (parser->outcome != MARKDOWN_RTF_CONVERTED)
        return false;
    definition_end(parser);
    parser->after_description = parser->definition == MARKDOWN_DEFINITION_DESCRIPTION;
    parser->span_count = parser->inline_length = 0;
    parser->task = MARKDOWN_TASK_KIND_NONE;
    parser->item = markdown_source_none;
    parser->definition = MARKDOWN_DEFINITION_NONE;
    return true;
}

static bool flush(struct markdown_blocks *_Nonnull parser)
{
    if (parser->span_count == 0)
        return true;
    if (parser->definition != MARKDOWN_DEFINITION_NONE)
        return flush_definition(parser);
    parser->after_description = false;
    struct markdown_span lines = spans_source(parser);
    if (parser->setext_end != nullptr)
        lines.length = (size_t)(parser->setext_end - lines.bytes);
    parser->setext_end = nullptr;
    record(parser, parser->heading != 0 ? MARKDOWN_SOURCE_HEADING : MARKDOWN_SOURCE_PARAGRAPH,
           lines, parser->spans[0].bytes);
    outer_markers(parser, 1);
    paragraph_header(parser);
    struct markdown_view view = {
        .spans = parser->spans, .count = parser->span_count, .length = parser->inline_length};
    parser->outcome = markdown_inline_tokens_render(
        (struct markdown_render){parser->out, parser->media, text_half_points(parser->heading),
                                 parser->references},
        view);
    if (parser->outcome != MARKDOWN_RTF_CONVERTED)
        return false;
    if (parser->heading != 0)
        text_buffer_append_text(parser->out, "\\b0\\cf1\\fs22");
    else if (parser->paragraph_quote)
        text_buffer_append_text(parser->out, "\\cf1");
    text_buffer_append_text(parser->out, "\\par\n");
    parser->span_count = parser->inline_length = parser->heading = 0;
    parser->task = MARKDOWN_TASK_KIND_NONE;
    parser->item = markdown_source_none;
    return true;
}

static bool close_code(struct markdown_blocks *_Nonnull parser)
{
    if (parser->diagram)
    {
        if (markdown_media_end_diagram(parser->media, parser->diagram_slot) != IMAGE_READY)
            parser->outcome = MARKDOWN_RTF_OUT_OF_MEMORY;
        parser->diagram = false;
        parser->code_state = MARKDOWN_CODE_STATE_OUTSIDE;
        return parser->outcome == MARKDOWN_RTF_CONVERTED;
    }
    bool shown = parser->code_state == MARKDOWN_CODE_STATE_PARAGRAPH;
    if (shown)
        text_buffer_append_text(parser->out, "\\sa120\\par\n");
    text_buffer_append_text(parser->out, "}");
    /* A block that showed nothing (an empty fence) leaves the one before it the last. */
    parser->code_end = (shown || parser->parting) ? text_buffer_length(parser->out) : code_end_none;
    parser->parting = false;
    parser->code_state = MARKDOWN_CODE_STATE_OUTSIDE;
    parser->indented = false;
    code_syntax_destroy(parser->syntax);
    parser->syntax = nullptr;
    if (parser->copyable &&
        markdown_media_end_code(parser->media, parser->code_slot) != IMAGE_READY)
        parser->outcome = MARKDOWN_RTF_OUT_OF_MEMORY;
    parser->copyable = false;
    return parser->outcome == MARKDOWN_RTF_CONVERTED;
}

static bool fence_closes(const struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    if (line.indent > 3 || line.content == line.length || line.bytes[line.content] != parser->fence)
        return false;
    size_t end = line.content;
    while (end < line.length && line.bytes[end] == parser->fence)
        ++end;
    if (end - line.content < parser->fence_length)
        return false;
    while (end < line.length && (line.bytes[end] == ' ' || line.bytes[end] == '\t'))
        ++end;
    return end == line.length;
}

/* #1205: RichEdit paints a paragraph's highlight into its spacing, so the space after one code
 * block and the space before the next would join into one surface. A thin row of the pane's
 * colour parts them. It is written after the new block's first entry of the source map, so its
 * paragraph is that block's (as a table's spacer is the table's). */
static void part_code(struct markdown_blocks *_Nonnull parser)
{
    if (!parser->parting)
        return;
    parser->parting = false;
    text_buffer_append_text(parser->out,
                            "{\\pard\\sb0\\sa0\\sl-120\\slmult0\\fs2\\highlight0\\par}\n");
}

/* Opens the code's surface, right after another code block's or not. */
static void open_code(struct markdown_blocks *_Nonnull parser)
{
    parser->parting = text_buffer_length(parser->out) == parser->code_end;
    text_buffer_append_text(parser->out, "{\\f1\\fs20\\cf5\\highlight6");
}

static const char *_Nonnull code_spacing(enum markdown_code_state state)
{
    switch (state)
    {
    case MARKDOWN_CODE_STATE_OUTSIDE:
    case MARKDOWN_CODE_STATE_EMPTY:
        return "120";
    case MARKDOWN_CODE_STATE_PARAGRAPH:
        return "0";
    }
    return "120";
}

/* fenceの字下げぶんを除いた、描画するコード行。描画・図の収集・コピー原文の先読みが共有する。 */
static bool code_content(const struct markdown_blocks *_Nonnull parser,
                         struct markdown_line *_Nonnull line)
{
    size_t removed = line->indent < parser->fence_indent ? line->indent : parser->fence_indent;
    return markdown_line_skip(line, removed);
}

/* 開いたfenceが描くコード行を結合した長さ（行間のLFを含み、末尾の改行は含まない）。
 * 終わりの判定は render_next と同じ述語（container の一致と閉じfence）だけを使い、何も書かない。
 * 上限の判定と見出し行の要否を、コード行を書く前に決めるための先読み（ADR0098）。 */
static size_t code_bytes(const struct markdown_blocks *_Nonnull parser)
{
    size_t bytes = 0;
    size_t lines = 0;
    size_t cursor = parser->next;
    while (cursor < parser->length)
    {
        struct markdown_line line = markdown_line_read(parser->source, parser->length, cursor);
        cursor = line.next;
        if (markdown_containers_match(parser->containers, &line) !=
                MARKDOWN_CONTAINER_MATCH_MATCHED ||
            fence_closes(parser, line))
            break;
        if (!code_content(parser, &line))
            return 0; /* 描画がINVALID_INPUTで止まる行。操作は出さない。 */
        bytes += line.padding + (line.length - line.prefix) + (lines++ == 0 ? 0 : 1);
    }
    return bytes;
}

static bool code_line(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    if (!code_content(parser, &line))
    {
        parser->outcome = MARKDOWN_RTF_INVALID_INPUT;
        return false;
    }
    if (parser->diagram)
    {
        markdown_media_diagram_line(parser->media, parser->diagram_slot, line);
        return true;
    }
    if (parser->copyable)
        markdown_media_code_line(parser->media, parser->code_slot, line);
    if (parser->code_state == MARKDOWN_CODE_STATE_PARAGRAPH)
        text_buffer_append_text(parser->out, "\\par\n");
    record(parser, MARKDOWN_SOURCE_CODE_LINE, line_source(line), line.bytes + line.prefix);
    part_code(parser);
    text_buffer_append_text(parser->out, "\\pard\\li");
    rtf_text_number(parser->out, parser->code_indent + 180);
    text_buffer_append_text(parser->out, "\\ri180\\sb");
    text_buffer_append_text(parser->out, parser->tabbed ? "100" : code_spacing(parser->code_state));
    parser->tabbed = false;
    text_buffer_append_text(parser->out, "\\sa0\\sl240\\slmult1 ");
    for (size_t index = 0; index < line.padding; ++index)
        text_buffer_append_text(parser->out, " ");
    if (parser->syntax == nullptr)
        return false;
    code_syntax_append(parser->syntax, line.bytes + line.prefix, line.length - line.prefix);
    parser->code_state = MARKDOWN_CODE_STATE_PARAGRAPH;
    return true;
}

/* 文書の中の札は、言語ラベルと同じ控えめな文字（code_comment・色表の 9）で、地を塗らない。
 * 通常の配色では UI がこの上へボタンを描くので（ADR0098 第3版）、これは下に透けて見えた
 * ときと装飾が出ないときの見え方で、塗った札より目立たず、読めるリンクのままになる。
 * コード面との比は全配色で4.5:1以上。高コントラストは本文の文字色（色表の 1）と下線。
 * 通常の配色では下線の書式を付けない（RichEdit は friendly name のリンクへ自前の下線を
 * 文字色で引くので、表示には下線が残る）。 */
static const char *_Nonnull action_format(enum folio_contrast contrast)
{
    switch (contrast)
    {
    case FOLIO_CONTRAST_STANDARD:
        return "\"}}{\\fldrslt{\\f0\\fs18\\cf9\\ul0 ";
    case FOLIO_CONTRAST_HIGH:
        return "\"}}{\\fldrslt{\\f0\\fs18\\cf1\\ul ";
    }
    return "\"}}{\\fldrslt{\\f0\\fs18\\cf1\\ul ";
}

/* 札の文言の前の、改行しない空白の数。通常の配色では UI が札の上へ絵と文言のボタンを描くので
 * （ADR0098 第3版）、その幅（絵・間・左右の余白で約27pt）を文書の側で確保する。飾らない
 * 高コントラストでは短い札のまま。後ろは 4 と 2。 */
static size_t action_lead(enum folio_contrast contrast)
{
    switch (contrast)
    {
    case FOLIO_CONTRAST_STANDARD:
        return 12;
    case FOLIO_CONTRAST_HIGH:
        return 2;
    }
    return 2;
}

/* コピーの操作（ADR0098 第2版）。宛先は内部の識別子。リンクの区間は札全体で、文言の前後の
 * 改行しない空白も含める（塗りと押せる範囲を同じにし、折返しで割れないようにする）。 */
static void code_copy_action(struct markdown_blocks *_Nonnull parser)
{
    const char *label = ui_text_line(UI_TEXT_CODE_COPY, parser->language);
    size_t lead = action_lead(parser->contrast);
    text_buffer_append_text(parser->out, "{\\field{\\*\\fldinst{HYPERLINK \"");
    code_copy_target_append(parser->out, parser->code_slot);
    text_buffer_append_text(parser->out, action_format(parser->contrast));
    for (size_t index = 0; index < lead; ++index)
        text_buffer_append_text(parser->out, "\\~");
    rtf_text_append(parser->out, label, strlen(label));
    text_buffer_append_text(parser->out, lead == 2 ? "\\~\\~}}}" : "\\~\\~\\~\\~}}}");
}

/* 見出し行: 言語ラベル（あれば）とコピーの操作（原文を集めるブロックだけ）。どちらも無ければ
 * 何も書かない（未指定の空fenceは従来どおり）。操作のある行は段落を右寄せにし、右の余白を
 * 0、前の間隔を2pt、後を3pt、行送りを固定の13ptにして、札をブロックの右上の角へ小さく付ける。
 * RichEdit は文字の地を段落の前後の間隔まで塗るので、札の高さは 2+13+3 の18ptで、長い
 * ラベルが折り返しても行ごとの高さが変わらない。札の下からコードまでの5ptは最初のコード行が
 * 持つ。幅や倍率は追わない（ADR0098 第2版）。 */
static void code_header(struct markdown_blocks *_Nonnull parser, struct markdown_span word)
{
    if (word.length == 0 && !parser->copyable)
        return;
    part_code(parser);
    text_buffer_append_text(parser->out, parser->copyable ? "\\pard\\qr\\li" : "\\pard\\li");
    rtf_text_number(parser->out, parser->code_indent + 180);
    text_buffer_append_text(parser->out, parser->copyable
                                             ? "\\ri0\\sb40\\sa60\\sl-260\\slmult0 "
                                             : "\\ri180\\sb120\\sa80\\sl240\\slmult1 ");
    parser->tabbed = parser->copyable;
    if (word.length != 0)
    {
        text_buffer_append_text(parser->out, "{\\f0\\fs18\\cf9 ");
        rtf_text_append(parser->out, word.bytes, word.length);
        text_buffer_append_text(parser->out, "}");
    }
    /* ラベルと操作の間は全角幅の空白1つ（約9pt）で離す。塗らないよう、リンクの外に置く。 */
    if (word.length != 0 && parser->copyable)
        text_buffer_append_text(parser->out, "{\\f0\\fs18\\cf9 \\u8195?}");
    if (parser->copyable)
        code_copy_action(parser);
    parser->code_state = MARKDOWN_CODE_STATE_PARAGRAPH;
}

/* 集める原文が空でなく上限内のブロックだけ、コピー用のslotを取る。 */
static bool begin_copy(struct markdown_blocks *_Nonnull parser)
{
    size_t bytes = code_bytes(parser);
    if (bytes == 0)
        return true;
    enum image_outcome begun = markdown_media_begin_code(parser->media, bytes, &parser->code_slot);
    parser->copyable = begun == IMAGE_READY;
    if (begun == IMAGE_OUT_OF_MEMORY)
        parser->outcome = MARKDOWN_RTF_OUT_OF_MEMORY;
    return begun != IMAGE_OUT_OF_MEMORY;
}

/* The code's left edge is its containers' (a list item's or a quote's body). */
static bool place_code(struct markdown_blocks *_Nonnull parser)
{
    parser->code_indent = markdown_containers_indent(parser->containers);
    if (parser->code_indent > SIZE_MAX - 180)
        parser->outcome = MARKDOWN_RTF_INVALID_INPUT;
    return parser->code_indent <= SIZE_MAX - 180;
}

/* #1008: a fence opens a group; a mermaid fence is one diagram, any other a code block. */
static void record_fence(struct markdown_blocks *_Nonnull parser, struct markdown_line line,
                         bool mermaid)
{
    ++parser->group;
    record(parser, mermaid ? MARKDOWN_SOURCE_DIAGRAM : MARKDOWN_SOURCE_CODE_HEADER,
           line_source(line), line.bytes + line.content);
}

static bool start_fence(struct markdown_blocks *_Nonnull parser, struct markdown_line line,
                        size_t length)
{
    parser->after_description = false;
    size_t info = line.content + length;
    struct markdown_span word = code_language_word(line.bytes + info, line.length - info);
    bool mermaid = word.length == 7 && memcmp(word.bytes, "mermaid", 7) == 0;
    record_fence(parser, line, mermaid);
    outer_markers(parser, 0);
    parser->fence = line.bytes[line.content];
    parser->code_state = MARKDOWN_CODE_STATE_EMPTY;
    parser->fence_length = length;
    parser->fence_indent = line.indent;
    if (!place_code(parser))
        return false;
    if (mermaid)
    {
        parser->diagram = true;
        parser->diagram_slot = diagram_none;
        enum image_outcome result =
            markdown_media_begin_diagram(parser->media, &parser->diagram_slot);
        if (result == IMAGE_OUT_OF_MEMORY || result == IMAGE_FAILED)
            return false;
        text_buffer_append_text(parser->out, "{\\pard\\sb120\\sa120\\sl240\\slmult1\\highlight0");
        indent(parser->out, parser->code_indent);
        text_buffer_append_text(parser->out, " ");
        if (result == IMAGE_READY)
            markdown_media_placeholder(parser->out, parser->diagram_slot);
        text_buffer_append_text(parser->out, "\\par}\n");
        return true;
    }
    enum code_language language = code_language_parse(line.bytes + info, line.length - info);
    parser->outcome = code_syntax_create(language, parser->out, &parser->syntax);
    if (parser->outcome != MARKDOWN_RTF_CONVERTED)
        return false;
    if (!begin_copy(parser))
        return false;
    open_code(parser);
    code_header(parser, word);
    return true;
}

/* #1192 / CommonMark 4.4: a line indented four columns or more, where no paragraph is open,
 * starts an indented code block (in a list item or a quote the columns count from its body).
 * A line the link definitions took (a footnote's continuation, #878) never comes here. */
static bool indented_starts(const struct markdown_blocks *_Nonnull parser,
                            struct markdown_line line)
{
    return parser->span_count == 0 && line.indent >= 4;
}

/* The block looks like a fence with no language, without the header line: it has no label, no
 * colours and no Copy (so no copy slot is taken). Its lines are one group of the source map; a
 * list marker that waits is written on a line of its own, as before a fence, and belongs to the
 * first code line. */
static bool start_indented(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    parser->after_description = false;
    ++parser->group;
    if (markdown_containers_pending(parser->containers) != 0)
        record(parser, MARKDOWN_SOURCE_CODE_LINE, line_source(line), line.bytes + line.content);
    outer_markers(parser, 0);
    parser->fence_indent = 4;
    if (!place_code(parser))
        return false;
    parser->outcome = code_syntax_create(CODE_LANGUAGE_PLAIN, parser->out, &parser->syntax);
    if (parser->outcome != MARKDOWN_RTF_CONVERTED)
        return false;
    parser->indented = true;
    parser->code_until = 0;
    parser->code_state = MARKDOWN_CODE_STATE_EMPTY;
    open_code(parser);
    return code_line(parser, line);
}

/* Blank lines are part of an indented code block only when another of its lines follows them
 * (the block has no blank lines at its end). `at` is the blank line's start. */
static bool indented_resumes(struct markdown_blocks *_Nonnull parser, size_t at)
{
    if (at < parser->code_until)
        return true;
    size_t cursor = parser->next;
    while (cursor < parser->length)
    {
        struct markdown_line line = markdown_line_read(parser->source, parser->length, cursor);
        if (markdown_containers_match(parser->containers, &line) !=
            MARKDOWN_CONTAINER_MATCH_MATCHED)
            return false;
        if (!markdown_line_blank(line))
        {
            parser->code_until = line.indent >= 4 ? cursor : 0;
            return line.indent >= 4;
        }
        cursor = line.next;
    }
    return false;
}

/* Whether the line (its containers matched) ends the open indented code block: a line indented
 * less than four columns, or blank lines that no code line follows. A fence is never ended here.
 */
static bool indented_ends(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    if (!parser->indented)
        return false;
    if (!markdown_line_blank(line))
        return line.indent < 4;
    return !indented_resumes(parser, (size_t)(line.bytes - parser->source));
}

/* #1517: the source line (from 1) that holds `at`, counted the way task_lines_number counts (an LF,
 * a CRLF and a lone CR each end one). Items come in source order, so the count only goes on. */
static size_t source_line(struct markdown_blocks *_Nonnull parser, size_t at)
{
    for (; parser->counted < at; ++parser->counted)
        if (parser->source[parser->counted] == '\n' ||
            (parser->source[parser->counted] == '\r' &&
             parser->source[parser->counted + 1] != '\n'))
            ++parser->lines;
    return parser->lines;
}

/* The kind the byte between the brackets marks. `[-]` is a mark only in a task list (#1517). */
static bool task_kind_of(char mark, bool tasks, enum markdown_task_kind *_Nonnull out)
{
    if (mark == '-' && tasks)
        *out = MARKDOWN_TASK_KIND_HOLD;
    else if (mark == ' ')
        *out = MARKDOWN_TASK_KIND_OPEN;
    else if (mark == 'x' || mark == 'X')
        *out = MARKDOWN_TASK_KIND_DONE;
    else
        return false;
    return true;
}

static void task_marker(struct markdown_blocks *_Nonnull parser,
                        struct markdown_line *_Nonnull line)
{
    size_t start = line->content;
    if (parser->span_count != 0 || !markdown_containers_task_start(parser->containers))
        return;
    parser->item = (size_t)(line->bytes + start - parser->source);
    if (line->length - start < 4 || line->bytes[start] != '[' || line->bytes[start + 2] != ']' ||
        (line->bytes[start + 3] != ' ' && line->bytes[start + 3] != '\t'))
        return;
    if (!task_kind_of(line->bytes[start + 1], parser->tasks, &parser->task))
        return;
    if (parser->tasks)
        parser->task_line = source_line(parser, parser->item);
    line->content += 4;
}

static bool blank_byte(char byte)
{
    return byte == ' ' || byte == '\t';
}

/* 末尾の空白とタブを除いた長さ。 */
static size_t trimmed_length(struct markdown_line line)
{
    while (line.length > line.content && blank_byte(line.bytes[line.length - 1]))
        --line.length;
    return line.length;
}

static struct markdown_line heading_content(struct markdown_line line, size_t level)
{
    line.content += level; /* # だけの行では、ここが行の終わり。後ろの空白とタブは次で飛ばす */
    while (line.content < line.length && blank_byte(line.bytes[line.content]))
        ++line.content;
    line.length = trimmed_length(line);
    /* 閉じの # の並び: 前が空白かタブのとき、または中身がそれだけのときに外す（CommonMark 4.2）。
     * 外した後に残る末尾の空白とタブも落とす。前が字なら、# は見出しの文字のまま。 */
    size_t hashes = line.length;
    while (hashes > line.content && line.bytes[hashes - 1] == '#')
        --hashes;
    if (hashes == line.length || (hashes > line.content && !blank_byte(line.bytes[hashes - 1])))
        return line;
    line.length = hashes;
    line.length = trimmed_length(line);
    return line;
}

static bool heading_line(struct markdown_blocks *_Nonnull parser, struct markdown_line line,
                         size_t level)
{
    if (!flush(parser))
        return false;
    parser->heading = level;
    return add_span(parser, heading_content(line, level)) && flush(parser);
}

static void rule(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    parser->after_description = false;
    record(parser, MARKDOWN_SOURCE_RULE, line_source(line), line.bytes + line.content);
    outer_markers(parser, 0);
    /* RichEdit extends the highlight into paragraph spacing. Keep the gaps uncolored. */
    static const char gap[] = "{\\pard\\sb0\\sa0\\sl-240\\slmult0\\fs2\\highlight0\\par}\n";
    text_buffer_append_text(parser->out, gap);
    text_buffer_append_text(parser->out, "{\\pard\\sb0\\sa0\\sl-20\\slmult0\\fs2\\highlight3");
    indent(parser->out, markdown_containers_indent(parser->containers));
    text_buffer_append_text(parser->out, "\\par}\n");
    text_buffer_append_text(parser->out, gap);
}

static void literal_text(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    text_buffer_append_text(parser->out, "\\pard\\sa80\\sl240\\slmult1\\cf1 ");
    rtf_text_append(parser->out, line.bytes, line.length);
    text_buffer_append_text(parser->out, "\\par\n");
}

static bool literal_row(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    record(parser, MARKDOWN_SOURCE_LITERAL_ROW, line_source(line), line.bytes + line.content);
    literal_text(parser, line);
    return true;
}

/* #1008: the table's first row, recorded before the spacer a description needs, so the spacer's
 * paragraph is the table's. */
static void record_table(struct markdown_blocks *_Nonnull parser, struct markdown_line line,
                         struct markdown_line delimiter)
{
    bool native = parser->table_state == MARKDOWN_TABLE_STATE_NATIVE;
    struct markdown_span lines =
        native
            ? (struct markdown_span){.bytes = line.bytes,
                                     .length =
                                         (size_t)(delimiter.bytes + delimiter.length - line.bytes)}
            : line_source(line);
    record(parser, native ? MARKDOWN_SOURCE_TABLE_ROW : MARKDOWN_SOURCE_LITERAL_ROW, lines,
           line.bytes + line.content);
    if (parser->after_description)
        text_buffer_append_text(parser->out, "{\\pard\\sb0\\sa0\\sl-80\\slmult0\\fs2\\par}\n");
    parser->after_description = false;
}

static bool start_table(struct markdown_blocks *_Nonnull parser, struct markdown_line line,
                        struct markdown_line delimiter)
{
    if (!flush(parser))
        return false;
    parser->delimiter = delimiter;
    ++parser->group;
    size_t indent_twips = markdown_containers_indent(parser->containers);
    parser->table_state = markdown_table_native(markdown_table_columns(line), indent_twips)
                              ? MARKDOWN_TABLE_STATE_NATIVE
                              : MARKDOWN_TABLE_STATE_LITERAL;
    record_table(parser, line, delimiter);
    if (parser->table_state == MARKDOWN_TABLE_STATE_LITERAL)
    {
        while (markdown_containers_pending(parser->containers) != 0)
            markdown_containers_consume_marker(parser->containers);
        literal_text(parser, line);
        return literal_row(parser, delimiter);
    }
    outer_markers(parser, 0);
    struct markdown_table_format format = {.kind = MARKDOWN_ROW_KIND_HEADER,
                                           .indent_twips = indent_twips};
    parser->outcome = markdown_table_row(
        (struct markdown_render){parser->out, parser->media, 22, parser->references}, line,
        delimiter, format);
    return parser->outcome == MARKDOWN_RTF_CONVERTED;
}

static bool table_body(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    if (parser->table_state == MARKDOWN_TABLE_STATE_LITERAL)
        return literal_row(parser, line);
    record(parser, MARKDOWN_SOURCE_TABLE_ROW, line_source(line), line.bytes + line.content);
    struct markdown_table_format format = {.kind = MARKDOWN_ROW_KIND_BODY,
                                           .indent_twips =
                                               markdown_containers_indent(parser->containers)};
    parser->outcome = markdown_table_row(
        (struct markdown_render){parser->out, parser->media, 22, parser->references}, line,
        parser->delimiter, format);
    return parser->outcome == MARKDOWN_RTF_CONVERTED;
}

static bool special_line(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    size_t level = markdown_line_heading(line);
    if (level != 0)
        return heading_line(parser, line, level);
    if (markdown_line_thematic(line))
    {
        if (!flush(parser))
            return false;
        rule(parser, line);
        return true;
    }
    size_t fence = markdown_line_fence(line);
    if (fence != 0)
    {
        if (!flush(parser))
            return false;
        return start_fence(parser, line, fence);
    }
    task_marker(parser, &line);
    return add_span(parser, line);
}

/* #971: `: text` right under a one-line paragraph at the top level (the term), or under a
 * description, starts a description. Anywhere else the line is ordinary text. */
static bool definition_starts(const struct markdown_blocks *_Nonnull parser,
                              struct markdown_line line)
{
    if (line.indent >= 4 || line.length - line.content < 2 || line.bytes[line.content] != ':' ||
        (line.bytes[line.content + 1] != ' ' && line.bytes[line.content + 1] != '\t'))
        return false;
    if (parser->definition == MARKDOWN_DEFINITION_DESCRIPTION)
        return true;
    /* A colon line that has no term is ordinary text, and is not the term of the next one. */
    if (parser->span_count == 1 && parser->spans[0].length >= 2 &&
        parser->spans[0].bytes[0] == ':' &&
        (parser->spans[0].bytes[1] == ' ' || parser->spans[0].bytes[1] == '\t'))
        return false;
    return parser->span_count == 1 && parser->heading == 0 &&
           parser->task == MARKDOWN_TASK_KIND_NONE && !parser->paragraph_quote &&
           !parser->paragraph_item && parser->paragraph_indent == 0;
}

/* The pending paragraph is the term (or the previous description); the line's text after the
 * colon opens a description. */
static bool definition_line(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    if (parser->definition == MARKDOWN_DEFINITION_NONE)
        parser->definition = MARKDOWN_DEFINITION_TERM;
    if (!flush(parser))
        return false;
    line.content += 1;
    while (line.content < line.length &&
           (line.bytes[line.content] == ' ' || line.bytes[line.content] == '\t'))
        ++line.content;
    if (!add_span(parser, line))
        return false;
    parser->definition = MARKDOWN_DEFINITION_DESCRIPTION;
    return true;
}

static bool table_candidate(struct markdown_blocks *_Nonnull parser, struct markdown_line line,
                            struct markdown_line next)
{
    if (line.next >= parser->length ||
        markdown_containers_match(parser->containers, &next) != MARKDOWN_CONTAINER_MATCH_MATCHED)
        return false;
    return markdown_table_starts(line, next);
}

static bool table_continues(struct markdown_line line)
{
    markdown_line_list(&line);
    struct markdown_line quote = line;
    return !markdown_line_blank(line) && markdown_line_heading(line) == 0 &&
           markdown_line_fence(line) == 0 && !markdown_line_thematic(line) && line.marker == 0 &&
           !markdown_line_quote(&quote);
}

static bool accept_line(struct markdown_blocks *_Nonnull parser, struct markdown_line raw,
                        struct markdown_line next)
{
    enum markdown_paragraph_state paragraph =
        parser->span_count == 0 ? MARKDOWN_PARAGRAPH_STATE_NONE : MARKDOWN_PARAGRAPH_STATE_OPEN;
    parser->outcome = markdown_containers_accept(parser->containers, raw, next, paragraph);
    if (parser->outcome != MARKDOWN_RTF_CONVERTED)
        return false;
    if (markdown_containers_event(parser->containers) == MARKDOWN_CONTAINER_EVENT_FLUSH_REQUIRED)
    {
        if (!flush(parser))
            return false;
        parser->outcome = markdown_containers_accept(parser->containers, raw, next,
                                                     MARKDOWN_PARAGRAPH_STATE_NONE);
    }
    /* #1544: the paragraph before is recorded by now, so the items the line left are closed. */
    if (parser->map != nullptr)
        markdown_source_map_leave(parser->map, markdown_containers_items_kept(parser->containers),
                                  (size_t)(raw.bytes - parser->source));
    return parser->outcome == MARKDOWN_RTF_CONVERTED;
}

/* A blank line closes the paragraph, and a recorded link reference definition is not shown
 * (#861; it never interrupts a paragraph). True when the line is handled; *accepted is its result.
 */
static bool skipped_line(struct markdown_blocks *_Nonnull parser, struct markdown_line raw,
                         struct markdown_line line, bool *_Nonnull accepted)
{
    *accepted = true;
    if (markdown_line_blank(line))
    {
        *accepted = flush(parser);
        if (*accepted && markdown_containers_pending(parser->containers) != 0)
            record(parser, MARKDOWN_SOURCE_PARAGRAPH, line_source(raw), raw.bytes + raw.length);
        if (*accepted)
            outer_markers(parser, 0);
        return true;
    }
    return parser->span_count == 0 &&
           markdown_references_defines(parser->references, (size_t)(raw.bytes - parser->source));
}

static bool render_line(struct markdown_blocks *_Nonnull parser, struct markdown_line raw,
                        size_t *_Nonnull cursor)
{
    struct markdown_line next = markdown_line_read(parser->source, parser->length, raw.next);
    if (!accept_line(parser, raw, next))
        return false;
    struct markdown_line line = markdown_containers_line(parser->containers);
    bool accepted = true;
    if (skipped_line(parser, raw, line, &accepted))
        return accepted;
    if (indented_starts(parser, line))
        return start_indented(parser, line);
    if (definition_starts(parser, line))
        return definition_line(parser, line);
    size_t setext = markdown_line_setext(line);
    /* A description is never a setext heading: `---` under it is a rule. */
    if (parser->span_count != 0 && setext != 0 && parser->definition == MARKDOWN_DEFINITION_NONE)
    {
        parser->heading = setext;
        parser->setext_end = line.bytes + line.length;
        return flush(parser);
    }
    if (table_candidate(parser, line, next))
    {
        if (markdown_containers_match(parser->containers, &next) !=
            MARKDOWN_CONTAINER_MATCH_MATCHED)
            return false;
        *cursor = next.next;
        return start_table(parser, line, next);
    }
    return special_line(parser, line);
}

/* One line of the open code. A line of an indented code block never closes a fence: it is blank
 * or indented four columns or more. */
static bool render_fenced_line(struct markdown_blocks *_Nonnull parser, struct markdown_line line)
{
    if (fence_closes(parser, line))
    {
        bool closed = close_code(parser);
        record(parser, MARKDOWN_SOURCE_CODE_END, line_source(line), line.bytes + line.content);
        return closed;
    }
    return code_line(parser, line);
}

static bool render_next(struct markdown_blocks *_Nonnull parser, size_t *_Nonnull cursor)
{
    struct markdown_line raw = markdown_line_read(parser->source, parser->length, *cursor);
    struct markdown_line line = raw;
    *cursor = raw.next;
    parser->next = raw.next;
    if (parser->code_state != MARKDOWN_CODE_STATE_OUTSIDE)
    {
        if (markdown_containers_match(parser->containers, &line) ==
                MARKDOWN_CONTAINER_MATCH_MATCHED &&
            !indented_ends(parser, line))
            return render_fenced_line(parser, line);
        if (!close_code(parser))
            return false;
    }
    line = raw;
    if (parser->table_state != MARKDOWN_TABLE_STATE_NONE)
    {
        if (markdown_containers_match(parser->containers, &line) ==
                MARKDOWN_CONTAINER_MATCH_MATCHED &&
            table_continues(line))
            return table_body(parser, line);
        parser->table_state = MARKDOWN_TABLE_STATE_NONE;
    }
    return render_line(parser, raw, cursor);
}

/* One paragraph of a footnote: its spans, as a view of their own, after a line break when it
 * is not the first. */
static bool footnote_paragraph(struct markdown_blocks *_Nonnull parser,
                               struct markdown_span *_Nonnull parts, size_t count, bool later)
{
    if (later)
        text_buffer_append_text(parser->out, "\\line ");
    size_t base = parts[0].offset;
    for (size_t index = 0; index < count; ++index)
        parts[index].offset -= base;
    parser->outcome = markdown_inline_tokens_render(
        (struct markdown_render){parser->out, parser->media, 18, parser->references},
        (struct markdown_view){.spans = parts,
                               .count = count,
                               .length = parts[count - 1].offset + parts[count - 1].length});
    return parser->outcome == MARKDOWN_RTF_CONVERTED;
}

/* Where the paragraph starting at `start` ends: at an empty span or at the end. */
static size_t footnote_paragraph_end(const struct markdown_span *_Nonnull parts, size_t start,
                                     size_t count)
{
    while (start < count && parts[start].length != 0)
        ++start;
    return start;
}

/* #963: the footnote's paragraphs, parted by a line break. An empty span is the blank line
 * between two paragraphs (or a definition with no text). */
static bool footnote_paragraphs(struct markdown_blocks *_Nonnull parser,
                                struct markdown_span *_Nonnull parts, size_t count)
{
    bool later = false;
    for (size_t start = 0, end = 0; start < count; start = end + 1)
    {
        end = footnote_paragraph_end(parts, start, count);
        if (end == start)
            continue;
        if (!footnote_paragraph(parser, parts + start, end - start, later))
            return false;
        later = true;
    }
    return true;
}

/* #1008: a footnote's definition, from its first text to the end of its last line. */
static struct markdown_span footnote_source(const struct markdown_span *_Nonnull parts,
                                            size_t count)
{
    return (struct markdown_span){
        .bytes = parts[0].bytes,
        .length = (size_t)(parts[count - 1].bytes + parts[count - 1].length - parts[0].bytes)};
}

/* #869 / ADR0103: one footnote line, `n. text`, a size smaller than the body; its text goes
 * through the same inline rendering (which may number further footnotes it refers to). */
static bool footnote_line(struct markdown_blocks *_Nonnull parser, size_t rank)
{
    struct markdown_references *_Nonnull references = parser->references;
    size_t index = markdown_references_numbered_at(references, rank);
    /* #878: the first line's text and the lines it continues on, joined like a paragraph. */
    struct markdown_span parts[markdown_references_continuation_limit + 1];
    size_t count = markdown_references_footnote_text(references, index, parts);
    record(parser, MARKDOWN_SOURCE_FOOTNOTE, footnote_source(parts, count), parts[0].bytes);
    /* #945: the footnote's number is a link back to the first place that referred to it. */
    text_buffer_append_text(
        parser->out, "\\pard\\sa40\\sl240\\slmult1\\cf3\\fs18 {\\field{\\*\\fldinst{HYPERLINK \"");
    footnote_target_append(parser->out, true, rank + 1);
    text_buffer_append_text(parser->out, "\"}}{\\fldrslt{\\cf4\\ul0 ");
    rtf_text_number(parser->out, rank + 1);
    text_buffer_append_text(parser->out, ".}}} ");
    bool rendered = footnote_paragraphs(parser, parts, count);
    text_buffer_append_text(parser->out, "\\fs22\\cf1\\par\n");
    return rendered;
}

/* The note's referred footnotes, after a thin rule, in the order they were first referred to. */
static bool footnotes(struct markdown_blocks *_Nonnull parser)
{
    if (markdown_references_numbered(parser->references) == 0)
        return true;
    static const char gap[] = "{\\pard\\sb0\\sa0\\sl-240\\slmult0\\fs2\\highlight0\\par}\n";
    struct markdown_span parts[markdown_references_continuation_limit + 1];
    size_t count = markdown_references_footnote_text(
        parser->references, markdown_references_numbered_at(parser->references, 0), parts);
    record(parser, MARKDOWN_SOURCE_SEPARATOR, footnote_source(parts, count), parts[0].bytes);
    text_buffer_append_text(parser->out, gap);
    text_buffer_append_text(parser->out,
                            "{\\pard\\sb0\\sa0\\sl-20\\slmult0\\fs2\\highlight3\\par}\n");
    text_buffer_append_text(parser->out, gap);
    bool accepted = true;
    for (size_t rank = 0; accepted && rank < markdown_references_numbered(parser->references);
         ++rank)
        accepted = footnote_line(parser, rank);
    return accepted;
}

static void markdown_blocks_destroy(struct markdown_blocks *_Nonnull parser)
{
    code_syntax_destroy(parser->syntax);
    markdown_references_destroy(parser->references);
    free(parser->spans);
    markdown_containers_destroy(parser->containers);
}

/* What is still open at the end: a fence, a paragraph, then the footnotes. */
static bool finish_document(struct markdown_blocks *_Nonnull parser, bool accepted)
{
    if (parser->code_state != MARKDOWN_CODE_STATE_OUTSIDE)
        accepted = close_code(parser) && accepted;
    return accepted && flush(parser) && footnotes(parser);
}

enum markdown_rtf_outcome markdown_blocks_render(struct markdown_render render,
                                                 const struct note_text *_Nonnull text,
                                                 struct markdown_blocks_options options)
{
    size_t length = note_text_length(text);
    struct markdown_blocks parser = {.out = render.text,
                                     .media = render.media,
                                     .source = note_text_bytes(text),
                                     .length = length,
                                     .language = options.language,
                                     .contrast = options.contrast,
                                     .outcome = MARKDOWN_RTF_CONVERTED,
                                     .code_end = code_end_none,
                                     .item = markdown_source_none,
                                     .lines = 1,
                                     .map = options.map};
    parser.tasks = note_metadata_tasks(note_text_metadata(text)) == NOTE_TASKS_MARK_ON;
    parser.outcome = markdown_containers_create(&parser.containers);
    if (parser.outcome == MARKDOWN_RTF_CONVERTED)
        parser.outcome = markdown_references_create(text, &parser.references);
    if (parser.outcome != MARKDOWN_RTF_CONVERTED)
    {
        markdown_blocks_destroy(&parser);
        return parser.outcome;
    }
    size_t cursor = note_metadata_body(note_text_metadata(text));
    bool accepted = true;
    while (cursor < length && accepted)
        accepted = render_next(&parser, &cursor);
    accepted = finish_document(&parser, accepted);
    markdown_blocks_destroy(&parser);
    bool failed = !accepted || parser.map_failed;
    return failed && parser.outcome == MARKDOWN_RTF_CONVERTED ? MARKDOWN_RTF_OUT_OF_MEMORY
                                                              : parser.outcome;
}
