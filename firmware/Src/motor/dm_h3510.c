/* SPDX-License-Identifier: GPL-3.0-only */
#include "dm_h3510.h"
#include "bsp_can.h"   /* g_motor_fb：与 JC 轮毂共用的反馈结构 */
#include "can.h"
#include <math.h>
#include <string.h>

#define RID_CTRL_MODE  10U   /* uint32：1 = MIT */
#define RID_PMAX       21U   /* float */
#define RID_VMAX       22U
#define RID_TMAX       23U
#define CTRL_MODE_MIT   1U
#define REG_CAN_ID   0x7FFU
#define REG_READ      0x33U

#define RAD_TO_DEG    57.29578f
#define RADS_TO_RPM    9.549297f

dm_h3510_fb_t dm_h3510_fb[DM_H3510_COUNT];
int8_t dm_h3510_dir[DM_H3510_COUNT] = { DM_H3510_DIR_L, DM_H3510_DIR_R };

static float p_max[DM_H3510_COUNT];
static float v_max[DM_H3510_COUNT];
static float t_max[DM_H3510_COUNT];
static uint8_t rail_frames[DM_H3510_COUNT];

/* 寄存器读取：主循环置位等待项，RX 中断填入结果。 */
static volatile uint8_t  rd_id;      /* 0 表示没有读取在等待 */
static volatile uint8_t  rd_rid;
static volatile uint8_t  rd_done;
static volatile uint32_t rd_raw;

static int index_of(uint8_t id)
{
    return (id >= DM_H3510_ID_L && id <= DM_H3510_ID_R) ? (int)(id - DM_H3510_ID_L) : -1;
}

/* 线性映射到无符号整数，输入先限幅 (float_to_uint 本身不限幅会回绕)。 */
static uint16_t to_uint(float x, float lo, float hi, unsigned bits)
{
    if (x < lo) x = lo;
    if (x > hi) x = hi;
    return (uint16_t)((x - lo) * (float)((1U << bits) - 1U) / (hi - lo));
}

static float to_float(uint16_t raw, float lo, float hi, unsigned bits)
{
    return (float)raw * (hi - lo) / (float)((1U << bits) - 1U) + lo;
}

static HAL_StatusTypeDef send(uint32_t std_id, uint8_t *data)
{
    CAN_TxHeaderTypeDef hdr = {
        .StdId = std_id,
        .IDE   = CAN_ID_STD,
        .RTR   = CAN_RTR_DATA,
        .DLC   = 8,
    };
    uint32_t mailbox;
    return HAL_CAN_AddTxMessage(&hcan1, &hdr, data, &mailbox);
}

void dm_h3510_init(void)
{
    rd_id = 0;
    for (unsigned i = 0; i < DM_H3510_COUNT; ++i) {
        p_max[i] = DM_H3510_P_MAX;
        v_max[i] = DM_H3510_V_MAX;
        t_max[i] = DM_H3510_T_MAX;
    }
    memset(dm_h3510_fb, 0, sizeof dm_h3510_fb);
    memset(rail_frames, 0, sizeof rail_frames);
}

static HAL_StatusTypeDef read_reg(uint8_t id, uint8_t rid, uint32_t *raw)
{
    for (unsigned attempt = 0; attempt < DM_H3510_REG_RETRIES; ++attempt) {
        uint8_t data[8] = { id, 0x00, REG_READ, rid, 0, 0, 0, 0 };
        rd_done = 0;
        rd_rid = rid;
        rd_id = id;                       /* 最后写 ID：此后中断才会匹配回复 */
        if (send(REG_CAN_ID, data) == HAL_OK) {
            uint32_t t0 = HAL_GetTick();
            while ((HAL_GetTick() - t0) < DM_H3510_REG_TIMEOUT_MS) {
                if (rd_done) {
                    *raw = rd_raw;
                    return HAL_OK;
                }
            }
        }
        rd_id = 0;
    }
    return HAL_TIMEOUT;
}

static float raw_to_float(uint32_t raw)
{
    float f;
    memcpy(&f, &raw, sizeof f);
    return f;
}

static uint8_t range_ok(float x, float lo, float hi)
{
    return isfinite(x) && x >= lo && x <= hi;
}

dm_h3510_probe_t dm_h3510_probe(uint8_t id)
{
    int i = index_of(id);
    uint32_t raw;
    float p, v, t;
    if (i < 0) return DM_H3510_PROBE_NO_REPLY;

    if (read_reg(id, RID_CTRL_MODE, &raw) != HAL_OK) return DM_H3510_PROBE_NO_REPLY;
    if (raw != CTRL_MODE_MIT) return DM_H3510_PROBE_NOT_MIT;

    if (read_reg(id, RID_PMAX, &raw) != HAL_OK) return DM_H3510_PROBE_NO_REPLY;
    p = raw_to_float(raw);
    if (read_reg(id, RID_VMAX, &raw) != HAL_OK) return DM_H3510_PROBE_NO_REPLY;
    v = raw_to_float(raw);
    if (read_reg(id, RID_TMAX, &raw) != HAL_OK) return DM_H3510_PROBE_NO_REPLY;
    t = raw_to_float(raw);

    /* 只拦截明显错误的值；量程本身由调试助手决定。 */
    if (!range_ok(p, 1.0f, 1000.0f) || !range_ok(v, 10.0f, 5000.0f) || !range_ok(t, 0.1f, 100.0f))
        return DM_H3510_PROBE_BAD_RANGE;

    p_max[i] = p;
    v_max[i] = v;
    t_max[i] = t;
    return DM_H3510_PROBE_OK;
}

