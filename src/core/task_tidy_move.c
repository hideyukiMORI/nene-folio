#include "task_tidy_move.h"
#include "note_identity.h"
#include "note_text.h"
#include "task_shelf.h"
#include "task_tidy.h"
#include <stdlib.h>

/* Every pointer is set once the move is made; absent only while it is being made. */
struct task_tidy_move
{
    struct note_identity *_Nullable note;
    struct note_identity *_Nullable archive;
    struct note_text *_Nullable note_before;
    struct note_text *_Nullable note_after;
    struct note_text *_Nullable archive_before;
    struct note_text *_Nullable archive_after;
    bool makes;
};

static bool named(struct task_tidy_move *_Nonnull move,
                  const struct task_tidy_request *_Nonnull request)
{
    return note_identity_create(request->category, request->note, &move->note) ==
               NOTE_IDENTITY_READY &&
           note_identity_create(request->category, request->archive, &move->archive) ==
               NOTE_IDENTITY_READY;
}

static enum task_tidy_outcome shelf_before(const struct task_tidy_request *_Nonnull request,
                                           struct note_text *_Nullable *_Nonnull out)
{
    if (request->shelf == nullptr)
        return task_shelf_empty(note_text_line_ending(task_tidy_text(request->tidy)), out);
    return note_text_copy(request->shelf, out) == NOTE_TEXT_ACCEPTED ? TASK_TIDY_READY
                                                                     : TASK_TIDY_OUT_OF_MEMORY;
}

static enum task_tidy_outcome fill(struct task_tidy_move *_Nonnull move,
                                   const struct task_tidy_request *_Nonnull request)
{
    move->makes = request->shelf == nullptr;
    if (!named(move, request) ||
        note_text_copy(task_tidy_text(request->tidy), &move->note_before) != NOTE_TEXT_ACCEPTED)
        return TASK_TIDY_OUT_OF_MEMORY;
    enum task_tidy_outcome outcome = task_tidy_rest(request->tidy, &move->note_after);
    if (outcome == TASK_TIDY_READY)
        outcome = shelf_before(request, &move->archive_before);
    if (outcome == TASK_TIDY_READY && move->archive_before != nullptr)
        outcome = task_shelf_add(move->archive_before, request->tidy, request->today,
                                 &move->archive_after);
    return outcome;
}

enum task_tidy_outcome task_tidy_move_create(const struct task_tidy_request *_Nonnull request,
                                             struct task_tidy_move *_Nullable *_Nonnull out)
{
    struct task_tidy_move *_Nullable move = calloc(1, sizeof *move);
    if (move == nullptr)
        return TASK_TIDY_OUT_OF_MEMORY;
    enum task_tidy_outcome outcome = fill(move, request);
    if (outcome != TASK_TIDY_READY)
    {
        task_tidy_move_destroy(move);
        return outcome;
    }
    *out = move;
    return TASK_TIDY_READY;
}

const char *_Nonnull task_tidy_move_category(const struct task_tidy_move *_Nonnull move)
{
    return note_identity_category(move->note);
}

const char *_Nonnull task_tidy_move_note(const struct task_tidy_move *_Nonnull move)
{
    return note_identity_note(move->note);
}

const char *_Nonnull task_tidy_move_archive(const struct task_tidy_move *_Nonnull move)
{
    return note_identity_note(move->archive);
}

bool task_tidy_move_makes(const struct task_tidy_move *_Nonnull move)
{
    return move->makes;
}

const struct note_text *_Nonnull task_tidy_move_note_before(
    const struct task_tidy_move *_Nonnull move)
{
    return move->note_before;
}

const struct note_text *_Nonnull task_tidy_move_note_after(
    const struct task_tidy_move *_Nonnull move)
{
    return move->note_after;
}

const struct note_text *_Nonnull task_tidy_move_archive_before(
    const struct task_tidy_move *_Nonnull move)
{
    return move->archive_before;
}

const struct note_text *_Nonnull task_tidy_move_archive_after(
    const struct task_tidy_move *_Nonnull move)
{
    return move->archive_after;
}

void task_tidy_move_destroy(struct task_tidy_move *_Nullable move)
{
    if (move == nullptr)
        return;
    note_identity_destroy(move->note);
    note_identity_destroy(move->archive);
    note_text_destroy(move->note_before);
    note_text_destroy(move->note_after);
    note_text_destroy(move->archive_before);
    note_text_destroy(move->archive_after);
    free(move);
}
