#include "health_env_service.h"

#include "battery_adc.h"
#include "health_env_sensor.h"
#include "health_shared_data.h"

#define HEALTH_ENV_PERIOD_MS            1000
#define HEALTH_ENV_THREAD_STACK         2048
#define HEALTH_ENV_THREAD_PRIORITY      21
#define HEALTH_ENV_THREAD_TICK          10

static void health_env_thread_entry(void *parameter)
{
    rt_int32_t temp_x100;
    rt_int32_t humi_x100;
    rt_int32_t battery_mv;
    rt_uint32_t log_tick = 0;
    rt_bool_t env_valid = RT_FALSE;
    rt_bool_t battery_valid = RT_FALSE;

    RT_UNUSED(parameter);

    while (1)
    {
        if (health_env_sensor_read(&temp_x100, &humi_x100) == RT_EOK)
        {
            health_shared_update_env(temp_x100, humi_x100);
            env_valid = RT_TRUE;
        }

        if (battery_adc_read_mv(&battery_mv) == RT_EOK)
        {
            health_shared_update_battery(battery_mv);
            battery_valid = RT_TRUE;
        }

        if ((rt_tick_get_millisecond() - log_tick) >= 3000)
        {
            log_tick = rt_tick_get_millisecond();
            if (env_valid && battery_valid)
            {
                rt_kprintf("HEALTH: env %d.%02dC %d.%02d%%, bat %d.%03dV\n",
                           temp_x100 / 100,
                           temp_x100 < 0 ? -(temp_x100 % 100) : temp_x100 % 100,
                           humi_x100 / 100,
                           humi_x100 % 100,
                           battery_mv / 1000,
                           battery_mv % 1000);
            }
            else
            {
                rt_kprintf("HEALTH: waiting env=%d bat=%d\n", env_valid, battery_valid);
            }
        }

        rt_thread_mdelay(HEALTH_ENV_PERIOD_MS);
    }
}

rt_err_t health_env_service_start(void)
{
    rt_thread_t thread = rt_thread_create("health",
                                          health_env_thread_entry,
                                          RT_NULL,
                                          HEALTH_ENV_THREAD_STACK,
                                          HEALTH_ENV_THREAD_PRIORITY,
                                          HEALTH_ENV_THREAD_TICK);
    if (thread == RT_NULL)
    {
        return -RT_ERROR;
    }

    rt_thread_startup(thread);
    return RT_EOK;
}
