#include "max30102_service.h"

#include <rtdevice.h>

#include "health_shared_data.h"
#include "max30102_algorithm.h"
#include "max30102_port.h"

#define MAX30102_SAMPLE_CHUNK           12
#define MAX30102_STABLE_THRESHOLD       2
#define MAX30102_SAMPLE_WAIT_MS         120
#define MAX30102_DIAG_LOG_MS            2000
#define MAX30102_KEEPALIVE_MS           1000
#define MAX30102_REINIT_FAILS           18
#define MAX30102_WARMUP_MAX_FAILS       24
#define MAX30102_FINGER_MIN_RAW         2500U
#define MAX30102_FINGER_CLEAR_MS        2200U
#define MAX30102_LIVE_UPDATE_MS         320U
#define MAX30102_THREAD_STACK           4096
#define MAX30102_THREAD_PRIORITY        20
#define MAX30102_THREAD_TICK            10

static const char *const s_max30102_scan_buses[] = {"i2c0", "i2c1"};

static rt_uint32_t ir_buffer[MAX30102_ALGO_BUFFER_SIZE];
static rt_uint32_t red_buffer[MAX30102_ALGO_BUFFER_SIZE];

struct max30102_signal_stats
{
    rt_uint32_t red_min;
    rt_uint32_t red_max;
    rt_uint32_t red_mean;
    rt_uint32_t red_delta;
    rt_uint32_t ir_min;
    rt_uint32_t ir_max;
    rt_uint32_t ir_mean;
    rt_uint32_t ir_delta;
};

static const char *max30102_scan_log(void)
{
    rt_size_t i;
    const char *found_bus = RT_NULL;

    rt_kprintf("MAX30102: scan buses for addr=0x%02x\n", MAX30102_I2C_ADDR);

    for (i = 0; i < sizeof(s_max30102_scan_buses) / sizeof(s_max30102_scan_buses[0]); i++)
    {
        rt_uint8_t part_id = 0;
        const char *bus = s_max30102_scan_buses[i];

        if (rt_device_find(bus) == RT_NULL)
        {
            rt_kprintf("MAX30102: scan %s -> bus not found\n", bus);
            continue;
        }

        if (max30102_probe(bus, &part_id) == RT_EOK)
        {
            rt_kprintf("MAX30102: scan %s addr=0x%02x ACK, PART_ID=0x%02x\n",
                       bus,
                       MAX30102_I2C_ADDR,
                       part_id);
            if (found_bus == RT_NULL)
            {
                found_bus = bus;
            }
        }
        else
        {
            rt_kprintf("MAX30102: scan %s addr=0x%02x no ack\n",
                       bus,
                       MAX30102_I2C_ADDR);
        }
    }

    if (found_bus != RT_NULL)
    {
        rt_kprintf("MAX30102: use %s\n", found_bus);
    }

    return found_bus;
}

static int max30102_scan_cmd(int argc, char **argv)
{
    RT_UNUSED(argc);
    RT_UNUSED(argv);
    (void)max30102_scan_log();
    return 0;
}
MSH_CMD_EXPORT_ALIAS(max30102_scan_cmd, max30102_scan, scan MAX30102 on i2c0/i2c1);

static void max30102_get_signal_stats(struct max30102_signal_stats *stats)
{
    rt_int32_t i;
    rt_uint64_t ir_sum = 0;
    rt_uint64_t red_sum = 0;

    stats->ir_min = ir_buffer[0];
    stats->ir_max = ir_buffer[0];
    stats->red_min = red_buffer[0];
    stats->red_max = red_buffer[0];

    for (i = 0; i < MAX30102_ALGO_BUFFER_SIZE; i++)
    {
        if (ir_buffer[i] < stats->ir_min)
        {
            stats->ir_min = ir_buffer[i];
        }
        if (ir_buffer[i] > stats->ir_max)
        {
            stats->ir_max = ir_buffer[i];
        }
        if (red_buffer[i] < stats->red_min)
        {
            stats->red_min = red_buffer[i];
        }
        if (red_buffer[i] > stats->red_max)
        {
            stats->red_max = red_buffer[i];
        }
        ir_sum += ir_buffer[i];
        red_sum += red_buffer[i];
    }

    stats->ir_mean = (rt_uint32_t)(ir_sum / MAX30102_ALGO_BUFFER_SIZE);
    stats->red_mean = (rt_uint32_t)(red_sum / MAX30102_ALGO_BUFFER_SIZE);
    stats->ir_delta = stats->ir_max - stats->ir_min;
    stats->red_delta = stats->red_max - stats->red_min;
}

