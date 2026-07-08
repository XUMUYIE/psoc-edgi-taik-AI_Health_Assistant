#include "max30102_port.h"

#include <rtdevice.h>

static struct rt_i2c_bus_device *max30102_bus;

static rt_err_t max30102_write_reg(rt_uint8_t reg, rt_uint8_t value)
{
    rt_uint8_t data[2] = {reg, value};
    struct rt_i2c_msg msg;

    if (max30102_bus == RT_NULL)
    {
        return -RT_ERROR;
    }

    msg.addr = MAX30102_I2C_ADDR;
    msg.flags = RT_I2C_WR;
    msg.buf = data;
    msg.len = sizeof(data);

    return (rt_i2c_transfer(max30102_bus, &msg, 1) == 1) ? RT_EOK : -RT_ERROR;
}

static rt_err_t max30102_read_regs(rt_uint8_t reg, rt_uint8_t *data, rt_uint16_t len)
{
    struct rt_i2c_msg msgs[2];

    if (max30102_bus == RT_NULL || data == RT_NULL || len == 0)
    {
        return -RT_ERROR;
    }

    msgs[0].addr = MAX30102_I2C_ADDR;
    msgs[0].flags = RT_I2C_WR;
    msgs[0].buf = &reg;
    msgs[0].len = 1;

    msgs[1].addr = MAX30102_I2C_ADDR;
    msgs[1].flags = RT_I2C_RD;
    msgs[1].buf = data;
    msgs[1].len = len;

    return (rt_i2c_transfer(max30102_bus, msgs, 2) == 2) ? RT_EOK : -RT_ERROR;
}

rt_err_t max30102_read_part_id(rt_uint8_t *part_id)
{
    return max30102_read_regs(MAX30102_REG_PART_ID, part_id, 1);
}

rt_err_t max30102_probe(const char *bus_name, rt_uint8_t *part_id)
{
    rt_uint8_t id = 0;
    struct rt_i2c_bus_device *old_bus = max30102_bus;
    rt_err_t result;

    if (bus_name == RT_NULL)
    {
        bus_name = MAX30102_I2C_BUS_NAME;
    }

    max30102_bus = (struct rt_i2c_bus_device *)rt_device_find(bus_name);
    if (max30102_bus == RT_NULL)
    {
        if (part_id != RT_NULL)
        {
            *part_id = 0;
        }
        max30102_bus = old_bus;
        return -RT_ENOSYS;
    }

    result = max30102_read_part_id(&id);
    if (part_id != RT_NULL)
    {
        *part_id = (result == RT_EOK) ? id : 0;
    }

    if (result != RT_EOK)
    {
        max30102_bus = old_bus;
    }

    return result;
}

static rt_err_t max30102_reset(void)
{
    rt_uint8_t mode = 0x40;
    rt_tick_t start_tick;

    if (max30102_write_reg(MAX30102_REG_MODE_CONFIG, mode) != RT_EOK)
    {
        return -RT_ERROR;
    }

    start_tick = rt_tick_get();
    do
    {
        rt_thread_mdelay(10);
        if (max30102_read_regs(MAX30102_REG_MODE_CONFIG, &mode, 1) != RT_EOK)
        {
            return -RT_ERROR;
        }
    } while ((mode & 0x40) && (rt_tick_get() - start_tick < rt_tick_from_millisecond(100)));

    return (mode & 0x40) ? -RT_ETIMEOUT : RT_EOK;
}

