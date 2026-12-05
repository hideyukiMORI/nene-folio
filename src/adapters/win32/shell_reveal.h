/* #1381 / ADR0125: エクスプローラーで、ファイルを選んだ状態でその場所を開く・フォルダーを開く。
 * シェルを呼ぶので adapters に置く（ARC-003）。道の組み立てと有無の確かめは呼ぶ側（永続化）。 */
#ifndef NENEFOLIO_SHELL_REVEAL_H
#define NENEFOLIO_SHELL_REVEAL_H
#include "reveal_outcome.h"
#include <wchar.h>
/* path（終端付き・在るファイル）の親フォルダーを開いて、そのファイルを選ぶ。 */
[[nodiscard]] enum reveal_outcome shell_reveal_select(const wchar_t *_Nonnull path);
/* path（終端付き・在るフォルダー）をエクスプローラーで開く。 */
[[nodiscard]] enum reveal_outcome shell_reveal_open(const wchar_t *_Nonnull path);
#endif
