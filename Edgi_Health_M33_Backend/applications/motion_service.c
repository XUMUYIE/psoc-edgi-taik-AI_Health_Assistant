#include "motion_service.h"

#include <rtdevice.h>

#include "health_shared_data.h"

#define LSM6DS3_I2C_BUS_NAME            "i2c0"
#define LSM6DS3_I2C_ADDR                0x6A
#define LSM6DS3_REG_WHO_AM_I            0x0F
#define LSM6DS3_REG_CTRL1_XL            0x10
#define LSM6DS3_REG_CTRL3_C             0x12
#define LSM6DS3_REG_OUTX_L_XL           0x28
#define LSM6DS3_WHO_AM_I                0x6A
#define LSM6DS3_THREAD_STACK            1536
#define LSM6DS3_THREAD_PRIORITY         22
#define LSM6DS3_THREAD_TICK             10
#define LSM6DS3_PERIOD_MS               200

static struct rt_i2c_bus_device *s_lsm6ds3_bus;

static rt_err_t lsm6ds3_write_reg(rt_uint8_t reg, rt_uint8_t value)
{
    rt_uint8_t data[2] = {reg, value};
    struct rt_i2c_msg msg;

    if (s_lsm6ds3_bus == RT_NULL)
    {
        return -RT_ERROR;
    }

    msg.addr = LSM6DS3_I2C_ADDR;
    msg.flags = RT_I2C_WR;
    msg.buf = data;
    msg.len = sizeof(data);

    return (rt_i2c_transfer(s_lsm6ds3_bus, &msg, 1) == 1) ? RT_EOK : -RT_ERROR;
}

static rt_err_t lsm6ds3_read_regs(rt_uint8_t reg, rt_uint8_t *data, rt_uint16_t len)
{
    struct rt_i2c_msg msgs[2];

    if (s_lsm6ds3_bus == RT_NULL || data == RT_NULL || len == 0)
    {
        return -RT_ERROR;
    }

    msgs[0].addr = LSM6DS3_I2C_ADDR;
    msgs[0].flags = RT_I2C_WR;
    msgs[0].buf = &reg;
    msgs[0].len = 1;

    msgs[1].addr = LSM6DS3_I2C_ADDR;
    msgs[1].flags = RT_I2C_RD;
    msgs[1].buf = data;
    msgs[1].len = len;

    return (rt_i2c_transfer(s_lsm6ds3_bus, msgs, 2) == 2) ? RT_EOK : -RT_ERROR;
}

static rt_err_t lsm6ds3_init(void)
{
    rt_uint8_t whoami = 0;

    s_lsm6ds3_bus = (struct rt_i2c_bus_device *)rt_device_find(LSM6DS3_I2C_BUS_NAME);
    if (s_lsm6ds3_bus == RT_NULL)
    {
        rt_kprintf("MOTION: %s not found\n", LSM6DS3_I2C_BUS_NAME);
        return -RT_ENOSYS;
    }

    if (lsm6ds3_read_regs(LSM6DS3_REG_WHO_AM_I, &whoami, 1) != RT_EOK || whoami != LSM6DS3_WHO_AM_I)
    {
        rt_kprintf("MOTION: LSM6DS3TR probe failed whoami=0x%02x\n", whoami);
        return -RT_ERROR;
    }

    if (lsm6ds3_write_reg(LSM6DS3_REG_CTRL3_C, 0x44) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (lsm6ds3_write_reg(LSM6DS3_REG_CTRL1_XL, 0x40) != RT_EOK)
    {
        return -RT_ERROR;
    }

    rt_kprintf("MOTION: LSM6DS3TR ready on %s addr=0x%02x\n",
               LSM6DS3_I2C_BUS_NAME,
               LSM6DS3_I2C_ADDR);
    return RT_EOK;
}

static rt_err_t lsm6ds3_read_acc(rt_int32_t *x_mg, rt_int32_t *y_mg, rt_int32_t *z_mg)
{
    rt_uint8_t data[6];
    rt_int16_t raw_x;
    rt_int16_t raw_y;
    rt_int16_t raw_z;

    if (x_mg == RT_NULL || y_mg == RT_NULL || z_mg == RT_NULL)
    {
        return -RT_ERROR;
    }

    if (lsm6ds3_read_regs(LSM6DS3_REG_OUTX_L_XL, data, sizeof(data)) != RT_EOK)
    {
        return -RT_ERROR;
    }

    raw_x = (rt_int16_t)((rt_uint16_t)data[1] << 8 | data[0]);
    raw_y = (rt_int16_t)((rt_uint16_t)data[3] << 8 | data[2]);
    raw_z = (rt_int16_t)((rt_uint16_t)data[5] << 8 | data[4]);

    *x_mg = ((rt_int32_t)raw_x * 61) / 1000;
    *y_mg = ((rt_int32_t)raw_y * 61) / 1000;
    *z_mg = ((rt_int32_t)raw_z * 61) / 1000;

    return RT_EOK;
}

static void motion_thread_entry(void *parameter)
{
    rt_int32_t x_mg;
    rt_int32_t y_mg;
    rt_int32_t z_mg;
    rt_uint32_t last_log_ms = 0;

    RT_UNUSED(parameter);

    while (lsm6ds3_init() != RT_EOK)
    {
        rt_thread_mdelay(1000);
    }

    while (1)
    {
        if (lsm6ds3_read_acc(&x_mg, &y_mg, &z_mg) == RT_EOK)
        {
            health_shared_update_acc(x_mg, y_mg, z_mg);

            if (rt_tick_get_millisecond() - last_log_ms >= 5000)
            {
                last_log_ms = rt_tick_get_millisecond();
                rt_kprintf("MOTION: acc x=%dmg y=%dmg z=%dmg\n", x_mg, y_mg, z_mg);
            }
        }

        rt_thread_mdelay(LSM6DS3_PERIOD_MS);
    }
}

rt_err_t motion_service_start(void)
{
    rt_thread_t thread = rt_thread_create("motion",
                                          motion_thread_entry,
                                          RT_NULL,
                                          LSM6DS3_THREAD_STACK,
                                          LSM6DS3_THREAD_PRIORITY,
                                          LSM6DS3_THREAD_TICK);
    if (thread == RT_NULL)
    {
        return -RT_ERROR;
    }

    rt_thread_startup(thread);
    return RT_EOK;
}
