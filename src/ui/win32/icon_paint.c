#include "icon_paint.h"

#include "gdiplus_flat.h"

#include <stddef.h>
#include <windows.h>

enum icon_paint_outcome icon_paint_start(ULONG_PTR *_Nonnull token)
{
    struct gdiplus_startup_input startup = {.version = gdiplus_version_1,
                                            .debug_event_callback = nullptr,
                                            .suppress_background_thread = FALSE,
                                            .suppress_external_codecs = FALSE};
    if (GdiplusStartup(token, &startup, nullptr) != gdiplus_ok)
    {
        *token = 0;
        return ICON_PAINT_UNAVAILABLE;
    }
    return ICON_PAINT_STARTED;
}

void icon_paint_stop(ULONG_PTR token)
{
    if (token != 0)
        GdiplusShutdown(token);
}

/* 形は画面案 C（Issue #88 で hide が選んだ「面で塗る・角丸の板」）の SVG を 24 の viewBox の
 * まま写したもの。相対座標は実行時ではなくここで絶対へ畳んである（ADR 0033 の決定 3）。
 * 画面案の値は 1 つも変えていない（歯車の外周が中心から +0.05 / +0.10 単位ずれているのも
 * 画面案そのものの性質）。突き合わせは out/design/2026-09-23/icon-ui-probe/geometry.py。 */
constexpr float icon_view_box = 24.0f;

/* 新規ノート（ADR0059）。紙の輪郭と右下の追加記号を別の閉じた面にする。 */
static const struct
{
    float x;
    float y;
} new_note_points[] = {
    {4.0f, 2.0f},   {14.0f, 2.0f},  {19.0f, 7.0f}, {19.0f, 11.0f}, {17.0f, 11.0f},
    {17.0f, 8.0f},  {13.0f, 8.0f},  {13.0f, 4.0f}, {6.0f, 4.0f},   {6.0f, 20.0f},
    {11.0f, 20.0f}, {11.0f, 22.0f}, {4.0f, 22.0f},
};
static const struct
{
    float x;
    float y;
} new_note_plus_points[] = {
    {16.0f, 12.0f}, {18.0f, 12.0f}, {18.0f, 16.0f}, {22.0f, 16.0f}, {22.0f, 18.0f}, {18.0f, 18.0f},
    {18.0f, 22.0f}, {16.0f, 22.0f}, {16.0f, 18.0f}, {12.0f, 18.0f}, {12.0f, 16.0f}, {16.0f, 16.0f},
};

/* 荷札（#1316）。ノートの上部の荷札と同じ向き（左が尖る）。穴は Alternate で抜く。 */
static const struct
{
    float x;
    float y;
} tag_label_points[] = {
    {9.0f, 5.0f}, {22.0f, 5.0f}, {22.0f, 19.0f}, {9.0f, 19.0f}, {2.0f, 12.0f},
};
constexpr float tag_label_hole_left = 7.0f;
constexpr float tag_label_hole_top = 10.0f;
constexpr float tag_label_hole_size = 4.0f;

/* # の 4 本の棒（#1316。左の欄の札の「# 名前」と同じ印）。重なりは Winding で塗りつぶす。 */
static const struct
{
    float x;
    float y;
} tag_hash_points[4][4] = {
    {{9.5f, 3.0f}, {11.5f, 3.0f}, {9.5f, 21.0f}, {7.5f, 21.0f}},
    {{15.5f, 3.0f}, {17.5f, 3.0f}, {15.5f, 21.0f}, {13.5f, 21.0f}},
    {{4.0f, 8.0f}, {21.0f, 8.0f}, {21.0f, 10.0f}, {4.0f, 10.0f}},
    {{3.0f, 14.0f}, {20.0f, 14.0f}, {20.0f, 16.0f}, {3.0f, 16.0f}},
};

/* 写しの規則 (1): <path> の M/L/l は絶対座標の点列にして、続く 2 点ごとに線を足し、
 * z は図形を閉じる（最後の点から最初の点への線は GDI+ が引く）。
 * 閉じる: M8.1 6.7L12 10.6l3.9-3.9 1.4 1.4-3.9 3.9 3.9 3.9-1.4 1.4-3.9-3.9-3.9 3.9-1.4-1.4
 *         3.9-3.9-3.9-3.9z（12 点）。腕の太さは 1.4 * sqrt(2) = 1.98 単位（決定 7）。 */
static const struct
{
    float x;
    float y;
} close_points[] = {
    {8.1f, 6.7f},   {12.0f, 10.6f}, {15.9f, 6.7f}, {17.3f, 8.1f}, {13.4f, 12.0f}, {17.3f, 15.9f},
    {15.9f, 17.3f}, {12.0f, 13.4f}, {8.1f, 17.3f}, {6.7f, 15.9f}, {10.6f, 12.0f}, {6.7f, 8.1f},
};

