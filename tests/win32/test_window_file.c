#include "test_window_file.h"
#include "json_writer.h"
#include "open_request.h"
#include "window_placement.h"
#include <string.h>

static struct window_placement held;
static bool attached;
/* #1442: the last-note file, as the text the real adapter would write (empty: no file). */
static char last_note[1024];
static size_t last_note_length;

static void read_window(struct storage_adapter *_Nonnull adapter,
                        struct window_placement *_Nonnull out)
{
    (void)adapter;
    *out = held;
}

static enum storage_outcome store_window(struct storage_adapter *_Nonnull adapter,
                                         const struct window_placement *_Nonnull window)
{
    (void)adapter;
    held = *window;
    return STORAGE_READY;
}

static void read_last_note(struct storage_adapter *_Nonnull adapter,
                           struct open_request *_Nullable *_Nonnull out)
{
    (void)adapter;
    struct open_request *_Nullable read = nullptr;
    if (last_note_length != 0 &&
        open_request_create_json(last_note, last_note_length, &read) == OPEN_REQUEST_ACCEPTED)
        *out = read;
}

static enum storage_outcome store_last_note(struct storage_adapter *_Nonnull adapter,
                                            const char *_Nonnull category,
                                            const char *_Nonnull note)
{
    (void)adapter;
    struct json_writer *_Nullable writer = nullptr;
    if (json_writer_create(&writer) != JSON_WRITER_ACCEPTED)
        return STORAGE_OUT_OF_MEMORY;
    open_request_write_json(category, note, writer);
    enum storage_outcome result = STORAGE_OUT_OF_MEMORY;
    if (json_writer_finish(writer) == JSON_WRITER_ACCEPTED &&
        json_writer_length(writer) < sizeof last_note)
    {
        last_note_length = json_writer_length(writer);
        memcpy(last_note, json_writer_text(writer), last_note_length);
        result = STORAGE_READY;
    }
    json_writer_destroy(writer);
    return result;
}

static enum storage_outcome clear_last_note(struct storage_adapter *_Nonnull adapter)
{
    (void)adapter;
    last_note_length = 0;
    return STORAGE_READY;
}

void test_window_file_attach(struct storage_port *_Nonnull port)
{
    if (!attached)
    {
        held = window_placement_default();
        held.restore = false;
        attached = true;
    }
    port->read_window = read_window;
    port->store_window = store_window;
    port->read_last_note = read_last_note;
    port->store_last_note = store_last_note;
    port->clear_last_note = clear_last_note;
}
