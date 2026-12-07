/* #1414 / ADR 0129: キャレットの動きと粒の純関数。 */
#include "caret_glide.h"
#include "caret_sparks.h"
#include "unit_tests.h"

static bool near(float left, float right)
{
    float gap = left - right;
    return gap < 0.01F && gap > -0.01F;
}

static void verify_time_steps(void)
{
    require(caret_glide_time_clamped(0) == 40 && caret_glide_time_clamped(41) == 41 &&
                caret_glide_time_clamped(9999) == 300,
            "the glide time is kept inside 40..300");
    require(
        caret_glide_time_stepped(120, true) == 140 && caret_glide_time_stepped(120, false) == 100 &&
            caret_glide_time_stepped(300, true) == 300 && caret_glide_time_stepped(40, false) == 40,
        "the glide time steps by 20 and stops at both ends");
    require(
        caret_glide_time_stepped(130, true) == 140 && caret_glide_time_stepped(130, false) == 120 &&
            caret_glide_time_stepped(5, false) == 40 && caret_glide_time_stepped(999, false) == 280,
        "an off-step time snaps to the nearest step in the direction of travel");
}

static void verify_glide_ends(void)
{
    struct caret_quad from = caret_glide_rect(10.0F, 10.0F, 12.0F, 30.0F);
    struct caret_quad to = caret_glide_rect(110.0F, 10.0F, 112.0F, 30.0F);
    struct caret_quad start = caret_glide_quad(&from, &to, 0, 120);
    struct caret_quad end = caret_glide_quad(&from, &to, 120, 120);
    struct caret_quad late = caret_glide_quad(&from, &to, 5000, 120);
    struct caret_quad instant = caret_glide_quad(&from, &to, 0, 0);
    require(caret_glide_same(&start, &from) && caret_glide_same(&end, &to) &&
                caret_glide_same(&late, &to) && caret_glide_same(&instant, &to),
            "a glide starts at the old caret and ends exactly on the new one");
    require(!caret_glide_same(&from, &to) && caret_glide_same(&to, &to),
            "quads compare by all four corners");
}

/* 右へ動くと、右の 2 隅（進む向きに近い）が左の 2 隅より先に進み、尾が残る。 */
static void verify_glide_trail(void)
{
    struct caret_quad from = caret_glide_rect(10.0F, 10.0F, 12.0F, 30.0F);
    struct caret_quad to = caret_glide_rect(110.0F, 10.0F, 112.0F, 30.0F);
    struct caret_quad mid = caret_glide_quad(&from, &to, 40, 120);
    float lead = mid.corners[1].x - from.corners[1].x;
    float lead_low = mid.corners[2].x - from.corners[2].x;
    float tail = mid.corners[0].x - from.corners[0].x;
    float tail_low = mid.corners[3].x - from.corners[3].x;
    require(lead > lead_low && lead_low > tail && tail > tail_low && tail_low > 0.0F,
            "leading corners arrive first, in the fixed 0.45 / 0.6 / 0.85 / 1.0 order");
    require(near(mid.corners[0].y, 10.0F) && near(mid.corners[2].y, 30.0F),
            "a horizontal glide keeps the caret's height");
    struct caret_quad done_lead = caret_glide_quad(&from, &to, 54, 120);
    require(near(done_lead.corners[1].x, 112.0F) && done_lead.corners[3].x < 110.0F,
            "the first corner lands at 45% of the time while the last is still travelling");
    /* ease-out の 3 乗: 最後の隅は時間の半分で 1 - 0.5^3 = 87.5% 進む。 */
    struct caret_quad half = caret_glide_quad(&from, &to, 60, 120);
    require(near(half.corners[3].x, 10.0F + 87.5F), "each corner eases out with a cubic");
}

