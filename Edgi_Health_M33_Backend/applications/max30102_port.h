#ifndef __MAX30102_PORT_H__
#define __MAX30102_PORT_H__

#include <rtthread.h>

#ifndef MAX30102_I2C_BUS_NAME
#define MAX30102_I2C_BUS_NAME          "i2c0"
#endif

#define MAX30102_I2C_ADDR              0x57

#define MAX30102_REG_INTR_STATUS_1     0x00
#define MAX30102_REG_INTR_STATUS_2     0x01
#define MAX30102_REG_INTR_ENABLE_1     0x02
#define MAX30102_REG_INTR_ENABLE_2     0x03
#define MAX30102_REG_FIFO_WR_PTR       0x04
#define MAX30102_REG_OVF_COUNTER       0x05
#define MAX30102_REG_FIFO_RD_PTR       0x06
#define MAX30102_REG_FIFO_DATA         0x07
#define MAX30102_REG_FIFO_CONFIG       0x08
#define MAX30102_REG_MODE_CONFIG       0x09
#define MAX30102_REG_SPO2_CONFIG       0x0A
#define MAX30102_REG_LED1_PA           0x0C
#define MAX30102_REG_LED2_PA           0x0D
#define MAX30102_REG_PILOT_PA          0x10
#define MAX30102_REG_PART_ID           0xFF

struct max30102_sample
{
    rt_uint32_t red;
    rt_uint32_t ir;
};

rt_err_t max30102_init(const char *bus_name);
rt_err_t max30102_probe(const char *bus_name, rt_uint8_t *part_id);
rt_err_t max30102_read_part_id(rt_uint8_t *part_id);
rt_err_t max30102_read_runtime(rt_uint8_t *mode, rt_uint8_t *led1, rt_uint8_t *led2);
rt_err_t max30102_read_fifo_state(rt_uint8_t *wr_ptr, rt_uint8_t *rd_ptr, rt_uint8_t *overflow);
rt_err_t max30102_ensure_running(void);
rt_err_t max30102_get_sample_count(rt_uint8_t *count);
rt_err_t max30102_flush_fifo(void);
rt_err_t max30102_read_sample(struct max30102_sample *sample);
rt_err_t max30102_read_sample_direct(struct max30102_sample *sample);

#endif