/* 歯車の外周（32 点）。fill-rule="evenodd" なので穴は FillMode Alternate で抜く。 */
static const struct
{
    float x;
    float y;
} settings_points[] = {
    {10.6f, 3.0f},  {13.4f, 3.0f},  {13.9f, 5.2f},  {15.5f, 5.9f},  {17.4f, 4.7f},  {19.4f, 6.7f},
    {18.2f, 8.6f},  {18.9f, 10.2f}, {21.1f, 10.7f}, {21.1f, 13.5f}, {18.9f, 14.0f}, {18.2f, 15.6f},
    {19.4f, 17.5f}, {17.4f, 19.5f}, {15.5f, 18.3f}, {13.9f, 19.0f}, {13.4f, 21.2f}, {10.6f, 21.2f},
    {10.1f, 19.0f}, {8.5f, 18.3f},  {6.6f, 19.5f},  {4.6f, 17.5f},  {5.8f, 15.6f},  {5.1f, 14.0f},
    {3.0f, 13.4f},  {3.0f, 10.6f},  {5.2f, 10.1f},  {5.9f, 8.5f},   {4.7f, 6.6f},   {6.7f, 4.6f},
    {8.6f, 5.8f},   {10.2f, 5.1f},
};

/* 写しの規則 (3): 歯車の穴 M12 9a3 3 0 100 6a3 3 0 000-6z は中心 (12,12)・半径 3 の円。 */
constexpr float settings_hole_origin = 9.0f;
constexpr float settings_hole_size = 6.0f;

/* 警告の印（ADR 0035 の補正 13）。外周の三角・縦棒の穴・点の穴の 3 図形を同じパスに入れ、
 * 歯車と同じく Alternate で穴を抜く（穴には箱の地が透ける）。値は補正 13 の目安のまま。 */
static const struct
{
    float x;
    float y;
} warning_points[] = {
    {12.0f, 2.5f},
    {22.5f, 20.5f},
    {1.5f, 20.5f},
};

/* 「!」の縦棒の穴 x 10.9〜13.1 / y 8〜14.5 を時計回りの 4 点で持つ。 */
static const struct
{
    float x;
    float y;
} warning_stem_points[] = {
    {10.9f, 8.0f},
    {13.1f, 8.0f},
    {13.1f, 14.5f},
    {10.9f, 14.5f},
};

/* 「!」の点の穴は中心 (12, 17.6)・半径 1.35 の円。 */
constexpr float warning_dot_left = 12.0f - 1.35f;
constexpr float warning_dot_top = 17.6f - 1.35f;
constexpr float warning_dot_size = 2.0f * 1.35f;

/* ADR0060 の決定 6 の 3 つの絵。既存の語彙（面で塗る・太さ 2・直角か 45°・曲線は円だけ・
 * evenodd）に揃え、字形は使わない（CNF-010）。点は x, y の対で並べ、多角形を 1 つずつ閉じる。 */
/* 保存: 外形 3〜21 の正方形の右上を 45° で面取りし、上のシャッターと下のラベルを穴で抜く。 */
static const float save_outline[] = {3.0f, 3.0f,  17.0f, 3.0f, 21.0f,
                                     7.0f, 21.0f, 21.0f, 3.0f, 21.0f};
static const float save_shutter[] = {7.0f, 5.0f, 15.0f, 5.0f, 15.0f, 9.0f, 7.0f, 9.0f};
static const float save_label[] = {7.0f, 13.0f, 17.0f, 13.0f, 17.0f, 19.0f, 7.0f, 19.0f};
/* 検索: 中心 (10,10)・外半径 7・内半径 5 の輪と、右下へ (20.5,20.5) まで伸びる幅 1.98 の 45° の柄。
 * 柄の根元の角を外周の円の上に置き（軸方向 6.93）、輪との重なりを残さない。先は直角で切る。 */
static const float search_handle[] = {14.2f, 15.6f, 15.6f, 14.2f, 21.2f, 19.8f, 19.8f, 21.2f};
constexpr float search_ring_outer = 3.0f;
constexpr float search_ring_outer_size = 14.0f;
constexpr float search_ring_inner = 5.0f;
constexpr float search_ring_inner_size = 10.0f;
/* ヘルプ: 中心 (12,12)・外半径 10・内半径 8 の輪の中に、上の横棒→右の縦棒→45° で中央へ→短い軸の
 * 太さ 2 の 1 本の面と、下の 2×2 の点。 */
static const float help_mark[] = {9.0f,    7.0f,    15.0f, 7.0f,  15.0f, 10.914f, 13.0f,
                                  12.914f, 13.0f,   15.0f, 11.0f, 15.0f, 11.0f,   12.086f,
                                  13.0f,   10.086f, 13.0f, 9.0f,  9.0f,  9.0f};
