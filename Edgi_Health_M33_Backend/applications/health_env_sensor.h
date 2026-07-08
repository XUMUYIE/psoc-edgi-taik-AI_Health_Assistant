#ifndef HEALTH_ENV_SENSOR_H
#define HEALTH_ENV_SENSOR_H

#include <rtthread.h>

rt_err_t health_env_sensor_read(rt_int32_t *temperature_c_x100, rt_int32_t *humidity_x100);

#endif
