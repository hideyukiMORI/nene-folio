#ifndef NENEFOLIO_STORAGE_NATIVE_PATH_H
#define NENEFOLIO_STORAGE_NATIVE_PATH_H
#include "storage_outcome.h"
#include <stddef.h>
struct storage_path;
/* 既存persistenceのUTF-16容量を共有する。終端と長いパスprefixを含む。 */
constexpr size_t storage_native_capacity = 1024;
[[nodiscard]] bool storage_native_path_fill(const struct storage_path *_Nonnull path,
                                            wchar_t *_Nonnull out, size_t *_Nonnull length);
/* 長いパスの前置き（\\?\ と \\?\UNC\）を外した普通の道を out（storage_native_capacity 単位）へ。
 * 前置きの無い道はそのまま写す。入らなければ false。前置きを受けない OS の関数（シェルの道の項目
 * など・#1381）へ渡すときの、ただ1つの外し方。 */
[[nodiscard]] bool storage_native_path_regular(const wchar_t *_Nonnull units,
                                               wchar_t *_Nonnull out);
[[nodiscard]] enum storage_outcome
storage_native_path_from_units(const wchar_t *_Nonnull units,
                               struct storage_path *_Nullable *_Nonnull out);
#endif
