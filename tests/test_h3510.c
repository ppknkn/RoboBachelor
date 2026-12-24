/* SPDX-License-Identifier: GPL-3.0-only */
/* DM-H3510 driver against a mock CAN bus and a simulated register map.
 * Frame layouts follow the vendor manual; no motor was involved. */
#include "dm_h3510.h"
#include "bsp_can.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

CAN_HandleTypeDef hcan1;
jc_feedback_t g_motor_fb[7];

/* ---- mock HAL ---- */
static uint32_t tick;
uint32_t HAL_GetTick(void) { return tick++; }   /* advances so waits terminate */

static CAN_TxHeaderTypeDef sent_header;
static uint8_t sent_data[8];
static unsigned sent_count, reg_requests;
static HAL_StatusTypeDef enqueue_result = HAL_OK;

/* Simulated motor register map; reply_enabled=0 models an absent motor. */
static uint8_t reply_enabled, reply_wrong_rid;
static uint32_t reg_mode;
static float reg_pmax, reg_vmax, reg_tmax;

static void put_le(uint8_t *d, uint32_t v)
{ d[0] = (uint8_t)v; d[1] = (uint8_t)(v >> 8); d[2] = (uint8_t)(v >> 16); d[3] = (uint8_t)(v >> 24); }
static uint32_t float_bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

HAL_StatusTypeDef HAL_CAN_AddTxMessage(CAN_HandleTypeDef *can, CAN_TxHeaderTypeDef *header,
                                     uint8_t *data, uint32_t *mailbox)
{
    assert(can == &hcan1);
    if (enqueue_result != HAL_OK) return enqueue_result;
    sent_header = *header;
    memcpy(sent_data, data, 8);
    *mailbox = 0U;
    ++sent_count;
    if (header->StdId == 0x7FFU) {
        /* Register read request: {ID_L, ID_H, 0x33, RID, 0, 0, 0, 0}. */
        assert(header->DLC == 8 && data[1] == 0 && data[2] == 0x33);
        assert(data[4] == 0 && data[5] == 0 && data[6] == 0 && data[7] == 0);
        ++reg_requests;
        if (reply_enabled) {
            uint8_t reply[8] = { data[0], 0, 0x33, data[3], 0, 0, 0, 0 };
            if (reply_wrong_rid) reply[3] = 99;
            switch (data[3]) {
                case 10: put_le(&reply[4], reg_mode); break;
                case 21: put_le(&reply[4], float_bits(reg_pmax)); break;
                case 22: put_le(&reply[4], float_bits(reg_vmax)); break;
                case 23: put_le(&reply[4], float_bits(reg_tmax)); break;
                default: assert(!"unexpected register");
            }
            dm_h3510_parse_rx(reply);   /* as the RX interrupt would */
        }
    }
    return HAL_OK;
}

static void motor_registers(uint32_t mode, float p, float v, float t)
{ reply_enabled = 1; reply_wrong_rid = 0; reg_mode = mode; reg_pmax = p; reg_vmax = v; reg_tmax = t; }

static uint16_t sent_torque_raw(void) { return (uint16_t)(((sent_data[6] & 0x0F) << 8) | sent_data[7]); }

/* Build a feedback frame from raw field values. */
static void feedback(uint8_t id, uint8_t err, uint16_t p, uint16_t v, uint16_t t, uint8_t tm, uint8_t tr)
{
    uint8_t d[8] = { (uint8_t)(id | (err << 4)), (uint8_t)(p >> 8), (uint8_t)p, (uint8_t)(v >> 4),
                     (uint8_t)(((v & 0xF) << 4) | (t >> 8)), (uint8_t)t, tm, tr };
    dm_h3510_parse_rx(d);
}
static int near(float a, float b, float tol) { return fabsf(a - b) <= tol; }