static const float help_dot[] = {11.0f, 16.5f, 13.0f, 16.5f, 13.0f, 18.5f, 11.0f, 18.5f};
constexpr float help_ring_outer = 2.0f;
constexpr float help_ring_outer_size = 20.0f;
constexpr float help_ring_inner = 4.0f;
constexpr float help_ring_inner_size = 16.0f;

/* 写しの規則 (2): <rect x y width height rx> の表。引数を 4 つに収めるため（C-012）、
 * 写しは 1 本の関数に保って添字で選ぶ。 */
constexpr size_t round_rect_fold_bar = 0;
constexpr size_t round_rect_fold_stem = 1;
constexpr size_t round_rect_selection = 2;
static const struct
{
    float x;
    float y;
    float width;
    float height;
    float radius;
} round_rects[] = {
    /* ＋ の横棒 <rect x="6" y="11" width="12" height="2" rx="1"/>。いまは ICON_PAINT_ADD だけが
     * 使う（折畳の印は三角になった・ADR0122）。高さ 2 単位なので箱が 20px 未満だと塗りが
     * 灰色になる。 */
    [round_rect_fold_bar] = {6.0f, 11.0f, 12.0f, 2.0f, 1.0f},
    /* + の縦棒 <rect x="11" y="6" width="2" height="12" rx="1"/>。横棒と重ねるので Winding。 */
    [round_rect_fold_stem] = {11.0f, 6.0f, 2.0f, 12.0f, 1.0f},
    /* 選択の印 <rect x="8" y="8" width="8" height="8" rx="2"/>。ink は箱の左端から 8 単位。 */
    [round_rect_selection] = {8.0f, 8.0f, 8.0f, 8.0f, 2.0f},
};

/* 角丸の 1 つの角ぶんの四分円。左上 180 度 -> 右上 270 度 -> 右下 0 度 -> 左下 90 度の順に
 * 90 度ずつ足すと、弧と弧のあいだの直線は GDI+ が継ぐ。 */
constexpr float quarter_turn = 90.0f;

/* 最初の失敗を覚える。描くのをやめる判断は 1 か所だけで行う。 */
static int first_failure(int status, int step)
{
    return status != gdiplus_ok ? status : step;
}

static int add_new_note_path(struct GpPath *_Nonnull path)
{
    int status = gdiplus_ok;
    for (size_t index = 0; index + 1 < sizeof new_note_points / sizeof new_note_points[0]; ++index)
    {
        status = first_failure(
            status, GdipAddPathLine(path, new_note_points[index].x, new_note_points[index].y,
                                    new_note_points[index + 1].x, new_note_points[index + 1].y));
    }
    status = first_failure(status, GdipClosePathFigure(path));
    for (size_t index = 0; index + 1 < sizeof new_note_plus_points / sizeof new_note_plus_points[0];
         ++index)
    {
        status = first_failure(status, GdipAddPathLine(path, new_note_plus_points[index].x,
                                                       new_note_plus_points[index].y,
                                                       new_note_plus_points[index + 1].x,
                                                       new_note_plus_points[index + 1].y));
    }
    return first_failure(status, GdipClosePathFigure(path));
}

static int add_tag_label_path(struct GpPath *_Nonnull path)
{
    constexpr size_t count = sizeof tag_label_points / sizeof tag_label_points[0];
    int status = gdiplus_ok;
    for (size_t index = 0; index + 1 < count; ++index)
    {
        status = first_failure(
            status, GdipAddPathLine(path, tag_label_points[index].x, tag_label_points[index].y,
                                    tag_label_points[index + 1].x, tag_label_points[index + 1].y));
    }
    status = first_failure(status, GdipClosePathFigure(path));
    return first_failure(status, GdipAddPathEllipse(path, tag_label_hole_left, tag_label_hole_top,
                                                    tag_label_hole_size, tag_label_hole_size));
}

static int add_tag_hash_path(struct GpPath *_Nonnull path)
{
    int status = gdiplus_ok;
    for (size_t bar = 0; bar < sizeof tag_hash_points / sizeof tag_hash_points[0]; ++bar)
    {
        for (size_t index = 0; index + 1 < 4; ++index)
        {
            status = first_failure(status, GdipAddPathLine(path, tag_hash_points[bar][index].x,
                                                           tag_hash_points[bar][index].y,
                                                           tag_hash_points[bar][index + 1].x,
                                                           tag_hash_points[bar][index + 1].y));
        }
        status = first_failure(status, GdipClosePathFigure(path));
    }
    return status;
}

/* 点の表を線でつないで閉じる。表は 2 つとも絶対座標なので畳み直さない。 */
static int add_close_path(struct GpPath *_Nonnull path)
{
    constexpr size_t count = sizeof close_points / sizeof close_points[0];
    int status = gdiplus_ok;
    for (size_t index = 0; index + 1 < count; ++index)
    {
        status = first_failure(
            status, GdipAddPathLine(path, close_points[index].x, close_points[index].y,
                                    close_points[index + 1].x, close_points[index + 1].y));
    }
    return first_failure(status, GdipClosePathFigure(path));
}

