#include "theme_contrast.h"

#include "theme_palette.h"

#include <stddef.h>

/* sRGBの8bit値を線形の光量へ写した表（(v/255) <= 0.04045 ? c/12.92 : ((c+0.055)/1.055)^2.4）。
 * 中核はpowを外部へ要求しない（ARC-003）ので、値を畳んで持つ。theme_testsがpowの式と突き合わせる。
 */
static const double linear_channels[256] = {
    0,
    0.00030352698354883752,
    0.00060705396709767503,
    0.00091058095064651249,
    0.0012141079341953501,
    0.0015176349177441874,
    0.001821161901293025,
    0.0021246888848418626,
    0.0024282158683907001,
    0.0027317428519395373,
    0.0030352698354883748,
    0.0033465357638991608,
    0.0036765073240474359,
    0.0040247170184963066,
    0.0043914420374102934,
    0.0047769534806937292,
    0.005181516702338386,
    0.0056053916242027229,
    0.0060488330228570539,
    0.0065120907925944752,
    0.0069954101872653869,
    0.0074990320432261753,
    0.0080231929853849943,
    0.0085681256180693069,
    0.0091340587022207872,
    0.0097212173202378491,
    0.010329823029626936,
    0.010960094006488246,
    0.011612245179743885,
    0.012286488356915872,
    0.012983032342173012,
    0.013702083047289686,
    0.014443843596092545,
    0.015208514422912709,
    0.015996293365509631,
    0.016807375752887384,
    0.017641954488384078,
    0.018500220128379697,
    0.019382360956935723,
    0.020288563056652401,
    0.021219010376003555,
    0.022173884793387381,
    0.02315336617811041,
    0.024157632448504756,
    0.02518685962736163,
    0.026241221894849898,
    0.027320891639074894,
    0.028426039504420793,
    0.0295568344378088,
    0.030713443732993635,
    0.031896033073011532,
    0.033104766570885055,
    0.03433980680868217,
    0.035601314875020343,
    0.036889450401100039,
    0.038204371595346502,
    0.039546235276732837,
    0.040915196906853191,
    0.042311410620809675,
    0.043735029256973465,
    0.045186204385675541,
    0.046665086336880095,
    0.048171824226889419,
    0.049706565984127232,
    0.051269458374043238,
    0.052860647023180246,
    0.054480276442442369,
    0.056128490049600091,
    0.057805430191067229,
    0.059511238162981199,
    0.061246054231617608,
    0.063010017653167674,
    0.064803266692905773,
    0.066625938643772892,
    0.068478169844400166,
    0.070360095696595876,
    0.072271850682317479,
    0.074213568380149628,
    0.076185381481307851,
    0.078187421805186327,
    0.080219820314468324,
    0.082282707129814794,
    0.084376211544148816,
    0.086500462036549763,
    0.088655586285772942,
    0.090841711183407683,
    0.093058962846687451,
    0.095307466630964705,
    0.097587347141862457,
    0.099898728247113891,
    0.10224173308810132,
    0.10461648409110419,
    0.10702310297826761,
    0.10946171077829933,
    0.1119324278369056,
    0.11443537382697373,
    0.11697066775851084,
    0.11953842798834562,
    0.12213877222960187,
    0.12477181756095049,
    0.12743768043564743,
    0.13013647669036429,
    0.13286832155381798,
    0.13563332965520566,
    0.13843161503245183,
    0.14126329114027164,
    0.14412847085805777,
    0.14702726649759498,
    0.14995978981060856,
    0.15292615199615017,
    0.1559264637078274,
    0.15896083506088041,
    0.16202937563911099,
    0.16513219450166761,
    0.16826940018969075,
    0.17144110073282259,
    0.17464740365558504,
    0.17788841598362912,
    0.18116424424986022,
    0.184474994500441,
    0.18782077230067787,
    0.19120168274079138,
    0.1946178304415758,
    0.19806931955994886,
    0.20155625379439707,
    0.20507873639031693,
    0.20863687014525575,
    0.21223075741405523,
    0.21586050011389926,
    0.21952619972926921,
    0.2232279573168085,
    0.22696587351009836,
    0.23074004852434915,
    0.23455058216100522,
    0.238397573812271,
    0.24228112246555486,
    0.24620132670783548,
    0.25015828472995344,
    0.25415209433082675,
    0.25818285292159582,
    0.26225065752969623,
    0.26635560480286247,
    0.27049779101306581,
    0.27467731206038465,
    0.2788942634768104,
    0.28314874042999211,
    0.28744083772691748,
    0.29177064981753587,
    0.29613827079832111,
    0.3005437944157765,
    0.30498731406988627,
    0.30946892281750854,
    0.31398871337571754,
    0.31854677812509186,
    0.32314320911295075,
    0.32777809805654218,
    0.33245153634617935,
    0.33716361504833037,
    0.34191442490866092,
    0.3467040563550296,
    0.35153259950043936,
    0.35640014414594351,
    0.3613067797835095,
    0.36625259559883949,
    0.37123768047414912,
    0.3762621229909065,
    0.38132601143253014,
    0.38642943378704903,
    0.39157247774972326,
    0.39675523072562685,
    0.40197777983219579,
    0.4072402119017367,
    0.41254261348390375,
    0.41788507084813747,
    0.42326766998607168,
    0.42869049661390662,
    0.43415363617474895,
    0.43965717384091879,
    0.44520119451622786,
    0.45078578283822346,
    0.45641102318040466,
    0.46207699965440707,
    0.46778379611215898,
    0.47353149614800955,
    0.4793201831008268,
    0.48514994005607037,
    0.49102084984783562,
    0.49693299506087041,
    0.50288645803256871,
    0.50888132085493376,
    0.51491766537652139,
    0.5209955732043543,
    0.52711512570581309,
    0.53327640401050524,
    0.53947948901210718,
    0.5457244613701866,
    0.55201140151200012,
    0.55834038963426791,
    0.56471150570492923,
    0.57112482946487308,
    0.57758044042965062,
    0.5840784178911641,
    0.59061884091933692,
    0.59720178836376336,
    0.60382733885533779,
    0.61049557080786476,
    0.61720656241965111,
    0.62396039167507611,
    0.63075713634614683,
    0.63759687399403264,
    0.64447968197058214,
    0.65140563741982416,
    0.65837481727944847,
    0.66538729828227205,
    0.67244315695768753,
    0.67954246963309384,
    0.6866853124353135,
    0.69387176129198991,
    0.70110189193297312,
    0.70837577989168676,
    0.71569350050648073,
    0.72305512892196933,
    0.73046074009035367,
    0.73791040877273084,
    0.74540420954038744,
    0.75294221677607787,
    0.76052450467529242,
    0.76815114724750699,
    0.7758222183174236,
    0.78353779152619352,
    0.79129794033263023,
    0.79910273801440901,
    0.8069522576692516,
    0.81484657221610124,
    0.82278575439628354,
    0.83076987677465464,
    0.83879901174074001,
    0.84687323150985805,
    0.85499260812423383,
    0.86315721345410235,
    0.87136711919879717,
    0.87962239688783173,
    0.88792311788196632,
    0.89626935337426639,
    0.90466117439114957,
    0.9130986517934192,
    0.92158185627729461,
    0.93011085837542373,
    0.938685728457888,
    0.94730653673319987,
    0.95597335324928612,
    0.96468624789446511,
    0.97344529039841254,
    0.98225055033311715,
    0.99110209711382979,
    1,

};

