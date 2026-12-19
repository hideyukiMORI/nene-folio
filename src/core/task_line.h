#ifndef NENEFOLIO_TASK_LINE_H
#define NENEFOLIO_TASK_LINE_H
#include "note_byte_span.h"
#include "task_date.h"
#include "task_line_outcome.h"
#include "task_state.h"
#include "text_buffer.h"
/* #1521 / ADR0137 decision 2: what the first line of one task item says, as byte offsets into the
 * note's immutable source (the same offsets as note_text_bytes). Like markdown_source_entry it is a
 * plain value read from one source; it is only meaningful with that source. */
struct task_line
{
    enum task_state state;
    size_t mark;                     /* the byte between `[` and `]` */
    struct note_byte_span text;      /* after `[ ] ` to the end of the line, its newline excluded */
    struct task_date date;           /* the first word that reads as a date; NONE without one */
    struct note_byte_span date_word; /* that `@…` word; empty at text.end without one */
    struct task_date done;           /* DAY from the first `@done(YYYY-MM-DD)`, or NONE */
    struct note_byte_span done_word; /* that word; empty at text.end without one */
    size_t item_end;                 /* where the item read for this line ends */
};
/* `item` is a paragraph that opens a list item (markdown_source_entry.item to its end): from where
 * the item's text starts to the end of its last line. Only the first line is read for the mark,
 * the date and the completion day; the rest is looked at only to see where an inline code span
 * opened on the first line ends. Words are separated by a space, a tab, U+3000 or the line's ends;
 * a word inside inline code or an autolink, or after a backslash, is never read. The code and the
 * autolinks are the ones the reading view draws (markdown_inline_tokens_verbatim, #1517). On any
 * result but FOUND out is unchanged. */
[[nodiscard]] enum task_line_outcome task_line_read(const char *_Nonnull source,
                                                    struct note_byte_span item,
                                                    struct task_line *_Nonnull out);
/* #1517 review: appends the first line's text from line->text.start with every `@done(…)` word
 * taken out, each with one blank next to it, up to where the last one taken out ended (*end); a
 * `@done(…)` inside code or an autolink stays. Only OUT_OF_MEMORY (out unchanged) or FOUND.
 * `line` was read from the same source. */
[[nodiscard]] enum task_line_outcome task_line_strip_done(const char *_Nonnull source,
                                                          const struct task_line *_Nonnull line,
                                                          struct text_buffer *_Nonnull patch,
                                                          size_t *_Nonnull end);
#endif