/* 歯車は外周の 32 点と、中心の円の穴の 2 図形。穴は Alternate で抜ける。 */
static int add_settings_path(struct GpPath *_Nonnull path)
{
    constexpr size_t count = sizeof settings_points / sizeof settings_points[0];
    int status = gdiplus_ok;
    for (size_t index = 0; index + 1 < count; ++index)
    {
        status = first_failure(
            status, GdipAddPathLine(path, settings_points[index].x, settings_points[index].y,
                                    settings_points[index + 1].x, settings_points[index + 1].y));
    }
    status = first_failure(status, GdipClosePathFigure(path));
    return first_failure(status,
                         GdipAddPathEllipse(path, settings_hole_origin, settings_hole_origin,
                                            settings_hole_size, settings_hole_size));
}

/* 警告の印は外周の三角・縦棒の穴・点の穴の 3 図形。穴は Alternate で抜ける。 */
static int add_warning_path(struct GpPath *_Nonnull path)
{
    constexpr size_t outline = sizeof warning_points / sizeof warning_points[0];
    constexpr size_t stem = sizeof warning_stem_points / sizeof warning_stem_points[0];
    int status = gdiplus_ok;
    for (size_t index = 0; index + 1 < outline; ++index)
    {
        status = first_failure(
            status, GdipAddPathLine(path, warning_points[index].x, warning_points[index].y,
                                    warning_points[index + 1].x, warning_points[index + 1].y));
    }
    status = first_failure(status, GdipClosePathFigure(path));
    for (size_t index = 0; index + 1 < stem; ++index)
    {
        status = first_failure(status, GdipAddPathLine(path, warning_stem_points[index].x,
                                                       warning_stem_points[index].y,
                                                       warning_stem_points[index + 1].x,
                                                       warning_stem_points[index + 1].y));
    }
    status = first_failure(status, GdipClosePathFigure(path));
    return first_failure(status, GdipAddPathEllipse(path, warning_dot_left, warning_dot_top,
                                                    warning_dot_size, warning_dot_size));
}

/* 写しの規則 (2)。h == 2rx の板では縦の直線の長さが 0 になり、両端が半円の板になる。 */
static int add_round_rect(struct GpPath *_Nonnull path, size_t which)
{
    float diameter = round_rects[which].radius * 2.0f;
    float left = round_rects[which].x;
    float top = round_rects[which].y;
    float right = left + round_rects[which].width - diameter;
    float bottom = top + round_rects[which].height - diameter;
    const struct
    {
        float x;
        float y;
        float start;
    } corners[] = {
        {left, top, 180.0f}, {right, top, 270.0f}, {right, bottom, 0.0f}, {left, bottom, 90.0f}};
    int status = gdiplus_ok;
    for (size_t index = 0; index < sizeof corners / sizeof corners[0]; ++index)
    {
        status =
            first_failure(status, GdipAddPathArc(path, corners[index].x, corners[index].y, diameter,
                                                 diameter, corners[index].start, quarter_turn));
    }
    return first_failure(status, GdipClosePathFigure(path));
}

/* + は横棒と縦棒の 2 枚。SVG の既定の nonzero と同じく Winding で重なりを埋める。 */
static int add_plus_path(struct GpPath *_Nonnull path)
{
    int status = add_round_rect(path, round_rect_fold_bar);
    return first_failure(status, add_round_rect(path, round_rect_fold_stem));
}

/* x, y の対の表を 1 つの閉じた多角形にする。count は float の数。 */
static int add_polygon(struct GpPath *_Nonnull path, const float *_Nonnull points, size_t count)
{
    int status = gdiplus_ok;
    for (size_t index = 0; index + 3 < count; index += 2)
    {
        status = first_failure(status, GdipAddPathLine(path, points[index], points[index + 1],
                                                       points[index + 2], points[index + 3]));
    }
    return first_failure(status, GdipClosePathFigure(path));
}

/* カテゴリ行の左の畳む印（#1199・ADR0122）。開いているときは下向き、畳んでいるときは右向きの
 * 三角。画面案の SVG の写しではなく、ここで決めた形。右向きは、下向きを (12, 12) のまわりに
 * 90°回したもの。 */
static const float fold_open[] = {6.0f, 9.0f, 18.0f, 9.0f, 12.0f, 16.0f};
static const float fold_closed[] = {9.0f, 6.0f, 16.0f, 12.0f, 9.0f, 18.0f};
/* しおり（#1426）。模式図の 10×14 の形（上の 2 つの角・下の 2 つの角・その間の切れ込み）を 1.2
 * 倍して、 升目の中央に置いたもの。 */
