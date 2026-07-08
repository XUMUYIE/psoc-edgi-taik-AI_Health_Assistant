#ifndef HEALTH_SHARED_DATA_H
#define HEALTH_SHARED_DATA_H

#include <rtthread.h>

#define HEALTH_SHARED_ADDR              (0x261C0000UL)
#define HEALTH_SHARED_MAGIC             (0x48544C48UL)
#define HEALTH_SHARED_VERSION           (2U)

#define HEALTH_SHARED_VALID_ENV         (1UL << 0)
#define HEALTH_SHARED_VALID_BATTERY     (1UL << 1)
#define HEALTH_SHARED_VALID_HR_SPO2     (1UL << 2)
#define HEALTH_SHARED_VALID_ACC         (1UL << 3)

typedef struct
{
    rt_uint32_t magic;
    rt_uint32_t version;
    rt_uint32_t seq;
    rt_uint32_t updated_ms;
    rt_uint32_t valid_flags;
    rt_int32_t temperature_c_x100;
    rt_int32_t humidity_x100;
    rt_int32_t battery_mv;
    rt_int32_t heart_rate_bpm;
    rt_int32_t spo2_pct;
    rt_uint32_t hr_spo2_updated_ms;
    rt_int32_t acc_x_mg;
    rt_int32_t acc_y_mg;
    rt_int32_t acc_z_mg;
} health_shared_data_t;

void health_shared_init(void);
void health_shared_update_env(rt_int32_t temperature_c_x100, rt_int32_t humidity_x100);
void health_shared_update_battery(rt_int32_t battery_mv);
void health_shared_update_hr_spo2(rt_int32_t heart_rate_bpm, rt_int32_t spo2_pct);
void health_shared_clear_hr_spo2(void);
void health_shared_update_acc(rt_int32_t acc_x_mg, rt_int32_t acc_y_mg, rt_int32_t acc_z_mg);

#endif
