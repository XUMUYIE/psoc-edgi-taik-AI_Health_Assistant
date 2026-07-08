#include "battery_adc.h"

#include <rtdevice.h>
#include "drv_gpio.h"

#define BATTERY_ADC_DEV_NAME            "adc1"
#define BATTERY_ADC_CHANNEL             0
#define BATTERY_ADC_CTRL_PIN            GET_PIN(8, 4)
#define BATTERY_ADC_AVG_COUNT           12

static rt_adc_device_t s_adc_dev;
static rt_bool_t s_adc_ready;

static rt_int32_t battery_mv_from_adc_mv(rt_uint32_t adc_mv)
{
    static const rt_int32_t adc_table[] = {1286, 1543, 1586, 1629, 1671, 1714, 1800};
    static const rt_int32_t bat_table[] = {3000, 3600, 3700, 3800, 3900, 4000, 4200};
    int i;

    if (adc_mv <= (rt_uint32_t)adc_table[0])
    {
        return bat_table[0];
    }
    if (adc_mv >= (rt_uint32_t)adc_table[sizeof(adc_table) / sizeof(adc_table[0]) - 1])
    {
        return bat_table[sizeof(bat_table) / sizeof(bat_table[0]) - 1];
    }

    for (i = 1; i < (int)(sizeof(adc_table) / sizeof(adc_table[0])); i++)
    {
        if (adc_mv <= (rt_uint32_t)adc_table[i])
        {
            rt_int32_t adc0 = adc_table[i - 1];
            rt_int32_t adc1 = adc_table[i];
            rt_int32_t bat0 = bat_table[i - 1];
            rt_int32_t bat1 = bat_table[i];
            return bat0 + ((rt_int32_t)adc_mv - adc0) * (bat1 - bat0) / (adc1 - adc0);
        }
    }

    return 3800;
}

static rt_err_t battery_adc_init_if_needed(void)
{
    if (s_adc_ready)
    {
        return RT_EOK;
    }

    rt_pin_mode(BATTERY_ADC_CTRL_PIN, PIN_MODE_OUTPUT);
    rt_pin_write(BATTERY_ADC_CTRL_PIN, PIN_HIGH);
    rt_thread_mdelay(20);

    s_adc_dev = (rt_adc_device_t)rt_device_find(BATTERY_ADC_DEV_NAME);
    if (s_adc_dev == RT_NULL)
    {
        rt_kprintf("BAT: can't find %s\n", BATTERY_ADC_DEV_NAME);
        return -RT_ERROR;
    }

    if (rt_adc_enable(s_adc_dev, BATTERY_ADC_CHANNEL) != RT_EOK)
    {
        rt_kprintf("BAT: enable %s ch%d failed\n", BATTERY_ADC_DEV_NAME, BATTERY_ADC_CHANNEL);
        return -RT_ERROR;
    }

    s_adc_ready = RT_TRUE;
    return RT_EOK;
}

rt_err_t battery_adc_read_mv(rt_int32_t *battery_mv)
{
    rt_uint32_t sum = 0;
    rt_uint32_t adc_mv;
    int i;

    if (battery_mv == RT_NULL)
    {
        return -RT_EINVAL;
    }

    if (battery_adc_init_if_needed() != RT_EOK)
    {
        return -RT_ERROR;
    }

    for (i = 0; i < BATTERY_ADC_AVG_COUNT; i++)
    {
        sum += rt_adc_read(s_adc_dev, BATTERY_ADC_CHANNEL);
        rt_thread_mdelay(3);
    }

    adc_mv = sum / BATTERY_ADC_AVG_COUNT;
    *battery_mv = battery_mv_from_adc_mv(adc_mv);
    return RT_EOK;
}