static const float bookmark_ribbon[] = {6.0f,  3.6f,  18.0f, 3.6f, 18.0f,
                                        20.4f, 12.0f, 15.6f, 6.0f, 20.4f};

/* アーカイブの箱（#1545）。模式図の 13×12 の線画（ふた・胴・取っ手の線）を、升目の中央に
 * 幅 20 で置き、線幅 1.8 の面へ畳んだ。ふたと胴は外周と内周で、内周は Alternate で抜ける。胴の
 * 上の辺はふたの下の辺が兼ねる。取っ手は胴の中の横棒。 */
static const float archive_lid_outer[] = {2.0f, 3.8f, 22.0f, 3.8f, 22.0f, 9.4f, 2.0f, 9.4f};
static const float archive_lid_inner[] = {3.8f, 5.6f, 20.2f, 5.6f, 20.2f, 7.6f, 3.8f, 7.6f};
static const float archive_body_outer[] = {3.6f, 9.4f, 20.4f, 9.4f, 20.4f, 20.6f, 3.6f, 20.6f};
static const float archive_body_inner[] = {5.4f, 9.4f, 18.6f, 9.4f, 18.6f, 18.8f, 5.4f, 18.8f};
static const float archive_handle[] = {9.0f, 12.2f, 15.0f, 12.2f, 15.0f, 14.0f, 9.0f, 14.0f};

static int add_archive_path(struct GpPath *_Nonnull path)
{
    int status = add_polygon(path, archive_lid_outer, sizeof archive_lid_outer / sizeof(float));
    status = first_failure(
        status, add_polygon(path, archive_lid_inner, sizeof archive_lid_inner / sizeof(float)));
    status = first_failure(
        status, add_polygon(path, archive_body_outer, sizeof archive_body_outer / sizeof(float)));
    status = first_failure(
        status, add_polygon(path, archive_body_inner, sizeof archive_body_inner / sizeof(float)));
    return first_failure(status,
                         add_polygon(path, archive_handle, sizeof archive_handle / sizeof(float)));
}

/* コピー（ADR0098）。設計の16単位の線画（前の紙の輪郭と、後ろの紙のL字）を1.5倍して、線幅2.1の
 * 面へ畳んだ。前の紙は外周と内周で、内周は Alternate で抜ける。後ろの紙のL字は重ならない。 */
static const float copy_front_outer[] = {7.2f, 7.2f, 21.3f, 7.2f, 21.3f, 21.3f, 7.2f, 21.3f};
static const float copy_front_inner[] = {9.3f, 9.3f, 19.2f, 9.3f, 19.2f, 19.2f, 9.3f, 19.2f};
static const float copy_back[] = {2.7f,  2.7f,  16.8f, 2.7f,  16.8f, 5.25f, 14.7f,
                                  5.25f, 14.7f, 4.8f,  4.8f,  4.8f,  4.8f,  14.7f,
                                  5.25f, 14.7f, 5.25f, 16.8f, 2.7f,  16.8f};

static int add_copy_path(struct GpPath *_Nonnull path)
{
    int status = add_polygon(path, copy_front_outer, sizeof copy_front_outer / sizeof(float));
    status = first_failure(
        status, add_polygon(path, copy_front_inner, sizeof copy_front_inner / sizeof(float)));
    return first_failure(status, add_polygon(path, copy_back, sizeof copy_back / sizeof(float)));
}

/* チェック。設計の折れ線 (3,8.5)-(6.2,11.5)-(13,4.5) を1.5倍し、線幅2.7の面へ畳んだ。 */
static const float check_points[] = {3.6f,  13.7f, 9.3f, 19.1f, 20.5f, 7.7f,
                                     18.5f, 5.8f,  9.3f, 15.4f, 5.4f,  11.8f};

static int add_check_path(struct GpPath *_Nonnull path)
{
    return add_polygon(path, check_points, sizeof check_points / sizeof(float));
}

/* 保存は外形と 2 つの穴。穴は Alternate で抜ける。 */
static int add_save_path(struct GpPath *_Nonnull path)
{
    int status = add_polygon(path, save_outline, sizeof save_outline / sizeof save_outline[0]);
    status = first_failure(
        status, add_polygon(path, save_shutter, sizeof save_shutter / sizeof save_shutter[0]));
    return first_failure(status,
                         add_polygon(path, save_label, sizeof save_label / sizeof save_label[0]));
}

/* 輪は外と内の 2 つの円。柄は輪の外に置くので Alternate でも抜けない。 */
static int add_search_path(struct GpPath *_Nonnull path)
{
    int status = GdipAddPathEllipse(path, search_ring_outer, search_ring_outer,
                                    search_ring_outer_size, search_ring_outer_size);
    status =
        first_failure(status, GdipAddPathEllipse(path, search_ring_inner, search_ring_inner,
                                                 search_ring_inner_size, search_ring_inner_size));
    return first_failure(
        status, add_polygon(path, search_handle, sizeof search_handle / sizeof search_handle[0]));
}

