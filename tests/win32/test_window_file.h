/* #894: the real-window tests keep the per-machine window file (ADR0108) in memory, so running
 * them never writes `nenefolio-window.json` beside an executable a person uses. */
#ifndef NENEFOLIO_TEST_WINDOW_FILE_H
#define NENEFOLIO_TEST_WINDOW_FILE_H
#include "storage_port.h"
/* Replaces the port's window file with one held in memory. It starts as "open at the initial
 * place, nothing recorded", so every test window opens the same way unless a test records one. */
void test_window_file_attach(struct storage_port *_Nonnull port);
/* #1530: puts the task counts file (empty text: no file) and counts the writes from now. */
[[nodiscard]] bool test_window_file_set_task_counts(const char *_Nonnull text);
/* The task counts file's text now, and how many writes since it was put. */
[[nodiscard]] const char *_Nonnull test_window_file_task_counts(size_t *_Nonnull stores);
#endif