constexpr size_t ground_limit = 4;
/* 状態・境界・focusの線が隣接色に対して保つ比（WCAG 2.1 1.4.11）。 */
constexpr double line_minimum = 3.0;

static double luminance(struct rgb_color color)
{
    return 0.2126 * linear_channels[color.red] + 0.7152 * linear_channels[color.green] +
           0.0722 * linear_channels[color.blue];
}

double theme_contrast_ratio(struct rgb_color first, struct rgb_color second)
{
    double left = luminance(first);
    double right = luminance(second);
    double high = left > right ? left : right;
    double low = left > right ? right : left;
    return (high + 0.05) / (low + 0.05);
}

static double weakest(struct rgb_color ink, const struct rgb_color *_Nonnull grounds, size_t count);

/* B 主操作の内側の focus が接する地。塗らないテーマには面の地も含む（ADR0060 決定22）。
 */
static size_t primary_grounds(const struct theme_palette *_Nonnull palette,
                              struct rgb_color *_Nonnull out)
{
    struct theme_unsaved unsaved = theme_contrast_unsaved(palette);
    if (unsaved.filled)
    {
        out[0] = unsaved.fill;
        return 1;
    }
    out[0] = palette->window;
    out[1] = palette->pane;
    out[2] = palette->dialog_surface;
    return 3;
}

/* 役割ごとに線が接する地。数を返す（全値のswitch・C-002）。 */
static size_t line_grounds(const struct theme_palette *_Nonnull palette, enum theme_line line,
                           struct rgb_color *_Nonnull out)
{
    switch (line)
    {
    case THEME_LINE_HOVER:
    case THEME_LINE_FOCUS_ITEM:
    case THEME_LINE_UNSAVED:
        out[0] = palette->window;
        out[1] = palette->pane;
        out[2] = palette->dialog_surface;
        return 3;
    case THEME_LINE_FOCUS:
        out[0] = palette->window;
        out[1] = palette->pane;
        out[2] = palette->dialog_surface;
        return 3;
    case THEME_LINE_FOCUS_SELECTED:
        out[0] = palette->selected_background;
        return 1;
    case THEME_LINE_FOCUS_PRIMARY:
        return primary_grounds(palette, out);
    case THEME_LINE_FIELD:
    case THEME_LINE_FIELD_FOCUS:
        out[0] = palette->window;
        out[1] = palette->pane;
        out[2] = palette->dialog_surface;
        out[3] = palette->dialog_control;
        return ground_limit;
    }
    return 0;
}