/* 「?」の面は輪の穴の中にあるので、Alternate で再び塗られる。 */
static int add_help_path(struct GpPath *_Nonnull path)
{
    int status = GdipAddPathEllipse(path, help_ring_outer, help_ring_outer, help_ring_outer_size,
                                    help_ring_outer_size);
    status = first_failure(status, GdipAddPathEllipse(path, help_ring_inner, help_ring_inner,
                                                      help_ring_inner_size, help_ring_inner_size));
    status =
        first_failure(status, add_polygon(path, help_mark, sizeof help_mark / sizeof help_mark[0]));
    return first_failure(status, add_polygon(path, help_dot, sizeof help_dot / sizeof help_dot[0]));
}

static int add_menu_path(struct GpPath *_Nonnull path)
{
    static const float points[] = {6.0f, 8.0f,  12.0f, 14.0f, 18.0f, 8.0f, 16.0f,
                                   6.0f, 12.0f, 10.0f, 8.0f,  6.0f,  6.0f, 8.0f};
    return add_polygon(path, points, sizeof points / sizeof points[0]);
}

/* 窓操作と表示の絵も24 viewBoxの閉じた面。palette/資源の所有は既存経路。 */
static int add_minimize_path(struct GpPath *_Nonnull path)
{
    static const float points[] = {4, 16, 20, 16, 20, 18, 4, 18, 4, 16};
    return add_polygon(path, points, sizeof points / sizeof points[0]);
}

static int add_maximize_path(struct GpPath *_Nonnull path)
{
    static const float outer[] = {4, 4, 20, 4, 20, 20, 4, 20, 4, 4};
    static const float inner[] = {6, 6, 18, 6, 18, 18, 6, 18, 6, 6};
    int status = add_polygon(path, outer, sizeof outer / sizeof outer[0]);
    return first_failure(status, add_polygon(path, inner, sizeof inner / sizeof inner[0]));
}

static int add_restore_path(struct GpPath *_Nonnull path)
{
    static const float back[] = {8,  3,  21, 3,  21, 16, 18, 16, 18, 14, 19,
                                 14, 19, 5,  10, 5,  10, 6,  8,  6,  8,  3};
    static const float front[] = {3, 8, 16, 8, 16, 21, 3, 21, 3, 8};
    static const float hole[] = {5, 10, 14, 10, 14, 19, 5, 19, 5, 10};
    int status = add_polygon(path, back, sizeof back / sizeof back[0]);
    status = first_failure(status, add_polygon(path, front, sizeof front / sizeof front[0]));
    return first_failure(status, add_polygon(path, hole, sizeof hole / sizeof hole[0]));
}

static int add_layout_path(struct GpPath *_Nonnull path, enum icon_paint_kind kind)
{
    static const float outer[] = {3, 4, 21, 4, 21, 20, 3, 20, 3, 4};
    static const float inner[] = {5, 6, 19, 6, 19, 18, 5, 18, 5, 6};
    float left = kind == ICON_PAINT_LAYOUT_NOTE ? 12.0f : 5.0f;
    float right = kind == ICON_PAINT_LAYOUT_DRAWER ? 10.0f : 19.0f;
    if (kind == ICON_PAINT_LAYOUT_BOTH)
    {
        left = 10.0f;
        right = 12.0f;
    }
    const float pane[] = {left, 6, right, 6, right, 18, left, 18, left, 6};
    int status = add_polygon(path, outer, sizeof outer / sizeof outer[0]);
    status = first_failure(status, add_polygon(path, inner, sizeof inner / sizeof inner[0]));
    return first_failure(status, add_polygon(path, pane, sizeof pane / sizeof pane[0]));
}

static int add_star_path(struct GpPath *_Nonnull path, enum icon_paint_kind kind)
{
    static const float outer[] = {12.0f, 2.0f,  15.0f, 8.4f,  22.0f, 9.3f, 16.8f,
                                  14.2f, 18.1f, 21.0f, 12.0f, 17.6f, 5.9f, 21.0f,
                                  7.2f,  14.2f, 2.0f,  9.3f,  9.0f,  8.4f};
    static const float inner[] = {12.0f, 6.6f,  13.7f, 10.2f, 17.8f, 10.8f, 14.8f,
                                  13.6f, 15.5f, 17.4f, 12.0f, 15.5f, 8.5f,  17.4f,
                                  9.2f,  13.6f, 6.2f,  10.8f, 10.3f, 10.2f};
    int status = add_polygon(path, outer, sizeof outer / sizeof outer[0]);
    if (kind == ICON_PAINT_STAR_OUTLINE)
        status = first_failure(status, add_polygon(path, inner, sizeof inner / sizeof inner[0]));
    return status;
}