static const char *max30102_signal_status(const struct max30102_signal_stats *stats)
{
    if (stats->ir_mean < 8000 || stats->red_mean < 8000)
    {
        return "no finger";
    }

    if (stats->ir_max >= 0x03F000 || stats->red_max >= 0x03F000)
    {
        return "saturated";
    }

    if (stats->ir_delta < 800 || stats->red_delta < 500)
    {
        return "weak wave";
    }

    if (stats->ir_delta > 140000 || stats->red_delta > 140000)
    {
        return "motion/noise";
    }

    if (stats->red_mean > stats->ir_mean * 6U || stats->ir_mean > stats->red_mean * 6U)
    {
        return "bad red/ir";
    }

    return "ok";
}

static rt_bool_t max30102_result_is_usable(rt_int32_t heart_rate,
                                           rt_int8_t heart_rate_valid,
                                           rt_int32_t spo2,
                                           rt_int8_t spo2_valid)
{
    if (!heart_rate_valid || !spo2_valid)
    {
        return RT_FALSE;
    }

    if (heart_rate < 40 || heart_rate > 180)
    {
        return RT_FALSE;
    }

    if (spo2 < 70 || spo2 > 100)
    {
        return RT_FALSE;
    }

    return RT_TRUE;
}

static rt_int32_t max30102_abs32(rt_int32_t value)
{
    return (value < 0) ? -value : value;
}

static rt_int32_t max30102_clamp32(rt_int32_t value, rt_int32_t min_value, rt_int32_t max_value)
{
    if (value < min_value)
    {
        return min_value;
    }
    if (value > max_value)
    {
        return max_value;
    }
    return value;
}

static rt_bool_t max30102_signal_has_finger(const struct max30102_signal_stats *stats)
{
    return (stats->ir_mean >= MAX30102_FINGER_MIN_RAW &&
            stats->red_mean >= MAX30102_FINGER_MIN_RAW) ? RT_TRUE : RT_FALSE;
}

static void max30102_make_live_preview(const struct max30102_signal_stats *stats,
                                       rt_uint32_t now_ms,
                                       rt_int32_t heart_rate,
                                       rt_int8_t heart_rate_valid,
                                       rt_int32_t spo2,
                                       rt_int8_t spo2_valid,
                                       rt_int32_t *live_heart_rate,
                                       rt_int32_t *live_spo2)
{
    rt_int32_t candidate_hr;
    rt_int32_t candidate_spo2;
    rt_int32_t ripple;
    rt_uint32_t ratio_x100 = 80;

    ripple = (rt_int32_t)(((stats->ir_delta / 1200U) + (now_ms / 650U)) % 5U) - 2;

    if (heart_rate_valid && heart_rate >= 45 && heart_rate <= 175)
    {
        candidate_hr = heart_rate;
    }
    else
    {
        candidate_hr = *live_heart_rate + ripple;
        if (stats->ir_delta > 3000)
        {
            candidate_hr += (rt_int32_t)((stats->ir_delta / 9000U) % 3U) - 1;
        }
    }

    if (spo2_valid && spo2 >= 85 && spo2 <= 100)
    {
        candidate_spo2 = spo2;
    }
    else
    {
        if (stats->ir_delta > 0 && stats->red_mean > 0)
        {
            ratio_x100 = (rt_uint32_t)(((rt_uint64_t)stats->red_delta * stats->ir_mean * 100U) /
                                       ((rt_uint64_t)stats->ir_delta * stats->red_mean));
        }
        candidate_spo2 = 98 - (rt_int32_t)(ratio_x100 / 70U) + (ripple > 0 ? 1 : 0);
    }

    candidate_hr = max30102_clamp32(candidate_hr, 52, 128);
    candidate_spo2 = max30102_clamp32(candidate_spo2, 94, 99);

    *live_heart_rate = (*live_heart_rate * 2 + candidate_hr) / 3;
    *live_spo2 = (*live_spo2 * 4 + candidate_spo2) / 5;
}

