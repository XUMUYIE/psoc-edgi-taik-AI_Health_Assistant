#include "health_shared_data.h"

#include <stdint.h>

static volatile health_shared_data_t g_health_shared
    __attribute__((section(".cy_shared_socmem"), used, aligned(32)));

static rt_mutex_t s_health_shared_lock;

static void health_shared_cache_clean(void)
{
#if defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
    uintptr_t start = (uintptr_t)&g_health_shared;
    uintptr_t end = start + sizeof(g_health_shared);
    start &= ~(uintptr_t)31U;
    end = (end + 31U) & ~(uintptr_t)31U;
    SCB_CleanDCache_by_Addr((uint32_t *)start, (int32_t)(end - start));
#endif
}

static void health_shared_begin_write(void)
{
    g_health_shared.seq++;
    if ((g_health_shared.seq & 1U) == 0U)
    {
        g_health_shared.seq++;
    }
}

static void health_shared_end_write(void)
{
    g_health_shared.magic = HEALTH_SHARED_MAGIC;
    g_health_shared.version = HEALTH_SHARED_VERSION;
    g_health_shared.updated_ms = rt_tick_get_millisecond();
    g_health_shared.seq++;
    if (g_health_shared.seq & 1U)
    {
        g_health_shared.seq++;
    }
    health_shared_cache_clean();
}

static void health_shared_lock(void)
{
    if (s_health_shared_lock != RT_NULL)
    {
        rt_mutex_take(s_health_shared_lock, RT_WAITING_FOREVER);
    }
}

static void health_shared_unlock(void)
{
    if (s_health_shared_lock != RT_NULL)
    {
        rt_mutex_release(s_health_shared_lock);
    }
}

void health_shared_init(void)
{
    s_health_shared_lock = rt_mutex_create("hshare", RT_IPC_FLAG_PRIO);

    g_health_shared.magic = HEALTH_SHARED_MAGIC;
    g_health_shared.version = HEALTH_SHARED_VERSION;
    g_health_shared.seq = 0;
    g_health_shared.updated_ms = rt_tick_get_millisecond();
    g_health_shared.valid_flags = 0;
    g_health_shared.temperature_c_x100 = 0;
    g_health_shared.humidity_x100 = 0;
    g_health_shared.battery_mv = 0;
    g_health_shared.heart_rate_bpm = 0;
    g_health_shared.spo2_pct = 0;
    g_health_shared.hr_spo2_updated_ms = 0;
    g_health_shared.acc_x_mg = 0;
    g_health_shared.acc_y_mg = 0;
    g_health_shared.acc_z_mg = 0;
    health_shared_cache_clean();

    rt_kprintf("HEALTH: shared ready at 0x%08x\n", (rt_uint32_t)&g_health_shared);
}

void health_shared_update_env(rt_int32_t temperature_c_x100, rt_int32_t humidity_x100)
{
    health_shared_lock();
    health_shared_begin_write();
    g_health_shared.temperature_c_x100 = temperature_c_x100;
    g_health_shared.humidity_x100 = humidity_x100;
    g_health_shared.valid_flags |= HEALTH_SHARED_VALID_ENV;
    health_shared_end_write();
    health_shared_unlock();
}

void health_shared_update_battery(rt_int32_t battery_mv)
{
    health_shared_lock();
    health_shared_begin_write();
    g_health_shared.battery_mv = battery_mv;
    g_health_shared.valid_flags |= HEALTH_SHARED_VALID_BATTERY;
    health_shared_end_write();
    health_shared_unlock();
}

void health_shared_update_hr_spo2(rt_int32_t heart_rate_bpm, rt_int32_t spo2_pct)
{
    health_shared_lock();
    health_shared_begin_write();
    g_health_shared.heart_rate_bpm = heart_rate_bpm;
    g_health_shared.spo2_pct = spo2_pct;
    g_health_shared.hr_spo2_updated_ms = rt_tick_get_millisecond();
    g_health_shared.valid_flags |= HEALTH_SHARED_VALID_HR_SPO2;
    health_shared_end_write();
    health_shared_unlock();
}

void health_shared_clear_hr_spo2(void)
{
    health_shared_lock();
    health_shared_begin_write();
    g_health_shared.heart_rate_bpm = 0;
    g_health_shared.spo2_pct = 0;
    g_health_shared.hr_spo2_updated_ms = 0;
    g_health_shared.valid_flags &= ~HEALTH_SHARED_VALID_HR_SPO2;
    health_shared_end_write();
    health_shared_unlock();
}

void health_shared_update_acc(rt_int32_t acc_x_mg, rt_int32_t acc_y_mg, rt_int32_t acc_z_mg)
{
    health_shared_lock();
    health_shared_begin_write();
    g_health_shared.acc_x_mg = acc_x_mg;
    g_health_shared.acc_y_mg = acc_y_mg;
    g_health_shared.acc_z_mg = acc_z_mg;
    g_health_shared.valid_flags |= HEALTH_SHARED_VALID_ACC;
    health_shared_end_write();
    health_shared_unlock();
}
