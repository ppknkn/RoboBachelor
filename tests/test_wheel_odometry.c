/* SPDX-License-Identifier: GPL-3.0-only */
/* Wheel odometry in state_estimator_update, compiled once per WHEEL_MOTOR_TYPE.
 * Positions are synthetic; whether a real DM-H3510 wraps at its range ends is not tested here. */
#include "state_estimator.h"
#include "bsp_dbus.h"
#include "bsp_imu.h"
#include "dm4310.h"
#include "wheel_motor.h"
#include "leg_kinematics.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
dbus_data_t g_rc;
imu_t imu;
dm4310_fb_t dm_fb[5];
jc_feedback_t g_motor_fb[7];
uint32_t HAL_GetTick(void) { return 0U; }
void leg_fk(float a, float b, leg_state_t *out) { (void)a; (void)b; memset(out, 0, sizeof *out); }
float dm_h3510_pos_range_deg(uint8_t id) { (void)id; return 2.0f * 12.5f * 57.29578f; }

#define M_PER_DEG (3.14159265f / 180.0f * 0.033f)
static float wrap(float deg, float range)
{
    while (deg >  0.5f * range) deg -= range;
    while (deg < -0.5f * range) deg += range;
    return deg;
}
/* Advance both wheels in small steps, reporting wrapped positions like the motor would. */
static void roll(float *l, float *r, float dl, float dr, int steps, float range)
{
    for (int i = 0; i < steps; ++i) {
        *l += dl / steps; *r += dr / steps;
        g_motor_fb[MOTOR_L_WHEEL].position = wrap(*l, range);
        g_motor_fb[MOTOR_R_WHEEL].position = wrap(*r, range);
        state_estimator_update(0.002f);
    }
}
int main(void)
{
    float range, thresh, l = 100.0f, r = -40.0f;
    wheel_motor_pos_wrap(MOTOR_L_WHEEL, &range, &thresh);
    g_motor_fb[MOTOR_L_WHEEL].position = l;      /* a non-zero start must not count as travel */
    g_motor_fb[MOTOR_R_WHEEL].position = r;
    state_estimator_update(0.002f);
    assert(fabsf(g_state.pos_x) < 1e-6f);
#if WHEEL_MOTOR_TYPE == WHEEL_MOTOR_DM_H3510
    /* Mirrored wheels: forward travel turns the left wheel positive and the right negative.
     * 3000 deg is more than two full position ranges, so both wheels wrap several times. */
    roll(&l, &r, 3000.0f, -3000.0f, 600, range);
    assert(fabsf(g_state.pos_x - 3000.0f * M_PER_DEG) < 2e-3f);
    roll(&l, &r, -4500.0f, 4500.0f, 900, range);              /* back past the start */
    assert(fabsf(g_state.pos_x + 1500.0f * M_PER_DEG) < 2e-3f);
    float before = g_state.pos_x;
    roll(&l, &r, 2000.0f, 2000.0f, 400, range);               /* turning on the spot is not travel */
    assert(fabsf(g_state.pos_x - before) < 2e-3f);
    /* Fastest case: no-load speed 1800 rpm seen every 4 ms is 43 deg per frame, far below the threshold. */
    assert(thresh > 10.0f * 43.2f);
    puts("wheel odometry (DM-H3510): travel across range wraps, reversal and turning passed (synthetic positions)");
#else
    /* Original JC behaviour is kept as it was: both accumulated positions are added. */
    roll(&l, &r, 3000.0f, 3000.0f, 600, range);
    assert(fabsf(g_state.pos_x - 3000.0f * M_PER_DEG) < 2e-3f);
    roll(&l, &r, 500.0f, -500.0f, 100, range);
    assert(fabsf(g_state.pos_x - 3000.0f * M_PER_DEG) < 2e-3f);
    puts("wheel odometry (JC): unchanged summing of both wheels passed (synthetic positions)");
#endif
    return 0;
}