static void verify_glide_track(void)
{
    struct caret_glide_track track = {0};
    struct caret_quad first = caret_glide_rect(0.0F, 0.0F, 2.0F, 20.0F);
    struct caret_quad second = caret_glide_rect(50.0F, 0.0F, 52.0F, 20.0F);
    struct caret_quad third = caret_glide_rect(50.0F, 40.0F, 52.0F, 60.0F);
    require(!caret_glide_aim(&track, &first, false) && !track.moving &&
                caret_glide_same(&track.shown, &first),
            "the first target is placed without a glide");
    require(!caret_glide_aim(&track, &first, false) && !caret_glide_advance(&track, 10, 120),
            "an unchanged target starts nothing");
    require(caret_glide_aim(&track, &second, false) && track.moving &&
                caret_glide_same(&track.shown, &first),
            "a new target starts a glide from where the caret is drawn");
    require(caret_glide_advance(&track, 60, 120) && !caret_glide_same(&track.shown, &first) &&
                !caret_glide_same(&track.shown, &second),
            "advancing moves the drawn caret between the two");
    struct caret_quad midway = track.shown;
    require(caret_glide_aim(&track, &third, false) && caret_glide_same(&track.from, &midway),
            "retargeting mid-glide continues from the drawn shape");
    require(!caret_glide_advance(&track, 120, 120) && !track.moving &&
                caret_glide_same(&track.shown, &third),
            "the glide ends exactly on the target");
    require(!caret_glide_aim(&track, &first, true) && !track.moving &&
                caret_glide_same(&track.shown, &first),
            "a jump places the caret without a glide");
}

static void verify_spark_life(void)
{
    struct caret_spark spark = {0};
    require(caret_sparks_at(1, 0, 0, &spark) && near(spark.dx, 0.0F) && near(spark.dy, 0.0F) &&
                near(spark.alpha, 1.0F),
            "a spark is born opaque at the caret");
    require(!caret_sparks_at(1, 0, caret_spark_life, &spark) &&
                caret_sparks_at(1, 0, caret_spark_life - 1, &spark) && spark.alpha < 0.01F,
            "a spark fades out and ends at its life");
    struct caret_spark again = {0};
    require(caret_sparks_at(7, 3, 200, &spark) && caret_sparks_at(7, 3, 200, &again) &&
                spark.dx == again.dx && spark.dy == again.dy && spark.size == again.size &&
                spark.tinted == again.tinted,
            "the same keystroke and index always give the same spark");
}

/* 1 束（1 打鍵）の粒を確かめ、2 つ目の色の数を返す。左右へ出たかを印に足す。 */
static unsigned verify_burst(uint32_t serial, bool *_Nonnull left, bool *_Nonnull right)
{
    unsigned tinted = 0;
    for (size_t index = 0; index < caret_spark_count; ++index)
    {
        struct caret_spark early = {0};
        struct caret_spark late = {0};
        require(caret_sparks_at(serial, index, 50, &early) &&
                    caret_sparks_at(serial, index, 400, &late),
                "every spark of a burst lives");
        require(early.dy < 0.0F && early.size >= 2.0F && early.size <= 4.5F,
                "sparks start upward and stay inside the size range");
        /* 0.05 s で最大 130 px/s × 0.8912 の横。重力が無ければ 0.4 s の高さは 0.05 s の 8 倍で、
         * 重力の分は 260 × (0.4² − 8 × 0.05²) = 36.4 だけ下へずれる。 */
        require(early.dx > -6.5F && early.dx < 6.5F && near(late.dy - 8.0F * early.dy, 36.4F),
                "sparks stay inside the fan and gravity bends their path downward");
        tinted += early.tinted ? 1U : 0U;
        *left = *left || early.dx < -1.0F;
        *right = *right || early.dx > 1.0F;
    }
    return tinted;
}

static void verify_spark_spread(void)
{
    unsigned tinted = 0;
    bool left = false;
    bool right = false;
    for (uint32_t serial = 0; serial < 40; ++serial)
        tinted += verify_burst(serial, &left, &right);
    require(left && right && tinted > 40 && tinted < 180,
            "bursts spread to both sides and mix the two colors");
}

void run_caret_tests(void)
{
    verify_time_steps();
    verify_glide_ends();
    verify_glide_trail();
    verify_glide_track();
    verify_spark_life();
    verify_spark_spread();
}
