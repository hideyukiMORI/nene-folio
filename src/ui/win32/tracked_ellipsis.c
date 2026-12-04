#include "tracked_ellipsis.h"

#include <string.h>

static const char16_t tracked_ellipsis_dots[] = u"...";
constexpr int tracked_ellipsis_dot_count = 3;

/* 先頭から width - "..." の幅に入る単位数。GetTextExtent* は字間を数える。 */
static int tracked_ellipsis_prefix(HDC _Nonnull device, const char16_t *_Nonnull units, int count,
                                   int width)
{
    SIZE tail = {0};
    SIZE used = {0};
    int fit = 0;
    if (GetTextExtentPoint32W(device, tracked_ellipsis_dots, tracked_ellipsis_dot_count, &tail) &&
        tail.cx < width)
        (void)GetTextExtentExPointW(device, units, count, width - tail.cx, &fit, nullptr, &used);
    return fit;
}

int tracked_ellipsis_fit(HDC _Nonnull device, char16_t *_Nonnull units, int count, int width)
{
    SIZE whole = {0};
    if (count <= tracked_ellipsis_dot_count ||
        !GetTextExtentPoint32W(device, units, count, &whole) || whole.cx <= width)
        return count;
    int fit = tracked_ellipsis_prefix(device, units, count, width);
    /* 書くのは count の中だけ。入る分が末尾の 3 単位に掛かるなら、そこを "..." にする。 */
    fit = fit < count - tracked_ellipsis_dot_count ? fit : count - tracked_ellipsis_dot_count;
    if (fit > 0 && units[fit - 1] >= 0xD800 && units[fit - 1] <= 0xDBFF)
        fit -= 1; /* サロゲートの組を割らない */
    memcpy(units + fit, tracked_ellipsis_dots,
           (size_t)tracked_ellipsis_dot_count * sizeof tracked_ellipsis_dots[0]);
    return fit + tracked_ellipsis_dot_count;
}
