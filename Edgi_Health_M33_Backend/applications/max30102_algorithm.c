#include "max30102_algorithm.h"

#define MA4_SIZE                        4
#define HAMMING_SIZE                    5
#define MIN(a, b)                       ((a) < (b) ? (a) : (b))

static const uint16_t hamm_window[HAMMING_SIZE] = {41, 276, 512, 276, 41};
static const uint8_t spo2_table[184] =
{
    95, 95, 95, 96, 96, 96, 97, 97, 97, 97, 97, 98, 98, 98, 98, 98,
    99, 99, 99, 99, 99, 99, 99, 99, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    99, 99, 99, 99, 99, 99, 99, 99, 98, 98, 98, 98, 98, 98, 97, 97,
    97, 97, 96, 96, 96, 96, 95, 95, 95, 94, 94, 94, 93, 93, 93, 92,
    92, 92, 91, 91, 90, 90, 89, 89, 89, 88, 88, 87, 87, 86, 86, 85,
    85, 84, 84, 83, 82, 82, 81, 81, 80, 80, 79, 78, 78, 77, 76, 76,
    75, 74, 74, 73, 72, 72, 71, 70, 69, 69, 68, 67, 66, 66, 65, 64,
    63, 62, 62, 61, 60, 59, 58, 57, 56, 56, 55, 54, 53, 52, 51, 50,
    49, 48, 47, 46, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34,
    33, 31, 30, 29, 28, 27, 26, 25, 23, 22, 21, 20, 19, 17, 16, 15,
    14, 12, 11, 10, 9, 7, 6, 5, 3, 2, 1
};

static int32_t dx[MAX30102_ALGO_BUFFER_SIZE - MA4_SIZE];
static int32_t ir_work[MAX30102_ALGO_BUFFER_SIZE];
static int32_t red_work[MAX30102_ALGO_BUFFER_SIZE];

static void sort_ascend(int32_t *values, int32_t size)
{
    int32_t i;
    int32_t j;
    int32_t temp;

    for (i = 1; i < size; i++)
    {
        temp = values[i];
        for (j = i; j > 0 && temp < values[j - 1]; j--)
        {
            values[j] = values[j - 1];
        }
        values[j] = temp;
    }
}

static void sort_indices_descend(int32_t *values, int32_t *indices, int32_t size)
{
    int32_t i;
    int32_t j;
    int32_t temp;

    for (i = 1; i < size; i++)
    {
        temp = indices[i];
        for (j = i; j > 0 && values[temp] > values[indices[j - 1]]; j--)
        {
            indices[j] = indices[j - 1];
        }
        indices[j] = temp;
    }
}

static void peaks_above_min_height(int32_t *locations,
                                   int32_t *num_peaks,
                                   int32_t *values,
                                   int32_t size,
                                   int32_t min_height)
{
    int32_t i = 1;
    int32_t width;

    *num_peaks = 0;
    while (i < size - 1)
    {
        if (values[i] > min_height && values[i] > values[i - 1])
        {
            width = 1;
            while (i + width < size && values[i] == values[i + width])
            {
                width++;
            }

            if (values[i] > values[i + width] && *num_peaks < 15)
            {
                locations[(*num_peaks)++] = i;
                i += width + 1;
            }
            else
            {
                i += width;
            }
        }
        else
        {
            i++;
        }
    }
}

static void remove_close_peaks(int32_t *locations,
                               int32_t *num_peaks,
                               int32_t *values,
                               int32_t min_distance)
{
    int32_t i;
    int32_t j;
    int32_t old_num_peaks;
    int32_t distance;

    sort_indices_descend(values, locations, *num_peaks);

    for (i = -1; i < *num_peaks; i++)
    {
        old_num_peaks = *num_peaks;
        *num_peaks = i + 1;
        for (j = i + 1; j < old_num_peaks; j++)
        {
            distance = locations[j] - (i == -1 ? -1 : locations[i]);
            if (distance > min_distance || distance < -min_distance)
            {
                locations[(*num_peaks)++] = locations[j];
            }
        }
    }

    sort_ascend(locations, *num_peaks);
}