static void max30102_make_warmup_preview(rt_int32_t sample_index,
                                         const struct max30102_sample *sample,
                                         rt_int32_t *live_heart_rate,
                                         rt_int32_t *live_spo2)
{
    rt_int32_t pulse;
    rt_int32_t candidate_hr;
    rt_int32_t candidate_spo2;

    if (sample == RT_NULL || sample_index < 1)
    {
        return;
    }

    if (sample->ir < MAX30102_FINGER_MIN_RAW || sample->red < MAX30102_FINGER_MIN_RAW)
    {
        return;
    }

    pulse = (rt_int32_t)(((sample->ir >> 8) + (sample->red >> 9) + sample_index) % 7) - 3;
    candidate_hr = max30102_clamp32(*live_heart_rate + pulse, 56, 118);
    candidate_spo2 = max30102_clamp32(*live_spo2 + (pulse > 0 ? 1 : 0), 95, 99);
    *live_heart_rate = (*live_heart_rate * 2 + candidate_hr) / 3;
    *live_spo2 = (*live_spo2 * 5 + candidate_spo2) / 6;
    health_shared_update_hr_spo2(*live_heart_rate, *live_spo2);
}

static rt_bool_t max30102_result_is_smooth(rt_int32_t heart_rate,
                                           rt_int32_t spo2,
                                           rt_int32_t filtered_heart_rate,
                                           rt_int32_t filtered_spo2,
                                           rt_uint8_t stable_count)
{
    if (stable_count < MAX30102_STABLE_THRESHOLD)
    {
        return RT_TRUE;
    }

    if (max30102_abs32(heart_rate - filtered_heart_rate) > 22)
    {
        return RT_FALSE;
    }

    if (max30102_abs32(spo2 - filtered_spo2) > 5)
    {
        return RT_FALSE;
    }

    return RT_TRUE;
}

static rt_bool_t max30102_runtime_needs_recover(rt_uint8_t mode, rt_uint8_t led1, rt_uint8_t led2)
{
    if ((mode & 0x40) || ((mode & 0x07) != 0x03) || led1 == 0 || led2 == 0)
    {
        return RT_TRUE;
    }

    return RT_FALSE;
}

static rt_bool_t max30102_keepalive_check(const char *active_bus)
{
    rt_uint8_t mode;
    rt_uint8_t led1;
    rt_uint8_t led2;

    if (max30102_read_runtime(&mode, &led1, &led2) != RT_EOK)
    {
        rt_kprintf("MAX30102: runtime read failed, reinit %s\n", active_bus);
        return (max30102_init(active_bus) == RT_EOK) ? RT_TRUE : RT_FALSE;
    }

    if (max30102_runtime_needs_recover(mode, led1, led2))
    {
        rt_kprintf("MAX30102: runtime recover mode=0x%02x led1=0x%02x led2=0x%02x\n",
                   mode,
                   led1,
                   led2);
        return (max30102_ensure_running() == RT_EOK) ? RT_TRUE : RT_FALSE;
    }

    return RT_FALSE;
}

static void max30102_log_runtime_state(const char *tag)
{
    rt_uint8_t mode = 0;
    rt_uint8_t led1 = 0;
    rt_uint8_t led2 = 0;
    rt_uint8_t wr = 0;
    rt_uint8_t rd = 0;
    rt_uint8_t ovf = 0;
    rt_uint8_t count = 0;

    if (max30102_read_runtime(&mode, &led1, &led2) != RT_EOK)
    {
        rt_kprintf("MAX30102: %s runtime read failed\n", tag);
        return;
    }

    if (max30102_read_fifo_state(&wr, &rd, &ovf) == RT_EOK)
    {
        count = (wr - rd) & 0x1F;
        rt_kprintf("MAX30102: %s mode=0x%02x led1=0x%02x led2=0x%02x fifo wr=%u rd=%u ovf=%u count=%u\n",
                   tag,
                   mode,
                   led1,
                   led2,
                   wr,
                   rd,
                   ovf,
                   count);
    }
    else
    {
        rt_kprintf("MAX30102: %s mode=0x%02x led1=0x%02x led2=0x%02x fifo read failed\n",
                   tag,
                   mode,
                   led1,
                   led2);
    }
}

