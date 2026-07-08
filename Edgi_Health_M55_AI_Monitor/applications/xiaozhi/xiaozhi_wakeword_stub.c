#include "wake_word/xiaozhi_wakeword.h"

static rt_bool_t s_wakeword_initialized = RT_FALSE;
static rt_bool_t s_wakeword_enabled = RT_FALSE;

int xz_wakeword_init(void)
{
    s_wakeword_initialized = RT_TRUE;
    s_wakeword_enabled = RT_FALSE;
    return RT_EOK;
}

int xz_wakeword_deinit(void)
{
    s_wakeword_initialized = RT_FALSE;
    s_wakeword_enabled = RT_FALSE;
    return RT_EOK;
}

rt_bool_t xz_wakeword_is_enabled(void)
{
    return s_wakeword_enabled;
}

void xz_wakeword_info(void)
{
    rt_kprintf("Wakeword: lightweight stub, initialized=%d enabled=%d\n",
               s_wakeword_initialized,
               s_wakeword_enabled);
}

int xz_wakeword_start(void)
{
    if (!s_wakeword_initialized)
    {
        s_wakeword_initialized = RT_TRUE;
    }
    s_wakeword_enabled = RT_TRUE;
    return RT_EOK;
}

int xz_wakeword_stop(void)
{
    s_wakeword_enabled = RT_FALSE;
    return RT_EOK;
}