/* 左向き・右向きの矢印（#1447）。太さ 2 の軸と、45° の矢じり。右向きは左右を返した形。 */
static int add_arrow_path(struct GpPath *_Nonnull path, bool left)
{
    static const float back[] = {4.0f,  12.0f, 11.0f, 5.0f,  12.4f, 6.4f, 7.8f,
                                 11.0f, 20.0f, 11.0f, 20.0f, 13.0f, 7.8f, 13.0f,
                                 12.4f, 17.6f, 11.0f, 19.0f, 4.0f,  12.0f};
    static const float ahead[] = {20.0f, 12.0f, 13.0f, 5.0f,  11.6f, 6.4f,  16.2f,
                                  11.0f, 4.0f,  11.0f, 4.0f,  13.0f, 16.2f, 13.0f,
                                  11.6f, 17.6f, 13.0f, 19.0f, 20.0f, 12.0f};
    return add_polygon(path, left ? back : ahead, sizeof back / sizeof back[0]);
}

/* 上向き・下向きの山形（#1264）。MENU の山形（太さ 2・45°）を、箱の上下の中央へ置いた形。 */
static int add_chevron_path(struct GpPath *_Nonnull path, bool up)
{
    static const float down[] = {6.0f, 10.0f, 12.0f, 16.0f, 18.0f, 10.0f, 16.0f,
                                 8.0f, 12.0f, 12.0f, 8.0f,  8.0f,  6.0f,  10.0f};
    static const float rise[] = {6.0f,  14.0f, 12.0f, 8.0f, 18.0f, 14.0f, 16.0f,
                                 16.0f, 12.0f, 12.0f, 8.0f, 16.0f, 6.0f,  14.0f};
    return add_polygon(path, up ? rise : down, sizeof down / sizeof down[0]);
}

/* 畳む印。2 つの三角は点の数が同じ。 */
static int add_fold_path(struct GpPath *_Nonnull path, enum icon_paint_kind kind)
{
    return add_polygon(path, kind == ICON_PAINT_FOLD_COLLAPSE ? fold_open : fold_closed,
                       sizeof fold_open / sizeof(float));
}

/* 形ごとに割る（全値の switch・default は書かない・C-002）。 */
static int build_path(struct GpPath *_Nonnull path, enum icon_paint_kind kind)
{
    switch (kind)
    {
    case ICON_PAINT_STAR:
    case ICON_PAINT_STAR_OUTLINE:
        return add_star_path(path, kind);
    case ICON_PAINT_MINIMIZE:
        return add_minimize_path(path);
    case ICON_PAINT_MAXIMIZE:
        return add_maximize_path(path);
    case ICON_PAINT_RESTORE:
        return add_restore_path(path);
    case ICON_PAINT_LAYOUT_DRAWER:
    case ICON_PAINT_LAYOUT_BOTH:
    case ICON_PAINT_LAYOUT_NOTE:
        return add_layout_path(path, kind);
    case ICON_PAINT_CLOSE:
        return add_close_path(path);
    case ICON_PAINT_SETTINGS:
        return add_settings_path(path);
    case ICON_PAINT_FOLD_COLLAPSE:
    case ICON_PAINT_FOLD_EXPAND:
        return add_fold_path(path, kind);
    case ICON_PAINT_ADD:
        return add_plus_path(path);
    case ICON_PAINT_NEW_NOTE:
        return add_new_note_path(path);
    case ICON_PAINT_SELECTION:
        return add_round_rect(path, round_rect_selection);
    case ICON_PAINT_WARNING:
        return add_warning_path(path);
    case ICON_PAINT_SAVE:
        return add_save_path(path);
    case ICON_PAINT_SEARCH:
        return add_search_path(path);
    case ICON_PAINT_MENU:
        return add_menu_path(path);
    case ICON_PAINT_HELP:
        return add_help_path(path);
    case ICON_PAINT_COPY:
        return add_copy_path(path);
    case ICON_PAINT_CHECK:
        return add_check_path(path);
    case ICON_PAINT_CHEVRON_UP:
    case ICON_PAINT_CHEVRON_DOWN:
        return add_chevron_path(path, kind == ICON_PAINT_CHEVRON_UP);
    case ICON_PAINT_ARROW_LEFT:
        return add_arrow_path(path, true);
    case ICON_PAINT_ARROW_RIGHT:
        return add_arrow_path(path, false);
    case ICON_PAINT_TAG_LABEL:
        return add_tag_label_path(path);
    case ICON_PAINT_TAG_HASH:
        return add_tag_hash_path(path);
    case ICON_PAINT_BOOKMARK:
        return add_polygon(path, bookmark_ribbon, sizeof bookmark_ribbon / sizeof(float));
    case ICON_PAINT_ARCHIVE:
        return add_archive_path(path);
    }
    return gdiplus_ok;
}