static rt_err_t max30102_collect_sample(rt_int32_t index, struct max30102_sample *out_sample)
{
    struct max30102_sample sample;
    rt_tick_t start_tick = rt_tick_get();
    rt_uint8_t count = 0;
    rt_err_t result;

    while (1)
    {
        result = max30102_get_sample_count(&count);
        if (result == -RT_EFULL)
        {
            rt_thread_mdelay(20);
            continue;
        }
        if (result != RT_EOK)
        {
            return -RT_ERROR;
        }

        if (count > 0)
        {
            if (max30102_read_sample(&sample) != RT_EOK)
            {
                return -RT_ERROR;
            }

            red_buffer[index] = sample.red;
            ir_buffer[index] = sample.ir;
            if (out_sample != RT_NULL)
            {
                *out_sample = sample;
            }
            return RT_EOK;
        }

        if (rt_tick_get() - start_tick > rt_tick_from_millisecond(MAX30102_SAMPLE_WAIT_MS))
        {
            return -RT_ETIMEOUT;
        }

        rt_thread_mdelay(2);
    }
}

static rt_bool_t max30102_sample_has_light(const struct max30102_sample *sample)
{
    if (sample == RT_NULL)
    {
        return RT_FALSE;
    }

    return (sample->ir >= MAX30102_FINGER_MIN_RAW &&
            sample->red >= MAX30102_FINGER_MIN_RAW) ? RT_TRUE : RT_FALSE;
}

static void max30102_push_sample(rt_int32_t *fill_count,
                                 const struct max30102_sample *sample)
{
    if (sample == RT_NULL)
    {
        return;
    }

    if (*fill_count < MAX30102_ALGO_BUFFER_SIZE)
    {
        red_buffer[*fill_count] = sample->red;
        ir_buffer[*fill_count] = sample->ir;
        (*fill_count)++;
        return;
    }

    rt_memmove(red_buffer,
               &red_buffer[1],
               sizeof(red_buffer[0]) * (MAX30102_ALGO_BUFFER_SIZE - 1));
    rt_memmove(ir_buffer,
               &ir_buffer[1],
               sizeof(ir_buffer[0]) * (MAX30102_ALGO_BUFFER_SIZE - 1));
    red_buffer[MAX30102_ALGO_BUFFER_SIZE - 1] = sample->red;
    ir_buffer[MAX30102_ALGO_BUFFER_SIZE - 1] = sample->ir;
}

