#ifndef __MAX30102_ALGORITHM_H__
#define __MAX30102_ALGORITHM_H__

#include <stdint.h>

#define MAX30102_ALGO_BUFFER_SIZE       150

void max30102_calculate_hr_spo2(uint32_t *ir_buffer,
                                int32_t buffer_length,
                                uint32_t *red_buffer,
                                int32_t *spo2,
                                int8_t *spo2_valid,
                                int32_t *heart_rate,
                                int8_t *heart_rate_valid);

#endif
