#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>
#include <assert.h>
#include "mkb_input.h"

static bool s_test_overlay_open = false;
static int  s_test_in_menu = 0;

bool overlay_is_open(void)
{
    return s_test_overlay_open;
}

static int test_menu_query(void)
{
    return s_test_in_menu;
}

int main(void)
{
    printf("--- Running Native MKB Aim & Menu Mode Tests ---\n");

    /* Enable MKB before the first mkb_enabled() call caches it */
#ifdef _WIN32
    _putenv("RECOMP_MKB=1");
#else
    setenv("RECOMP_MKB", "1", 1);
#endif

    /* 1. Zero motion produces zero deflection (no drift) */
    {
        SHORT ox = 999, oy = 999;
        mkb_aim_compute(0.0, 0.0, 1.0, 0.18, 1.0, &ox, &oy);
        assert(ox == 0 && oy == 0);
        printf("  [PASS] Zero input = exact zero deflection (zero drift)\n");
    }

    /* 2. Deadzone floor preserved at normal, low, and high sensitivity */
    {
        SHORT ox_norm = 0, ox_low = 0, ox_high = 0, oy = 0;
        double ax = 1.0 / 48.0;
        mkb_aim_compute(ax, 0.0, 1.0, 0.18, 1.0, &ox_norm, &oy);
        mkb_aim_compute(ax, 0.0, 0.3, 0.18, 1.0, &ox_low, &oy);
        mkb_aim_compute(ax, 0.0, 3.0, 0.18, 1.0, &ox_high, &oy);
        assert(ox_norm >= 5898 && oy == 0);
        assert(ox_low >= 5898 && ox_low < ox_norm);
        assert(ox_high > ox_norm && ox_high <= 32767);
        printf("  [PASS] Deadzone floor preserved across sens (low=%d norm=%d high=%d)\n",
               ox_low, ox_norm, ox_high);
    }

    /* 3. Full throw reaches 32767 and half throw lands cleanly between dz and max */
    {
        SHORT ox_half = 0, ox_full = 0, oy = 0;
        mkb_aim_compute(24.0 / 48.0, 0.0, 1.0, 0.18, 1.0, &ox_half, &oy);
        mkb_aim_compute(48.0 / 48.0, 0.0, 1.0, 0.18, 1.0, &ox_full, &oy);
        assert(ox_full == 32767);
        assert(ox_half >= 18500 && ox_half <= 20000);
        printf("  [PASS] Throw scaling: half=%d full=%d\n", ox_half, ox_full);
    }

    /* 4. Isotropic diagonal clamping (r > 1 normalizes by unclamped dir_r) */
    {
        SHORT ox = 0, oy = 0;
        mkb_aim_compute(2.0, 2.0, 1.0, 0.18, 1.0, &ox, &oy);
        assert(ox == oy);
        assert(ox >= 23000 && ox <= 23300); /* 32767 / sqrt(2) ~= 23170 */
        printf("  [PASS] Isotropic diagonal clamp: ox=%d oy=%d\n", ox, oy);
    }

    /* 5. Menu mode vs gameplay vs overlay cursor state machine */
    {
        mkb_set_menu_query(test_menu_query);
        mkb_feed_focus(1);

        /* Gameplay: relative mouse ON, custom cursor OFF */
        s_test_in_menu = 0;
        s_test_overlay_open = false;
        assert(mkb_is_active());
        assert(!mkb_is_in_menu());
        assert(mkb_wants_relative_mouse());
        assert(!mkb_wants_custom_cursor());

        /* In-game menu: relative mouse OFF, custom cursor ON */
        s_test_in_menu = 1;
        s_test_overlay_open = false;
        assert(mkb_is_in_menu());
        assert(!mkb_wants_relative_mouse());
        assert(mkb_wants_custom_cursor());

        /* Overlay open during gameplay: relative mouse OFF, custom cursor ON */
        s_test_in_menu = 0;
        s_test_overlay_open = true;
        assert(!mkb_wants_relative_mouse());
        assert(mkb_wants_custom_cursor());

        /* Unfocused: both OFF, and F9 must not toggle active state */
        mkb_feed_focus(0);
        assert(!mkb_wants_relative_mouse());
        assert(!mkb_wants_custom_cursor());
        mkb_feed_key(0x78 /* VK_F9 */, 1);
        mkb_feed_key(0x78 /* VK_F9 */, 0);
        assert(mkb_is_active());
        printf("  [PASS] Menu/gameplay/overlay/focus cursor state machine + F9 focus gate\n");
    }

    /* 6. Direct PC mouse look mode tests */
    {
        float yaw = 0.0f, pitch = 0.0f;
        double rem_x = 0.0, rem_y = 0.0;

        /* 6a. Enable/query direct aim toggle */
        mkb_set_direct_aim(1);
        assert(mkb_is_direct_aim() == 1);
        mkb_set_direct_aim(0);
        assert(mkb_is_direct_aim() == 0);
        mkb_set_direct_aim(1);
        assert(mkb_is_direct_aim() == 1);

        /* 6b. Zero input -> zero output & zero remainder */
        rem_x = 0.0; rem_y = 0.0;
        mkb_direct_aim_compute(0.0, 0.0, 1.0 / 60.0, 1.0, 1.0, 1.0, 0, 14,
                               &yaw, &pitch, &rem_x, &rem_y);
        assert(yaw == 0.0f && pitch == 0.0f && rem_x == 0.0 && rem_y == 0.0);

        /* 6c. Strictly linear sensitivity scaling (1.0 vs 2.5 vs 5.0, no 1.0 stick wall) */
        {
            float y1 = 0.0f, p1 = 0.0f, y2 = 0.0f, p2 = 0.0f, y5 = 0.0f, p5 = 0.0f;
            mkb_direct_aim_compute(40.0, -20.0, 1.0 / 60.0, 1.0, 1.0, 1.0, 0, 14,
                                   &y1, &p1, NULL, NULL);
            mkb_direct_aim_compute(40.0, -20.0, 1.0 / 60.0, 2.5, 1.0, 1.0, 0, 14,
                                   &y2, &p2, NULL, NULL);
            mkb_direct_aim_compute(40.0, -20.0, 1.0 / 60.0, 5.0, 1.0, 1.0, 0, 14,
                                   &y5, &p5, NULL, NULL);
            assert(y1 > 0.05f && y5 > 0.25f);
            assert(fabs((double)y2 - (double)y1 * 2.5) < 1e-3);
            assert(fabs((double)y5 - (double)y1 * 5.0) < 1e-3);
            assert(fabs((double)p2 - (double)p1 * 2.5) < 1e-3);
            assert(fabs((double)p5 - (double)p1 * 5.0) < 1e-3);
            printf("  [PASS] Direct aim linear sens scaling: 1x=%.3f 2.5x=%.3f 5x=%.3f\n",
                   y1, y2, y5);
        }

        /* 6d. Framerate independence: 150 counts @ 30Hz == 5 x 30 counts @ 150Hz */
        {
            float y30 = 0.0f, p30 = 0.0f, y150 = 0.0f, p150 = 0.0f;
            double rot30, rot150 = 0.0;
            int step;
            mkb_direct_aim_compute(150.0, 0.0, 1.0 / 30.0, 1.0, 1.0, 1.0, 0, 14,
                                   &y30, &p30, NULL, NULL);
            rot30 = (double)y30 * (1.0 / 30.0);
            for (step = 0; step < 5; step++) {
                mkb_direct_aim_compute(30.0, 0.0, 1.0 / 150.0, 1.0, 1.0, 1.0, 0, 14,
                                       &y150, &p150, NULL, NULL);
                rot150 += (double)y150 * (1.0 / 150.0);
            }
            assert(fabs(rot30 - rot150) < 1e-4);
            printf("  [PASS] Direct aim framerate independence: rot30=%.6f rot150=%.6f\n",
                   rot30, rot150);
        }

        /* 6e. Sign and Invert Y */
        {
            float y = 0.0f, p_norm = 0.0f, p_inv = 0.0f;
            mkb_direct_aim_compute(25.0, -15.0, 1.0 / 60.0, 1.0, 1.0, 1.0, 0, 14,
                                   &y, &p_norm, NULL, NULL);
            assert(y > 0.0f && p_norm > 0.0f);
            mkb_direct_aim_compute(25.0, -15.0, 1.0 / 60.0, 1.0, 1.0, 1.0, 1, 14,
                                   &y, &p_inv, NULL, NULL);
            assert(y > 0.0f && p_inv < 0.0f);
            assert(fabs((double)p_norm + (double)p_inv) < 1e-5);
            printf("  [PASS] Direct aim sign & invert_y: yaw=%.3f pitch=%.3f inv=%.3f\n",
                   y, p_norm, p_inv);
        }

        /* 6f. Extreme flick clamping + zero-loss remainder carry-over */
        {
            double dt = 1.0 / 150.0;
            double expected = 10000.0 * 0.000045;
            double total_rot = 0.0;
            int ticks = 0;
            rem_x = 0.0; rem_y = 0.0;
            mkb_direct_aim_compute(10000.0, 0.0, dt, 1.0, 1.0, 1.0, 0, 14,
                                   &yaw, &pitch, &rem_x, &rem_y);
            assert(fabs((double)yaw - 15.95) < 1e-3);
            assert(rem_x > 0.0);
            total_rot += (double)yaw * dt;
            while (rem_x > 0.0 && ticks < 200) {
                mkb_direct_aim_compute(0.0, 0.0, dt, 1.0, 1.0, 1.0, 0, 14,
                                       &yaw, &pitch, &rem_x, &rem_y);
                total_rot += (double)yaw * dt;
                ticks++;
            }
            assert(fabs(total_rot - expected) < 1e-3);
            assert(rem_x == 0.0);
            printf("  [PASS] Direct aim clamp + remainder carry-over: rot=%.6f exp=%.6f (%d extra ticks)\n",
                   total_rot, expected, ticks);
        }

        /* 6g. Tiny/zero dt safety: no NaN/Inf, preserves deltas in remainder */
        {
            rem_x = 0.0; rem_y = 0.0;
            mkb_direct_aim_compute(12.0, -7.0, 0.0, 1.0, 1.0, 1.0, 0, 14,
                                   &yaw, &pitch, &rem_x, &rem_y);
            assert(yaw == 0.0f && pitch == 0.0f);
            assert(rem_x == 12.0 && rem_y == -7.0);
            mkb_direct_aim_compute(0.0, 0.0, 1.0 / 60.0, 1.0, 1.0, 1.0, 0, 14,
                                   &yaw, &pitch, &rem_x, &rem_y);
            assert(yaw > 0.0f && pitch > 0.0f);
            assert(rem_x == 0.0 && rem_y == 0.0);
            printf("  [PASS] Direct aim zero-dt preservation\n");
        }

        /* 6h. full parameter scaling: halving full (14 -> 7) doubles yaw/pitch */
        {
            float y14 = 0.0f, p14 = 0.0f, y7 = 0.0f, p7 = 0.0f;
            mkb_direct_aim_compute(30.0, -15.0, 1.0 / 60.0, 1.0, 1.0, 1.0, 0, 14,
                                   &y14, &p14, NULL, NULL);
            mkb_direct_aim_compute(30.0, -15.0, 1.0 / 60.0, 1.0, 1.0, 1.0, 0, 7,
                                   &y7, &p7, NULL, NULL);
            assert(fabs((double)y7 - (double)y14 * 2.0) < 1e-4);
            assert(fabs((double)p7 - (double)p14 * 2.0) < 1e-4);
            printf("  [PASS] Direct aim full scaling: full14=%.3f full7=%.3f\n", y14, y7);
        }
    }

    printf("All Native MKB Aim & Menu Mode tests passed!\n");
    return 0;
}