int main(void)
{
    dm_h3510_init();

    /* ---- special frames ---- */
    assert(dm_h3510_set_enabled_checked(4, 1) == HAL_ERROR && dm_h3510_set_enabled_checked(7, 0) == HAL_ERROR);
    assert(dm_h3510_set_torque_checked(4, 0.1f) == HAL_ERROR && sent_count == 0);
    for (uint8_t id = 5; id <= 6; ++id) {
        assert(dm_h3510_set_enabled_checked(id, 1) == HAL_OK);
        assert(sent_header.StdId == id && sent_header.DLC == 8 && sent_header.IDE == CAN_ID_STD);
        for (unsigned i = 0; i < 7; ++i) assert(sent_data[i] == 0xFF);
        assert(sent_data[7] == 0xFC);
        assert(dm_h3510_set_enabled_checked(id, 0) == HAL_OK && sent_data[7] == 0xFD);
    }

    /* ---- MIT torque frame with default ranges (12.5 rad, 280 rad/s, 1 N·m) ---- */
    const uint8_t zero_torque[8] = {0x7F,0xFF, 0x7F,0xF0, 0x00, 0x00, 0x07,0xFF};
    assert(dm_h3510_set_torque_checked(5, 0.0f) == HAL_OK);
    assert(sent_header.StdId == 5 && memcmp(sent_data, zero_torque, 8) == 0);
    assert(dm_h3510_set_torque_checked(6, 0.25f) == HAL_OK);     /* (0.25+1)/2*4095 = 2559 */
    assert(sent_header.StdId == 6 && sent_torque_raw() == 2559);
    assert(memcmp(sent_data, zero_torque, 6) == 0 && (sent_data[6] & 0xF0) == 0);  /* kp = kd = 0 */
    assert(dm_h3510_set_torque_checked(5, -0.48f) == HAL_OK && sent_torque_raw() == 1064);
    /* Out-of-range and non-finite commands never wrap around. */
    assert(dm_h3510_set_torque_checked(5,  9.0f) == HAL_OK && sent_torque_raw() == 4095);
    assert(dm_h3510_set_torque_checked(5, -9.0f) == HAL_OK && sent_torque_raw() == 0);
    assert(dm_h3510_set_torque_checked(5, NAN) == HAL_OK && sent_torque_raw() == 2047);
    assert(dm_h3510_set_torque_checked(5, INFINITY) == HAL_OK && sent_torque_raw() == 2047);
    enqueue_result = HAL_BUSY;
    assert(dm_h3510_set_torque_checked(5, 0.1f) == HAL_BUSY && dm_h3510_set_enabled_checked(5, 0) == HAL_BUSY);
    enqueue_result = HAL_OK;

    /* ---- feedback: mid-scale is zero, full-scale is +range ---- */
    memset(g_motor_fb, 0, sizeof g_motor_fb);
    feedback(5, 1, 0x7FFF, 0x7FF, 0x7FF, 41, 37);
    assert(dm_h3510_fb[0].err == 1 && dm_h3510_fb[0].t_mos == 41 && dm_h3510_fb[0].t_rotor == 37);
    assert(near(dm_h3510_fb[0].pos, 0, 3e-4f) && near(dm_h3510_fb[0].vel, 0, 0.07f) && near(dm_h3510_fb[0].tor, 0, 3e-4f));
    assert(g_motor_fb[5].updated == 1 && g_motor_fb[6].updated == 0);
    feedback(6, 9, 0xFFFF, 0xFFF, 0xFFF, 0, 0);          /* under-voltage code, full scale */
    assert(dm_h3510_fb[1].err == 9);
    assert(near(dm_h3510_fb[1].pos, 12.5f, 1e-4f) && near(dm_h3510_fb[1].vel, 280.0f, 1e-3f) && near(dm_h3510_fb[1].tor, 1.0f, 1e-5f));
    assert(near(g_motor_fb[6].position, 716.197f, 0.01f));            /* 12.5 rad in degrees */
    assert(near(g_motor_fb[6].velocity, 2673.80f, 0.05f));            /* 280 rad/s in rpm */
    feedback(5, 1, 0x7FFF + 2621, 0x7FF + 183, 0x7FF, 0, 0);          /* +1 rad, +25 rad/s */
    assert(near(g_motor_fb[5].position, 57.30f, 0.05f) && near(g_motor_fb[5].velocity, 238.9f, 1.0f));
    feedback(4, 1, 0, 0, 0, 0, 0);                                    /* other IDs are ignored */
    feedback(7, 1, 0, 0, 0, 0, 0);
    assert(near(g_motor_fb[5].position, 57.30f, 0.05f));
    assert(near(dm_h3510_pos_range_deg(5), 1432.39f, 0.01f));

    /* ---- saturation flag: moving while the raw position sits on a range end ---- */
    assert(dm_h3510_fb[0].pos_saturated == 0);
    for (unsigned i = 0; i < 20; ++i) feedback(5, 1, 0xFFFF, 0x7FF, 0x7FF, 0, 0);       /* parked on the end */
    for (unsigned i = 0; i < 20; ++i) feedback(5, 1, i % 2 ? 0x0003 : 0xFFFC, 0x7FF + 183, 0x7FF, 0, 0);  /* wrapping */
    for (unsigned i = 0; i < DM_H3510_RAIL_FRAMES - 1; ++i) feedback(5, 1, 0xFFFF, 0x7FF + 183, 0x7FF, 0, 0);
    feedback(5, 1, 0xFFF0, 0x7FF + 183, 0x7FF, 0, 0);                                    /* streak broken */
    for (unsigned i = 0; i < DM_H3510_RAIL_FRAMES - 1; ++i) feedback(5, 1, 0xFFFF, 0x7FF + 183, 0x7FF, 0, 0);
    assert(dm_h3510_fb[0].pos_saturated == 0);
    feedback(5, 1, 0xFFFF, 0x7FF + 183, 0x7FF, 0, 0);
    assert(dm_h3510_fb[0].pos_saturated == 1 && dm_h3510_fb[1].pos_saturated == 0);
    feedback(5, 1, 0x7FFF, 0x7FF, 0x7FF, 0, 0);                                          /* latched */
    assert(dm_h3510_fb[0].pos_saturated == 1);
    for (unsigned i = 0; i < DM_H3510_RAIL_FRAMES; ++i) feedback(6, 1, 0x0000, 0x7FF - 183, 0x7FF, 0, 0);
    assert(dm_h3510_fb[1].pos_saturated == 1);
    dm_h3510_init();
    assert(dm_h3510_fb[0].pos_saturated == 0 && dm_h3510_fb[1].pos_saturated == 0);
    feedback(5, 1, 0x7FFF + 2621, 0x7FF + 183, 0x7FF, 0, 0);

    /* ---- direction flips command and feedback together ---- */
    dm_h3510_dir[1] = -1;
    assert(dm_h3510_set_torque_checked(6, 0.25f) == HAL_OK && sent_torque_raw() == 1535);  /* -0.25 */
    feedback(6, 1, 0x7FFF + 2621, 0x7FF + 183, 0x7FF + 1023, 0, 0);
    assert(near(g_motor_fb[6].position, -57.30f, 0.05f) && near(g_motor_fb[6].velocity, -238.9f, 1.0f));
    assert(near(dm_h3510_fb[1].tor, -0.5f, 1e-3f));
    dm_h3510_dir[1] = 1;

    /* ---- probe: motor answers with its own ranges, which are adopted ---- */
    motor_registers(1, 12.5f, 200.0f, 2.0f);
    reg_requests = 0;
    assert(dm_h3510_probe(6) == DM_H3510_PROBE_OK && reg_requests == 4);
    assert(sent_header.StdId == 0x7FFU && sent_data[0] == 6 && sent_data[3] == 23);
    assert(near(dm_h3510_torque_limit(6), 2.0f, 0) && near(dm_h3510_torque_limit(5), 1.0f, 0));
    assert(dm_h3510_set_torque_checked(6, 1.0f) == HAL_OK && sent_torque_raw() == 3071);  /* (1+2)/4*4095 */
    assert(dm_h3510_set_torque_checked(5, 1.0f) == HAL_OK && sent_torque_raw() == 4095);  /* other wheel unchanged */
    feedback(6, 1, 0x7FFF, 0xFFF, 0xFFF, 0, 0);
    assert(near(dm_h3510_fb[1].vel, 200.0f, 1e-3f) && near(dm_h3510_fb[1].tor, 2.0f, 1e-5f));

    /* ---- probe failures keep the previous ranges ---- */
    dm_h3510_init();
    reply_enabled = 0; reg_requests = 0;
    assert(dm_h3510_probe(5) == DM_H3510_PROBE_NO_REPLY && reg_requests == DM_H3510_REG_RETRIES);
    motor_registers(1, 12.5f, 280.0f, 1.0f); reply_wrong_rid = 1;       /* mismatched reply is not accepted */
    assert(dm_h3510_probe(5) == DM_H3510_PROBE_NO_REPLY);
    motor_registers(3, 12.5f, 280.0f, 3.0f);                            /* velocity mode */
    assert(dm_h3510_probe(5) == DM_H3510_PROBE_NOT_MIT);
    const float bad_tmax[] = {0.0f, -1.0f, 1000.0f, NAN, INFINITY};
    for (unsigned i = 0; i < sizeof bad_tmax / sizeof bad_tmax[0]; ++i) {
        motor_registers(1, 12.5f, 280.0f, bad_tmax[i]);
        assert(dm_h3510_probe(5) == DM_H3510_PROBE_BAD_RANGE);
    }
    motor_registers(1, 0.0f, 280.0f, 1.0f);
    assert(dm_h3510_probe(5) == DM_H3510_PROBE_BAD_RANGE);
    motor_registers(1, 12.5f, 0.5f, 1.0f);
    assert(dm_h3510_probe(5) == DM_H3510_PROBE_BAD_RANGE);
    assert(near(dm_h3510_torque_limit(5), DM_H3510_T_MAX, 0));
    enqueue_result = HAL_BUSY;                                          /* bus cannot queue the request */
    assert(dm_h3510_probe(5) == DM_H3510_PROBE_NO_REPLY);
    enqueue_result = HAL_OK;
    assert(dm_h3510_probe(4) == DM_H3510_PROBE_NO_REPLY);

    /* After a probe has given up (last request: wheel 5, register 10), a feedback frame whose
     * bytes happen to look like that register reply is still parsed as feedback. */
    const uint8_t lookalike[8] = {0x05, 0x00, 0x33, 10, 0, 0, 0, 0};
    g_motor_fb[5].updated = 0;
    dm_h3510_parse_rx(lookalike);
    assert(g_motor_fb[5].updated == 1 && dm_h3510_fb[0].err == 0);
    assert(near(dm_h3510_fb[0].pos, -12.5f + 0x0033 * 25.0f / 65535.0f, 1e-4f));

    puts("DM-H3510: frames, clamping, feedback scaling, saturation flag, direction and register probe passed (mock CAN only)");
    return 0;
}
