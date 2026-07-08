#ifndef BATTERY_ADC_H
#define BATTERY_ADC_H

#include <rtthread.h>

rt_err_t battery_adc_read_mv(rt_int32_t *battery_mv);

#endif