HAL_StatusTypeDef dm_h3510_set_enabled_checked(uint8_t id, uint8_t enabled)
{
    uint8_t data[8] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD };
    if (index_of(id) < 0) return HAL_ERROR;
    if (enabled) data[7] = 0xFC;
    return send(id, data);
}

HAL_StatusTypeDef dm_h3510_set_torque_checked(uint8_t id, float torque_nm)
{
    int i = index_of(id);
    uint8_t data[8];
    uint16_t p, v, t;
    if (i < 0) return HAL_ERROR;
    if (!isfinite(torque_nm)) torque_nm = 0.0f;

    /* kp = kd = 0：位置和速度目标不起作用，只有力矩前馈生效。 */
    p = to_uint(0.0f, -p_max[i], p_max[i], 16);
    v = to_uint(0.0f, -v_max[i], v_max[i], 12);
    t = to_uint((float)dm_h3510_dir[i] * torque_nm, -t_max[i], t_max[i], 12);

    data[0] = (uint8_t)(p >> 8);
    data[1] = (uint8_t)(p & 0xFF);
    data[2] = (uint8_t)(v >> 4);
    data[3] = (uint8_t)((v & 0xF) << 4);   /* kp 高 4 位 = 0 */
    data[4] = 0x00;                        /* kp 低 8 位 */
    data[5] = 0x00;                        /* kd 高 8 位 */
    data[6] = (uint8_t)(t >> 8);           /* kd 低 4 位 = 0 | t 高 4 位 */
    data[7] = (uint8_t)(t & 0xFF);
    return send(id, data);
}

void dm_h3510_parse_rx(const uint8_t *data)
{
    /* 寄存器回复：仅在有读取等待时按 {ID_L, ID_H, 0x33, RID} 匹配。
     * 探测发生在使能之前，此时电机不会发普通反馈帧，不会混淆。 */
    if (rd_id != 0U && data[0] == rd_id && data[1] == 0x00U &&
        data[2] == REG_READ && data[3] == rd_rid) {
        rd_raw = (uint32_t)data[4] | ((uint32_t)data[5] << 8) |
                 ((uint32_t)data[6] << 16) | ((uint32_t)data[7] << 24);
        rd_id = 0;
        rd_done = 1;
        return;
    }

    uint8_t id = data[0] & 0x0FU;
    int i = index_of(id);
    if (i < 0) return;

    uint16_t p_raw = (uint16_t)(((uint16_t)data[1] << 8) | data[2]);
    uint16_t v_raw = (uint16_t)(((uint16_t)data[3] << 4) | (data[4] >> 4));
    uint16_t t_raw = (uint16_t)(((uint16_t)(data[4] & 0x0FU) << 8) | data[5]);
    float dir = (float)dm_h3510_dir[i];

    dm_h3510_fb_t *fb = &dm_h3510_fb[i];
    fb->err     = data[0] >> 4;
    fb->pos     = dir * to_float(p_raw, -p_max[i], p_max[i], 16);
    fb->vel     = dir * to_float(v_raw, -v_max[i], v_max[i], 12);
    fb->tor     = dir * to_float(t_raw, -t_max[i], t_max[i], 12);
    fb->t_mos   = data[6];
    fb->t_rotor = data[7];

    if ((p_raw == 0U || p_raw == 0xFFFFU) && fabsf(fb->vel) > DM_H3510_RAIL_VEL) {
        if (++rail_frames[i] >= DM_H3510_RAIL_FRAMES) {
            rail_frames[i] = DM_H3510_RAIL_FRAMES;
            fb->pos_saturated = 1;
        }
    } else {
        rail_frames[i] = 0;
    }

    /* 换成原估计器使用的单位：位置 deg、速度 rpm。 */
    g_motor_fb[id].position = fb->pos * RAD_TO_DEG;
    g_motor_fb[id].velocity = fb->vel * RADS_TO_RPM;
    g_motor_fb[id].driver_temperature = (float)fb->t_mos;
    g_motor_fb[id].motor_temperature  = (float)fb->t_rotor;
    g_motor_fb[id].updated = 1;
}

float dm_h3510_pos_range_deg(uint8_t id)
{
    int i = index_of(id);
    return 2.0f * ((i < 0) ? DM_H3510_P_MAX : p_max[i]) * RAD_TO_DEG;
}

float dm_h3510_torque_limit(uint8_t id)
{
    int i = index_of(id);
    return (i < 0) ? DM_H3510_T_MAX : t_max[i];
}
