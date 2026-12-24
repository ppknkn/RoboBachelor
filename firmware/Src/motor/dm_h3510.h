/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef __DM_H3510_H__
#define __DM_H3510_H__

#include "stm32f4xx_hal.h"
#include <stdint.h>

/*
 * 达妙 DM-H3510 轮毂电机 (MIT 模式，只用力矩前馈)。未经实物验证。
 * 协议依据：DM-H3510 V1.0 说明书与达妙开源上位机库 (DM_CAN.py)。
 *
 *   控制帧   StdId = 电机 CAN ID，8 字节：p_des16 | v_des12 | kp12 | kd12 | t_ff12
 *   反馈帧   StdId = Master ID，data[0] = ID | ERR<<4，随后 pos16 | vel12 | tor12 | T_MOS | T_Rotor
 *   读寄存器 StdId = 0x7FF，data = {ID_L, ID_H, 0x33, RID, 0,0,0,0}；
 *            回复走 Master ID，data = {ID_L, ID_H, 0x33, RID, 小端 4 字节}
 *
 * 电机端需用调试助手设置：CAN ID 5 (左轮) / 6 (右轮)，Master ID 0，1 Mbps，MIT 模式。
 */
#define DM_H3510_ID_L        5U
#define DM_H3510_ID_R        6U
#define DM_H3510_COUNT       2U
#define DM_H3510_MASTER_ID   0U

/* 量程默认值取自达妙开源库的 DMH3510 行；上电探测成功时改用电机寄存器里的实际值。 */
#define DM_H3510_P_MAX      12.5f   /* rad */
#define DM_H3510_V_MAX     280.0f   /* rad/s */
#define DM_H3510_T_MAX       1.0f   /* N·m；电机峰值力矩 0.45，额定 0.18 */
#define DM_H3510_KP_MAX    500.0f
#define DM_H3510_KD_MAX      5.0f

/* 方向：+1 或 -1，同时作用于力矩指令和位置/速度/力矩反馈。
 * 主循环沿用原 JC 轮毂的符号约定 (右轮指令与速度反馈取负)，实物转向相反时改这里。 */
#define DM_H3510_DIR_L       1
#define DM_H3510_DIR_R       1

#define DM_H3510_REG_TIMEOUT_MS  10U   /* 单次寄存器读取等待时间 */

/* 位置饱和判据：轮子在转 (|vel| 超过门限) 而位置原始值连续若干帧停在量程端点。
 * 位置若按回绕处理，转动时不可能连续停在端点。 */
#define DM_H3510_RAIL_VEL        1.0f  /* rad/s */
#define DM_H3510_RAIL_FRAMES     5U
#define DM_H3510_REG_RETRIES      3U

typedef enum {
    DM_H3510_PROBE_OK = 0,      /* 已读到 MIT 模式和合理量程，并采用电机的量程 */
    DM_H3510_PROBE_NO_REPLY,    /* 没有回复：沿用上面的默认量程 */
    DM_H3510_PROBE_NOT_MIT,     /* 电机不在 MIT 模式，力矩帧不会被执行 */
    DM_H3510_PROBE_BAD_RANGE    /* 读到的量程非有限或明显不合理 */
} dm_h3510_probe_t;

typedef struct {
    uint8_t err;      /* 0 失能, 1 使能, 8 过压, 9 欠压, 0xA 过流, 0xB MOS 过温,
                       * 0xC 线圈过温, 0xD 通讯丢失, 0xE 过载 */
    float   pos;      /* rad，已乘方向；范围 ±P_MAX */
    float   vel;      /* rad/s，已乘方向 */
    float   tor;      /* N·m，已乘方向 */
    uint8_t t_mos;    /* ℃ */
    uint8_t t_rotor;  /* ℃ */
    uint8_t pos_saturated;  /* 锁存：位置反馈在 ±P_MAX 处饱和而不是回绕，里程计不可信 */
} dm_h3510_fb_t;

extern dm_h3510_fb_t dm_h3510_fb[DM_H3510_COUNT];   /* [0] 左轮 ID5, [1] 右轮 ID6 */
extern int8_t dm_h3510_dir[DM_H3510_COUNT];

/* 恢复默认量程并清空反馈。 */
void dm_h3510_init(void);

/* 阻塞读取控制模式与 PMAX/VMAX/TMAX，最长约 REG_TIMEOUT_MS * REG_RETRIES。
 * 只应在电机使能之前、没有控制帧在发送时调用。 */
dm_h3510_probe_t dm_h3510_probe(uint8_t id);

/* 返回值只表示 CAN 入队结果，不代表电机确认。 */
HAL_StatusTypeDef dm_h3510_set_enabled_checked(uint8_t id, uint8_t enabled);
HAL_StatusTypeDef dm_h3510_set_torque_checked(uint8_t id, float torque_nm);

/* 在 CAN RX 中断中调用：StdId == Master ID 且 data[0] 低 4 位为 5 或 6 的 8 字节帧。
 * 同时更新 g_motor_fb[id] 的 position (deg) 与 velocity (rpm)，供原有估计器使用。 */
void dm_h3510_parse_rx(const uint8_t *data);

/* 位置反馈的回绕量程 (deg) = 2 * P_MAX。越过 ±P_MAX 时按回绕处理；说明书未写明，
 * 若实际是饱和，pos_saturated 会置位，需实测确认。 */
float dm_h3510_pos_range_deg(uint8_t id);
float dm_h3510_torque_limit(uint8_t id);

#endif /* __DM_H3510_H__ */