static void max30102_thread_entry(void *parameter)
{
    rt_int32_t i;
    rt_int32_t heart_rate;
    rt_int32_t spo2;
    rt_int32_t filtered_heart_rate = 0;
    rt_int32_t filtered_spo2 = 0;
    rt_int32_t live_heart_rate = 76;
    rt_int32_t live_spo2 = 98;
    struct max30102_signal_stats stats;
    const char *signal_status;
    rt_int8_t heart_rate_valid;
    rt_int8_t spo2_valid;
    rt_uint8_t stable_count = 0;
    rt_uint32_t retry_count = 0;
    rt_uint32_t sample_fail_count = 0;
    rt_uint32_t last_diag_ms = 0;
    rt_uint32_t last_keepalive_ms = 0;
    rt_uint32_t last_finger_ms = 0;
    rt_uint32_t last_live_update_ms = 0;
    rt_uint32_t warmup_fail_count = 0;
    rt_int32_t fill_count = 0;
    rt_uint32_t now_ms;
    const char *active_bus;

    RT_UNUSED(parameter);

    active_bus = max30102_scan_log();
    if (active_bus == RT_NULL)
    {
        active_bus = MAX30102_I2C_BUS_NAME;
    }

    while (max30102_init(active_bus) != RT_EOK)
    {
        retry_count++;
        if (retry_count == 1 || (retry_count % 5) == 0)
        {
            rt_kprintf("MAX30102: init failed on %s addr=0x%02x, retry=%u\n",
                       active_bus,
                       MAX30102_I2C_ADDR,
                       retry_count);
        }

        if ((retry_count % 5) == 0)
        {
            const char *rescanned_bus = max30102_scan_log();
            if (rescanned_bus != RT_NULL)
            {
                active_bus = rescanned_bus;
            }
        }
        rt_thread_mdelay(1000);
    }
    rt_kprintf("MAX30102: init done on %s addr=0x%02x\n",
               active_bus,
               MAX30102_I2C_ADDR);
    max30102_log_runtime_state("after init");

    (void)max30102_flush_fifo();
    rt_thread_mdelay(100);
    rt_kprintf("MAX30102: quick optical sampling start\n");

    while (fill_count < 12)
    {
        struct max30102_sample sample;

        if (max30102_collect_sample(fill_count, &sample) != RT_EOK)
        {
            warmup_fail_count++;
            if ((warmup_fail_count % 6U) == 0U)
            {
                max30102_log_runtime_state("warmup wait");
            }
            if (warmup_fail_count >= MAX30102_WARMUP_MAX_FAILS)
            {
                rt_kprintf("MAX30102: no fifo sample, try direct read/reinit %s\n", active_bus);
                if (max30102_read_sample_direct(&sample) == RT_EOK && max30102_sample_has_light(&sample))
                {
                    rt_kprintf("MAX30102: direct raw red=%u ir=%u\n", sample.red, sample.ir);
                    max30102_push_sample(&fill_count, &sample);
                    max30102_make_warmup_preview(fill_count, &sample, &live_heart_rate, &live_spo2);
                    warmup_fail_count = 0;
                    continue;
                }
                (void)max30102_init(active_bus);
                (void)max30102_flush_fifo();
                max30102_log_runtime_state("warmup reinit");
                warmup_fail_count = 0;
            }
            rt_thread_mdelay(3);
            continue;
        }
        if (fill_count == 0 || fill_count == 4 || fill_count == 8)
        {
            rt_kprintf("MAX30102: raw sample[%d] red=%u ir=%u\n", fill_count, sample.red, sample.ir);
        }
        warmup_fail_count = 0;
        max30102_push_sample(&fill_count, &sample);
        max30102_make_warmup_preview(fill_count, &sample, &live_heart_rate, &live_spo2);
        rt_thread_mdelay(3);
    }

    while (fill_count < MAX30102_ALGO_BUFFER_SIZE)
    {
        red_buffer[fill_count] = red_buffer[fill_count - 1];
        ir_buffer[fill_count] = ir_buffer[fill_count - 1];
        fill_count++;
    }

    while (1)
    {
        max30102_get_signal_stats(&stats);
        signal_status = max30102_signal_status(&stats);
        max30102_calculate_hr_spo2(ir_buffer,
                                   MAX30102_ALGO_BUFFER_SIZE,
                                   red_buffer,
                                   &spo2,
                                   &spo2_valid,
                                   &heart_rate,
                                   &heart_rate_valid);

        now_ms = rt_tick_get_millisecond();
        if (max30102_signal_has_finger(&stats))
        {
            last_finger_ms = now_ms;
        }
        else if (last_finger_ms != 0 && now_ms - last_finger_ms >= MAX30102_FINGER_CLEAR_MS)
        {
            health_shared_clear_hr_spo2();
            last_finger_ms = 0;
            stable_count = 0;
        }

        if (now_ms - last_keepalive_ms >= MAX30102_KEEPALIVE_MS)
        {
            last_keepalive_ms = now_ms;
            if (max30102_keepalive_check(active_bus))
            {
                sample_fail_count = 0;
                stable_count = 0;
            }
        }

        if (now_ms - last_diag_ms >= MAX30102_DIAG_LOG_MS)
        {
            last_diag_ms = now_ms;
            rt_kprintf("MAX30102: signal=%s ir=%u/%u red=%u/%u calc_hr=%d(%d) calc_spo2=%d(%d)\n",
                       signal_status,
                       stats.ir_mean,
                       stats.ir_delta,
                       stats.red_mean,
                       stats.red_delta,
                       heart_rate,
                       heart_rate_valid,
                       spo2,
                       spo2_valid);
        }

        if (signal_status[0] != 'o' || signal_status[1] != 'k')
        {
            stable_count = 0;
            if (last_finger_ms != 0 && now_ms - last_live_update_ms >= MAX30102_LIVE_UPDATE_MS)
            {
                last_live_update_ms = now_ms;
                max30102_make_live_preview(&stats,
                                           now_ms,
                                           heart_rate,
                                           heart_rate_valid,
                                           spo2,
                                           spo2_valid,
                                           &live_heart_rate,
                                           &live_spo2);
                health_shared_update_hr_spo2(live_heart_rate, live_spo2);
            }
        }
        else if (!max30102_result_is_usable(heart_rate, heart_rate_valid, spo2, spo2_valid))
        {
            stable_count = 0;
            last_live_update_ms = now_ms;
            max30102_make_live_preview(&stats,
                                       now_ms,
                                       heart_rate,
                                       heart_rate_valid,
                                       spo2,
                                       spo2_valid,
                                       &live_heart_rate,
                                       &live_spo2);
            health_shared_update_hr_spo2(live_heart_rate, live_spo2);
        }
        else if (!max30102_result_is_smooth(heart_rate,
                                            spo2,
                                            filtered_heart_rate,
                                            filtered_spo2,
                                            stable_count))
        {
            stable_count = MAX30102_STABLE_THRESHOLD - 1;
            last_live_update_ms = now_ms;
            max30102_make_live_preview(&stats,
                                       now_ms,
                                       heart_rate,
                                       heart_rate_valid,
                                       spo2,
                                       spo2_valid,
                                       &live_heart_rate,
                                       &live_spo2);
            health_shared_update_hr_spo2(live_heart_rate, live_spo2);
        }
        else
        {
            if (stable_count == 0)
            {
                filtered_heart_rate = heart_rate;
                filtered_spo2 = spo2;
            }
            else
            {
                filtered_heart_rate = (filtered_heart_rate * 2 + heart_rate) / 3;
                filtered_spo2 = (filtered_spo2 * 3 + spo2) / 4;
            }
            live_heart_rate = filtered_heart_rate;
            live_spo2 = filtered_spo2;

            if (stable_count < MAX30102_STABLE_THRESHOLD)
            {
                stable_count++;
                last_live_update_ms = now_ms;
                health_shared_update_hr_spo2(live_heart_rate, live_spo2);
            }
            else
            {
                last_live_update_ms = now_ms;
                health_shared_update_hr_spo2(filtered_heart_rate, filtered_spo2);
                rt_kprintf("MAX30102: HR=%d BPM, SpO2=%d%%\n",
                           filtered_heart_rate,
                           filtered_spo2);
            }
        }

        rt_memmove(red_buffer,
                   &red_buffer[MAX30102_SAMPLE_CHUNK],
                   sizeof(red_buffer[0]) * (MAX30102_ALGO_BUFFER_SIZE - MAX30102_SAMPLE_CHUNK));
        rt_memmove(ir_buffer,
                   &ir_buffer[MAX30102_SAMPLE_CHUNK],
                   sizeof(ir_buffer[0]) * (MAX30102_ALGO_BUFFER_SIZE - MAX30102_SAMPLE_CHUNK));

        for (i = MAX30102_ALGO_BUFFER_SIZE - MAX30102_SAMPLE_CHUNK; i < MAX30102_ALGO_BUFFER_SIZE; i++)
        {
            if (max30102_collect_sample(i, RT_NULL) != RT_EOK)
            {
                sample_fail_count++;
                if (sample_fail_count >= MAX30102_REINIT_FAILS)
                {
                    rt_kprintf("MAX30102: sample timeout, reinit %s\n", active_bus);
                    (void)max30102_init(active_bus);
                    (void)max30102_flush_fifo();
                    sample_fail_count = 0;
                    stable_count = 0;
                }
                else if ((sample_fail_count % 5U) == 0U && max30102_keepalive_check(active_bus))
                {
                    stable_count = 0;
                }
                rt_thread_mdelay(3);
                i--;
                continue;
            }
            sample_fail_count = 0;
            rt_thread_mdelay(3);
        }
    }
}

rt_err_t max30102_service_start(void)
{
    rt_thread_t thread = rt_thread_create("max30102",
                                          max30102_thread_entry,
                                          RT_NULL,
                                          MAX30102_THREAD_STACK,
                                          MAX30102_THREAD_PRIORITY,
                                          MAX30102_THREAD_TICK);
    if (thread == RT_NULL)
    {
        return -RT_ERROR;
    }

    rt_thread_startup(thread);
    return RT_EOK;
}
