#ifndef HEALTH_SHARED_DATA_H
#define HEALTH_SHARED_DATA_H

#include <stdint.h>

#define HEALTH_SHARED_ADDR              (0x261C0000UL)
#define HEALTH_SHARED_MAGIC             (0x48544C48UL) /* HLTH */
#define HEALTH_SHARED_VERSION           (2U)

#define HEALTH_SHARED_VALID_ENV         (1UL << 0)
#define HEALTH_SHARED_VALID_BATTERY     (1UL << 1)
#define HEALTH_SHARED_VALID_HR_SPO2     (1UL << 2)
#define HEALTH_SHARED_VALID_ACC         (1UL << 3)

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t seq;
    uint32_t updated_ms;
    uint32_t valid_flags;
    int32_t temperature_c_x100;
    int32_t humidity_x100;
    int32_t battery_mv;
    int32_t heart_rate_bpm;
    int32_t spo2_pct;
    uint32_t hr_spo2_updated_ms;
    int32_t acc_x_mg;
    int32_t acc_y_mg;
    int32_t acc_z_mg;
} health_shared_data_t;

static inline void health_shared_invalidate_cache(void)
{
#if defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
    uintptr_t start = (uintptr_t)HEALTH_SHARED_ADDR;
    uintptr_t end = start + sizeof(health_shared_data_t);

    start &= ~(uintptr_t)31U;
    end = (end + 31U) & ~(uintptr_t)31U;
    SCB_InvalidateDCache_by_Addr((void *)start, (int32_t)(end - start));
#endif
}

static inline int health_shared_read(health_shared_data_t *out)
{
    const volatile health_shared_data_t *src = (const volatile health_shared_data_t *)HEALTH_SHARED_ADDR;
    uint32_t seq1;
    uint32_t seq2;

    if (out == 0)
    {
        return -1;
    }

    health_shared_invalidate_cache();

    seq1 = src->seq;
    if ((src->magic != HEALTH_SHARED_MAGIC) ||
        (src->version != HEALTH_SHARED_VERSION) ||
        (seq1 & 1U))
    {
        return -1;
    }

    out->magic = src->magic;
    out->version = src->version;
    out->seq = src->seq;
    out->updated_ms = src->updated_ms;
    out->valid_flags = src->valid_flags;
    out->temperature_c_x100 = src->temperature_c_x100;
    out->humidity_x100 = src->humidity_x100;
    out->battery_mv = src->battery_mv;
    out->heart_rate_bpm = src->heart_rate_bpm;
    out->spo2_pct = src->spo2_pct;
    out->hr_spo2_updated_ms = src->hr_spo2_updated_ms;
    out->acc_x_mg = src->acc_x_mg;
    out->acc_y_mg = src->acc_y_mg;
    out->acc_z_mg = src->acc_z_mg;

    health_shared_invalidate_cache();

    seq2 = src->seq;
    if (seq1 != seq2 || (seq2 & 1U))
    {
        return -1;
    }

    return 0;
}

#endif