/* 役割の既定の線（「枠が接する地の上で使う字の色」）。 */
static struct rgb_color line_preferred(const struct theme_palette *_Nonnull palette,
                                       enum theme_line line)
{
    switch (line)
    {
    case THEME_LINE_HOVER:
    case THEME_LINE_FIELD:
        return palette->header_text;
    case THEME_LINE_FOCUS:
    case THEME_LINE_FOCUS_ITEM:
    case THEME_LINE_FIELD_FOCUS:
    case THEME_LINE_UNSAVED:
        return palette->current_text;
    case THEME_LINE_FOCUS_SELECTED:
        return palette->selected_text;
    case THEME_LINE_FOCUS_PRIMARY:
        return theme_contrast_unsaved(palette).ink;
    }
    return palette->current_text;
}

static double weakest(struct rgb_color ink, const struct rgb_color *_Nonnull grounds, size_t count)
{
    double lowest = 21.0;
    for (size_t index = 0; index < count; ++index)
    {
        double ratio = theme_contrast_ratio(ink, grounds[index]);
        lowest = ratio < lowest ? ratio : lowest;
    }
    return lowest;
}

struct rgb_color theme_contrast_line(const struct theme_palette *_Nonnull palette,
                                     enum theme_line line)
{
    struct rgb_color grounds[ground_limit] = {};
    size_t count = line_grounds(palette, line, grounds);
    const struct rgb_color candidates[] = {
        line_preferred(palette, line), palette->current_text,  palette->category_text,
        palette->editor_text,          palette->selected_text, palette->note_text,
        palette->header_text,
    };
    struct rgb_color best = candidates[0];
    double best_ratio = 0.0;
    for (size_t index = 0; index < sizeof candidates / sizeof candidates[0]; ++index)
    {
        double ratio = weakest(candidates[index], grounds, count);
        if (ratio >= line_minimum)
        {
            return candidates[index];
        }
        if (ratio > best_ratio)
        {
            best = candidates[index];
            best_ratio = ratio;
        }
    }
    return best;
}

struct theme_unsaved theme_contrast_unsaved(const struct theme_palette *_Nonnull palette)
{
    const struct rgb_color grounds[] = {palette->window, palette->pane, palette->dialog_surface};
    const struct theme_unsaved fills[] = {
        {.filled = true, .fill = palette->chip_background, .ink = palette->chip_text},
        {.filled = true, .fill = palette->selected_background, .ink = palette->selected_text},
    };
    for (size_t index = 0; index < sizeof fills / sizeof fills[0]; ++index)
    {
        if (weakest(fills[index].fill, grounds, 3) >= line_minimum)
        {
            return fills[index];
        }
    }
    struct rgb_color line = theme_contrast_line(palette, THEME_LINE_UNSAVED);
    return (struct theme_unsaved){.filled = false, .fill = line, .ink = line};
}

/* 元色を7/8保ち、状態差を1/8加える。色の派生もcoreだけが決める（#496）。 */
static struct rgb_color hover_mix(struct rgb_color base, struct rgb_color toward)
{
    return (struct rgb_color){
        .red = (unsigned char)(((unsigned)base.red * 7U + toward.red) / 8U),
        .green = (unsigned char)(((unsigned)base.green * 7U + toward.green) / 8U),
        .blue = (unsigned char)(((unsigned)base.blue * 7U + toward.blue) / 8U),
    };
}

static struct theme_primary_hover normal_primary_hover(const struct theme_palette *_Nonnull palette)
{
    struct theme_unsaved unsaved = theme_contrast_unsaved(palette);
    if (!unsaved.filled)
    {
        return (struct theme_primary_hover){.fill = unsaved.fill, .ink = palette->dialog_surface};
    }
    struct rgb_color fill = hover_mix(unsaved.fill, unsaved.ink);
    if (theme_contrast_ratio(fill, unsaved.ink) < 4.5)
    {
        const struct rgb_color black = {0, 0, 0};
        const struct rgb_color white = {255, 255, 255};
        struct rgb_color away = luminance(unsaved.ink) > luminance(unsaved.fill) ? black : white;
        fill = hover_mix(unsaved.fill, away);
    }
    return (struct theme_primary_hover){.fill = fill, .ink = unsaved.ink};
}