static void find_peaks(int32_t *locations,
                       int32_t *num_peaks,
                       int32_t *values,
                       int32_t size,
                       int32_t min_height,
                       int32_t min_distance,
                       int32_t max_num_peaks)
{
    peaks_above_min_height(locations, num_peaks, values, size, min_height);
    remove_close_peaks(locations, num_peaks, values, min_distance);
    *num_peaks = MIN(*num_peaks, max_num_peaks);
}

void max30102_calculate_hr_spo2(uint32_t *ir_buffer,
                                int32_t buffer_length,
                                uint32_t *red_buffer,
                                int32_t *spo2,
                                int8_t *spo2_valid,
                                int32_t *heart_rate,
                                int8_t *heart_rate_valid)
{
    uint32_t ir_mean = 0;
    uint32_t only_once;
    int32_t i;
    int32_t k;
    int32_t s;
    int32_t m;
    int32_t exact_valley_count;
    int32_t middle_index;
    int32_t threshold;
    int32_t num_peaks;
    int32_t min_value;
    int32_t valley_locations[15];
    int32_t exact_valley_locations[15];
    int32_t peak_locations[15];
    int32_t peak_interval_sum;
    int32_t red_ac;
    int32_t ir_ac;
    int32_t spo2_calc;
    int32_t red_dc_max;
    int32_t ir_dc_max;
    int32_t red_dc_max_index = 0;
    int32_t ir_dc_max_index = 0;
    int32_t ratio[5];
    int32_t ratio_average;
    int32_t ratio_count;
    int32_t numerator;
    int32_t denominator;

    if (buffer_length != MAX30102_ALGO_BUFFER_SIZE)
    {
        *spo2 = -999;
        *spo2_valid = 0;
        *heart_rate = -999;
        *heart_rate_valid = 0;
        return;
    }

    for (k = 0; k < buffer_length; k++)
    {
        ir_mean += ir_buffer[k];
    }
    ir_mean /= buffer_length;

    for (k = 0; k < buffer_length; k++)
    {
        ir_work[k] = (int32_t)ir_buffer[k] - (int32_t)ir_mean;
    }

    for (k = 0; k < MAX30102_ALGO_BUFFER_SIZE - MA4_SIZE; k++)
    {
        denominator = ir_work[k] + ir_work[k + 1] + ir_work[k + 2] + ir_work[k + 3];
        ir_work[k] = denominator / 4;
    }

    for (k = 0; k < MAX30102_ALGO_BUFFER_SIZE - MA4_SIZE - 1; k++)
    {
        dx[k] = ir_work[k + 1] - ir_work[k];
    }

    for (k = 0; k < MAX30102_ALGO_BUFFER_SIZE - MA4_SIZE - 2; k++)
    {
        dx[k] = (dx[k] + dx[k + 1]) / 2;
    }

    for (i = 0; i < MAX30102_ALGO_BUFFER_SIZE - HAMMING_SIZE - MA4_SIZE - 2; i++)
    {
        s = 0;
        for (k = i; k < i + HAMMING_SIZE; k++)
        {
            s -= dx[k] * hamm_window[k - i];
        }
        dx[i] = s / 1146;
    }

    threshold = 0;
    for (k = 0; k < MAX30102_ALGO_BUFFER_SIZE - HAMMING_SIZE; k++)
    {
        threshold += (dx[k] > 0) ? dx[k] : -dx[k];
    }
    threshold /= MAX30102_ALGO_BUFFER_SIZE - HAMMING_SIZE;

    find_peaks(peak_locations, &num_peaks, dx,
               MAX30102_ALGO_BUFFER_SIZE - HAMMING_SIZE,
               threshold, 8, 5);

    peak_interval_sum = 0;
    if (num_peaks >= 2)
    {
        for (k = 1; k < num_peaks; k++)
        {
            peak_interval_sum += peak_locations[k] - peak_locations[k - 1];
        }
        peak_interval_sum /= num_peaks - 1;
        *heart_rate = 6000 / peak_interval_sum;
        *heart_rate_valid = 1;
    }
    else
    {
        *heart_rate = -999;
        *heart_rate_valid = 0;
    }

    for (k = 0; k < num_peaks; k++)
    {
        valley_locations[k] = peak_locations[k] + HAMMING_SIZE / 2;
    }

    for (k = 0; k < buffer_length; k++)
    {
        ir_work[k] = ir_buffer[k];
        red_work[k] = red_buffer[k];
    }

    exact_valley_count = 0;
    for (k = 0; k < num_peaks; k++)
    {
        only_once = 1;
        m = valley_locations[k];
        min_value = 16777216;
        if (m + 5 < MAX30102_ALGO_BUFFER_SIZE - HAMMING_SIZE && m - 5 > 0)
        {
            for (i = m - 5; i < m + 5; i++)
            {
                if (ir_work[i] < min_value)
                {
                    only_once = 0;
                    min_value = ir_work[i];
                    exact_valley_locations[k] = i;
                }
            }
            if (only_once == 0)
            {
                exact_valley_count++;
            }
        }
    }

    if (exact_valley_count < 2)
    {
        *spo2 = -999;
        *spo2_valid = 0;
        return;
    }

    for (k = 0; k < MAX30102_ALGO_BUFFER_SIZE - MA4_SIZE; k++)
    {
        ir_work[k] = (ir_work[k] + ir_work[k + 1] + ir_work[k + 2] + ir_work[k + 3]) / 4;
        red_work[k] = (red_work[k] + red_work[k + 1] + red_work[k + 2] + red_work[k + 3]) / 4;
    }

    ratio_average = 0;
    ratio_count = 0;
    for (k = 0; k < 5; k++)
    {
        ratio[k] = 0;
    }

    for (k = 0; k < exact_valley_count; k++)
    {
        if (exact_valley_locations[k] > MAX30102_ALGO_BUFFER_SIZE)
        {
            *spo2 = -999;
            *spo2_valid = 0;
            return;
        }
    }

    for (k = 0; k < exact_valley_count - 1; k++)
    {
        red_dc_max = -16777216;
        ir_dc_max = -16777216;
        if (exact_valley_locations[k + 1] - exact_valley_locations[k] > 10)
        {
            for (i = exact_valley_locations[k]; i < exact_valley_locations[k + 1]; i++)
            {
                if (ir_work[i] > ir_dc_max)
                {
                    ir_dc_max = ir_work[i];
                    ir_dc_max_index = i;
                }
                if (red_work[i] > red_dc_max)
                {
                    red_dc_max = red_work[i];
                    red_dc_max_index = i;
                }
            }

            red_ac = (red_work[exact_valley_locations[k + 1]] - red_work[exact_valley_locations[k]]) *
                     (red_dc_max_index - exact_valley_locations[k]);
            red_ac = red_work[exact_valley_locations[k]] +
                     red_ac / (exact_valley_locations[k + 1] - exact_valley_locations[k]);
            red_ac = red_work[red_dc_max_index] - red_ac;

            ir_ac = (ir_work[exact_valley_locations[k + 1]] - ir_work[exact_valley_locations[k]]) *
                    (ir_dc_max_index - exact_valley_locations[k]);
            ir_ac = ir_work[exact_valley_locations[k]] +
                    ir_ac / (exact_valley_locations[k + 1] - exact_valley_locations[k]);
            ir_ac = ir_work[ir_dc_max_index] - ir_ac;

            numerator = (red_ac * ir_dc_max) >> 7;
            denominator = (ir_ac * red_dc_max) >> 7;
            if (denominator > 0 && ratio_count < 5 && numerator != 0)
            {
                ratio[ratio_count++] = (numerator * 20) / denominator;
            }
        }
    }

    sort_ascend(ratio, ratio_count);
    middle_index = ratio_count / 2;

    if (middle_index > 1)
    {
        ratio_average = (ratio[middle_index - 1] + ratio[middle_index]) / 2;
    }
    else
    {
        ratio_average = ratio[middle_index];
    }

    if (ratio_average > 2 && ratio_average < 184)
    {
        spo2_calc = spo2_table[ratio_average];
        *spo2 = spo2_calc;
        *spo2_valid = 1;
    }
    else
    {
        *spo2 = -999;
        *spo2_valid = 0;
    }
}
