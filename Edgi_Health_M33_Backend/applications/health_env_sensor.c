#include "health_env_sensor.h"

#include <rtdevice.h>

#define AHT20_I2C_BUS_NAME              "i2c1"
#define AHT20_I2C_ADDR                  0x38

static struct rt_i2c_bus_device *s_aht20_bus;
static rt_bool_t s_aht20_ready;

static rt_err_t aht20_write(const rt_uint8_t *data, rt_uint16_t len)
{
    struct rt_i2c_msg msg;

    if (s_aht20_bus == RT_NULL)
    {
        return -RT_ERROR;
    }

    msg.addr = AHT20_I2C_ADDR;
    msg.flags = RT_I2C_WR;
    msg.buf = (rt_uint8_t *)data;
    msg.len = len;

    return (rt_i2c_transfer(s_aht20_bus, &msg, 1) == 1) ? RT_EOK : -RT_ERROR;
}

static rt_err_t aht20_read(rt_uint8_t *data, rt_uint16_t len)
{
    struct rt_i2c_msg msg;

    if (s_aht20_bus == RT_NULL)
    {
        return -RT_ERROR;
    }

    msg.addr = AHT20_I2C_ADDR;
    msg.flags = RT_I2C_RD;
    msg.buf = data;
    msg.len = len;

    return (rt_i2c_transfer(s_aht20_bus, &msg, 1) == 1) ? RT_EOK : -RT_ERROR;
}

static rt_err_t aht20_init_if_needed(void)
{
    rt_uint8_t status = 0;
    rt_uint8_t init_cmd[3] = {0xBE, 0x08, 0x00};

    if (s_aht20_ready)
    {
        return RT_EOK;
    }

    s_aht20_bus = (struct rt_i2c_bus_device *)rt_device_find(AHT20_I2C_BUS_NAME);
    if (s_aht20_bus == RT_NULL)
    {
        rt_kprintf("HEALTH: AHT20 bus %s not found\n", AHT20_I2C_BUS_NAME);
        return -RT_ERROR;
    }

    rt_thread_mdelay(40);
    if (aht20_read(&status, 1) != RT_EOK)
    {
        rt_kprintf("HEALTH: AHT20 no response on %s addr=0x%02x\n",
                   AHT20_I2C_BUS_NAME,
                   AHT20_I2C_ADDR);
        return -RT_ERROR;
    }

    if ((status & 0x18) != 0x18)
    {
        if (aht20_write(init_cmd, sizeof(init_cmd)) != RT_EOK)
        {
            return -RT_ERROR;
        }
        rt_thread_mdelay(20);
    }

    s_aht20_ready = RT_TRUE;
    rt_kprintf("HEALTH: AHT20 ready on %s status=0x%02x\n", AHT20_I2C_BUS_NAME, status);
    return RT_EOK;
}

rt_err_t health_env_sensor_read(rt_int32_t *temperature_c_x100, rt_int32_t *humidity_x100)
{
    rt_uint8_t cmd[3] = {0xAC, 0x33, 0x00};
    rt_uint8_t data[6];
    rt_uint32_t raw_humi;
    rt_uint32_t raw_temp;
    rt_int32_t temp;
    rt_int32_t humi;
    rt_int32_t retry;

    if (temperature_c_x100 == RT_NULL || humidity_x100 == RT_NULL)
    {
        return -RT_EINVAL;
    }

    if (aht20_init_if_needed() != RT_EOK)
    {
        return -RT_ERROR;
    }

    if (aht20_write(cmd, sizeof(cmd)) != RT_EOK)
    {
        s_aht20_ready = RT_FALSE;
        return -RT_ERROR;
    }

    for (retry = 0; retry < 10; retry++)
    {
        rt_thread_mdelay(10);
        if (aht20_read(data, sizeof(data)) != RT_EOK)
        {
            s_aht20_ready = RT_FALSE;
            return -RT_ERROR;
        }
        if ((data[0] & 0x80) == 0)
        {
            raw_humi = ((rt_uint32_t)data[1] << 12) |
                       ((rt_uint32_t)data[2] << 4) |
                       ((rt_uint32_t)data[3] >> 4);
            raw_temp = (((rt_uint32_t)data[3] & 0x0F) << 16) |
                       ((rt_uint32_t)data[4] << 8) |
                       data[5];

            humi = (rt_int32_t)((raw_humi * 10000ULL) >> 20);
            temp = (rt_int32_t)(((raw_temp * 20000ULL) >> 20) - 5000);

            if (humi < 0) humi = 0;
            if (humi > 10000) humi = 10000;

            *temperature_c_x100 = temp;
            *humidity_x100 = humi;
            return RT_EOK;
        }
    }

    return -RT_ETIMEOUT;
}