static rt_err_t max30102_apply_config(rt_bool_t flush_fifo)
{
    if (max30102_write_reg(MAX30102_REG_INTR_ENABLE_1, 0xC0) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_write_reg(MAX30102_REG_INTR_ENABLE_2, 0x00) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (flush_fifo && max30102_flush_fifo() != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_write_reg(MAX30102_REG_FIFO_CONFIG, 0x1F) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_write_reg(MAX30102_REG_SPO2_CONFIG, 0x27) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_write_reg(MAX30102_REG_LED1_PA, 0x5F) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_write_reg(MAX30102_REG_LED2_PA, 0x5F) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_write_reg(MAX30102_REG_PILOT_PA, 0x5F) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_write_reg(MAX30102_REG_MODE_CONFIG, 0x03) != RT_EOK)
    {
        return -RT_ERROR;
    }

    return RT_EOK;
}

rt_err_t max30102_flush_fifo(void)
{
    if (max30102_write_reg(MAX30102_REG_FIFO_WR_PTR, 0x00) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_write_reg(MAX30102_REG_FIFO_RD_PTR, 0x00) != RT_EOK)
    {
        return -RT_ERROR;
    }

    return RT_EOK;
}

rt_err_t max30102_read_runtime(rt_uint8_t *mode, rt_uint8_t *led1, rt_uint8_t *led2)
{
    rt_uint8_t value;

    if (mode == RT_NULL || led1 == RT_NULL || led2 == RT_NULL)
    {
        return -RT_ERROR;
    }

    if (max30102_read_regs(MAX30102_REG_MODE_CONFIG, &value, 1) != RT_EOK)
    {
        return -RT_ERROR;
    }
    *mode = value;

    if (max30102_read_regs(MAX30102_REG_LED1_PA, &value, 1) != RT_EOK)
    {
        return -RT_ERROR;
    }
    *led1 = value;

    if (max30102_read_regs(MAX30102_REG_LED2_PA, &value, 1) != RT_EOK)
    {
        return -RT_ERROR;
    }
    *led2 = value;

    return RT_EOK;
}

rt_err_t max30102_read_fifo_state(rt_uint8_t *wr_ptr, rt_uint8_t *rd_ptr, rt_uint8_t *overflow)
{
    rt_uint8_t wr;
    rt_uint8_t rd;
    rt_uint8_t ovf;

    if (wr_ptr == RT_NULL || rd_ptr == RT_NULL || overflow == RT_NULL)
    {
        return -RT_ERROR;
    }

    if (max30102_read_regs(MAX30102_REG_FIFO_WR_PTR, &wr, 1) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_read_regs(MAX30102_REG_FIFO_RD_PTR, &rd, 1) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_read_regs(MAX30102_REG_OVF_COUNTER, &ovf, 1) != RT_EOK)
    {
        return -RT_ERROR;
    }

    *wr_ptr = wr;
    *rd_ptr = rd;
    *overflow = ovf;
    return RT_EOK;
}

rt_err_t max30102_ensure_running(void)
{
    rt_uint8_t mode;
    rt_uint8_t led1;
    rt_uint8_t led2;

    if (max30102_read_runtime(&mode, &led1, &led2) != RT_EOK)
    {
        return -RT_ERROR;
    }

    if ((mode & 0x40) || (mode & 0x07) != 0x03 || led1 == 0 || led2 == 0)
    {
        return max30102_apply_config(RT_TRUE);
    }

    return RT_EOK;
}

rt_err_t max30102_init(const char *bus_name)
{
    rt_uint8_t part_id = 0;

    if (bus_name == RT_NULL)
    {
        bus_name = MAX30102_I2C_BUS_NAME;
    }

    if (max30102_probe(bus_name, &part_id) != RT_EOK)
    {
        return -RT_ERROR;
    }

    if (part_id != 0x15)
    {
        /* rt_kprintf("MAX30102: unexpected part id, continue anyway\n"); */
    }

    if (max30102_reset() != RT_EOK)
    {
        /* rt_kprintf("MAX30102: reset timeout\n"); */
        return -RT_ERROR;
    }

    if (max30102_apply_config(RT_TRUE) != RT_EOK)
    {
        return -RT_ERROR;
    }

    (void)max30102_read_regs(MAX30102_REG_INTR_STATUS_1, &part_id, 1);
    (void)max30102_read_regs(MAX30102_REG_INTR_STATUS_2, &part_id, 1);

    /* rt_kprintf("MAX30102: init done\n"); */
    return RT_EOK;
}

rt_err_t max30102_get_sample_count(rt_uint8_t *count)
{
    rt_uint8_t wr_ptr;
    rt_uint8_t rd_ptr;
    rt_uint8_t overflow;

    if (count == RT_NULL)
    {
        return -RT_ERROR;
    }

    if (max30102_read_regs(MAX30102_REG_FIFO_WR_PTR, &wr_ptr, 1) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_read_regs(MAX30102_REG_FIFO_RD_PTR, &rd_ptr, 1) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (max30102_read_regs(MAX30102_REG_OVF_COUNTER, &overflow, 1) == RT_EOK && overflow != 0)
    {
        *count = (wr_ptr - rd_ptr) & 0x1F;
        if (*count == 0)
        {
            *count = 31;
        }
        (void)max30102_write_reg(MAX30102_REG_OVF_COUNTER, 0x00);
        return RT_EOK;
    }

    *count = (wr_ptr - rd_ptr) & 0x1F;
    return RT_EOK;
}

rt_err_t max30102_read_sample(struct max30102_sample *sample)
{
    rt_uint8_t data[6];
    rt_uint8_t available;
    rt_uint8_t status;

    if (sample == RT_NULL)
    {
        return -RT_ERROR;
    }

    (void)max30102_read_regs(MAX30102_REG_INTR_STATUS_1, &status, 1);
    (void)max30102_read_regs(MAX30102_REG_INTR_STATUS_2, &status, 1);

    if (max30102_get_sample_count(&available) != RT_EOK)
    {
        return -RT_ERROR;
    }
    if (available == 0)
    {
        return -RT_ETIMEOUT;
    }

    if (max30102_read_regs(MAX30102_REG_FIFO_DATA, data, sizeof(data)) != RT_EOK)
    {
        return -RT_ERROR;
    }

    sample->red = (((rt_uint32_t)data[0] << 16) | ((rt_uint32_t)data[1] << 8) | data[2]) & 0x03FFFF;
    sample->ir = (((rt_uint32_t)data[3] << 16) | ((rt_uint32_t)data[4] << 8) | data[5]) & 0x03FFFF;

    return RT_EOK;
}

rt_err_t max30102_read_sample_direct(struct max30102_sample *sample)
{
    rt_uint8_t data[6];
    rt_uint8_t status;

    if (sample == RT_NULL)
    {
        return -RT_ERROR;
    }

    (void)max30102_read_regs(MAX30102_REG_INTR_STATUS_1, &status, 1);
    (void)max30102_read_regs(MAX30102_REG_INTR_STATUS_2, &status, 1);

    if (max30102_read_regs(MAX30102_REG_FIFO_DATA, data, sizeof(data)) != RT_EOK)
    {
        return -RT_ERROR;
    }

    sample->red = (((rt_uint32_t)data[0] << 16) | ((rt_uint32_t)data[1] << 8) | data[2]) & 0x03FFFF;
    sample->ir = (((rt_uint32_t)data[3] << 16) | ((rt_uint32_t)data[4] << 8) | data[5]) & 0x03FFFF;

    return RT_EOK;
}