static struct theme_primary_hover system_primary_hover(const struct theme_palette *_Nonnull palette)
{
    struct theme_unsaved resting = theme_contrast_unsaved(palette);
    if (resting.filled && rgb_color_equal(resting.fill, palette->selected_background))
    {
        if (rgb_color_equal(resting.fill, palette->chip_background))
        {
            return (struct theme_primary_hover){.fill = palette->window,
                                                .ink = palette->current_text};
        }
        return (struct theme_primary_hover){.fill = palette->chip_background,
                                            .ink = palette->chip_text};
    }
    return (struct theme_primary_hover){.fill = palette->selected_background,
                                        .ink = palette->selected_text};
}

struct theme_primary_hover
theme_contrast_primary_hover(const struct theme_palette *_Nonnull palette)
{
    switch (palette->contrast)
    {
    case FOLIO_CONTRAST_STANDARD:
        return normal_primary_hover(palette);
    case FOLIO_CONTRAST_HIGH:
        return system_primary_hover(palette);
    }
    return normal_primary_hover(palette);
}

static struct rgb_color diff_mix(struct rgb_color base, struct rgb_color toward, unsigned percent)
{
    return (struct rgb_color){
        .red = (unsigned char)((base.red * (100U - percent) + toward.red * percent) / 100U),
        .green = (unsigned char)((base.green * (100U - percent) + toward.green * percent) / 100U),
        .blue = (unsigned char)((base.blue * (100U - percent) + toward.blue * percent) / 100U)};
}

/* 面に色を混ぜた地。明るい色を 20% → 14% → 8%、それでも本文の字が 4.5:1 を保てなければ暗い色を
 * 40% → 28% で試し、はじめに保てたものを使う（字と面の差が小さい暗いテーマは、明るい色を混ぜると
 * 面が明るくなって字が読みにくくなる）。 */
static struct rgb_color diff_fill(const struct theme_palette *_Nonnull palette,
                                  struct rgb_color bright, struct rgb_color deep)
{
    const unsigned strengths[] = {20, 14, 8, 40, 28};
    constexpr size_t bright_steps = 3;
    for (size_t index = 0; index < sizeof strengths / sizeof strengths[0]; ++index)
    {
        struct rgb_color fill = diff_mix(palette->dialog_surface,
                                         index < bright_steps ? bright : deep, strengths[index]);
        if (theme_contrast_ratio(palette->current_text, fill) >= 4.5)
            return fill;
    }
    return palette->dialog_surface;
}

static struct rgb_color diff_mark(struct rgb_color fill, struct rgb_color light,
                                  struct rgb_color dark)
{
    return theme_contrast_ratio(light, fill) >= theme_contrast_ratio(dark, fill) ? light : dark;
}

static struct theme_diff normal_diff(const struct theme_palette *_Nonnull palette)
{
    struct rgb_color added =
        diff_fill(palette, (struct rgb_color){72, 170, 96}, (struct rgb_color){12, 72, 34});
    struct rgb_color removed =
        diff_fill(palette, (struct rgb_color){220, 80, 70}, (struct rgb_color){104, 24, 24});
    return (struct theme_diff){.added_fill = added,
                               .added_mark = diff_mark(added, (struct rgb_color){127, 212, 138},
                                                       (struct rgb_color){24, 104, 44}),
                               .removed_fill = removed,
                               .removed_mark = diff_mark(removed, (struct rgb_color){255, 154, 138},
                                                         (struct rgb_color){170, 34, 26})};
}

static struct theme_diff system_diff(const struct theme_palette *_Nonnull palette)
{
    return (struct theme_diff){.added_fill = palette->dialog_surface,
                               .added_mark = palette->current_text,
                               .removed_fill = palette->dialog_surface,
                               .removed_mark = palette->current_text};
}

struct rgb_color theme_contrast_danger(const struct theme_palette *_Nonnull palette)
{
    switch (palette->contrast)
    {
    case FOLIO_CONTRAST_HIGH:
        return palette->current_text;
    case FOLIO_CONTRAST_STANDARD:
        break;
    }
    const struct rgb_color reds[] = {{168, 32, 40}, {255, 140, 128}};
    for (size_t at = 0; at < sizeof reds / sizeof reds[0]; ++at)
        if (theme_contrast_ratio(reds[at], palette->dialog_surface) >= 4.5)
            return reds[at];
    return palette->current_text;
}

struct theme_diff theme_contrast_diff(const struct theme_palette *_Nonnull palette)
{
    switch (palette->contrast)
    {
    case FOLIO_CONTRAST_STANDARD:
        return normal_diff(palette);
    case FOLIO_CONTRAST_HIGH:
        return system_diff(palette);
    }
    return normal_diff(palette);
}