/* FillMode はパスを作るときの引数だけで決める（二重に持たない）。 */
static int fill_mode_for(enum icon_paint_kind kind)
{
    switch (kind)
    {
    case ICON_PAINT_CLOSE:
    case ICON_PAINT_FOLD_COLLAPSE:
    case ICON_PAINT_FOLD_EXPAND:
    case ICON_PAINT_ADD:
    case ICON_PAINT_NEW_NOTE:
    case ICON_PAINT_SELECTION:
    case ICON_PAINT_MENU:
    case ICON_PAINT_CHEVRON_UP:
    case ICON_PAINT_CHEVRON_DOWN:
    case ICON_PAINT_ARROW_LEFT:
    case ICON_PAINT_ARROW_RIGHT:
    case ICON_PAINT_TAG_HASH:
    case ICON_PAINT_BOOKMARK:
        return gdiplus_fill_winding;
    case ICON_PAINT_STAR:
    case ICON_PAINT_STAR_OUTLINE:
    case ICON_PAINT_MINIMIZE:
    case ICON_PAINT_MAXIMIZE:
    case ICON_PAINT_RESTORE:
    case ICON_PAINT_LAYOUT_DRAWER:
    case ICON_PAINT_LAYOUT_BOTH:
    case ICON_PAINT_LAYOUT_NOTE:
    case ICON_PAINT_SETTINGS:
    case ICON_PAINT_WARNING:
    case ICON_PAINT_SAVE:
    case ICON_PAINT_SEARCH:
    case ICON_PAINT_HELP:
    case ICON_PAINT_COPY:
    case ICON_PAINT_CHECK:
    case ICON_PAINT_TAG_LABEL:
    case ICON_PAINT_ARCHIVE:
        return gdiplus_fill_alternate;
    }
    return gdiplus_fill_winding;
}

/* COLORREF は 0x00BBGGRR、GDI+ は 0xAARRGGBB。そのまま渡すと赤と青が入れ替わる。 */
static DWORD to_argb(COLORREF color)
{
    return 0xFF000000u | ((DWORD)GetRValue(color) << 16) | ((DWORD)GetGValue(color) << 8) |
           (DWORD)GetBValue(color);
}

/* 写しの規則 (4): 24 の viewBox を箱へ写して塗る。倍率は箱の幅から 1 行で出る。 */
static void fill_in_box(struct GpGraphics *_Nonnull graphics, struct GpBrush *_Nonnull brush,
                        struct GpPath *_Nonnull path, RECT bounds)
{
    float ratio = (float)(bounds.right - bounds.left) / icon_view_box;
    int status = GdipResetWorldTransform(graphics);
    status = first_failure(status,
                           GdipTranslateWorldTransform(graphics, (float)bounds.left,
                                                       (float)bounds.top, gdiplus_matrix_prepend));
    status = first_failure(status,
                           GdipScaleWorldTransform(graphics, ratio, ratio, gdiplus_matrix_prepend));
    if (status == gdiplus_ok)
    {
        GdipFillPath(graphics, brush, path);
    }
    GdipResetWorldTransform(graphics);
}

/* パスと刷毛を作って塗る。どこかが 0 以外を返したら何も描かずに片づける。 */
static void paint_shape(struct GpGraphics *_Nonnull graphics, RECT bounds,
                        enum icon_paint_kind kind, COLORREF color)
{
    struct GpPath *_Nullable path = nullptr;
    struct GpBrush *_Nullable brush = nullptr;
    int status = GdipCreatePath(fill_mode_for(kind), &path);
    if (path != nullptr)
    {
        status = first_failure(status, build_path(path, kind));
        status = first_failure(status, GdipCreateSolidFill(to_argb(color), &brush));
        if (status == gdiplus_ok && brush != nullptr)
        {
            fill_in_box(graphics, brush, path, bounds);
        }
    }
    if (brush != nullptr)
    {
        GdipDeleteBrush(brush);
    }
    if (path != nullptr)
    {
        GdipDeletePath(path);
    }
}

void icon_paint_fill(HDC device, RECT bounds, enum icon_paint_kind kind, COLORREF color)
{
    /* graphics は描くたびに作って捨てる（1 回 0.022ms・使い回しの利得は 0.006ms）。
     * SetViewportOrgEx とクリップは HDC から引き継ぐので、呼ぶ側は client 座標のままでよい。 */
    struct GpGraphics *_Nullable graphics = nullptr;
    if (GdipCreateFromHDC(device, &graphics) != gdiplus_ok || graphics == nullptr)
    {
        return;
    }
    int status = GdipSetSmoothingMode(graphics, gdiplus_smoothing_antialias);
    status = first_failure(status, GdipSetPixelOffsetMode(graphics, gdiplus_pixel_offset_half));
    if (status == gdiplus_ok)
    {
        paint_shape(graphics, bounds, kind, color);
    }
    GdipDeleteGraphics(graphics);
}
