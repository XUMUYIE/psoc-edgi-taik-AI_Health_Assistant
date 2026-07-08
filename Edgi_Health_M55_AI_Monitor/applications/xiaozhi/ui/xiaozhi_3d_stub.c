#include <rtthread.h>

#ifndef XIAOZHI_UI_ENABLE_3D
#define XIAOZHI_UI_ENABLE_3D 0
#endif

#if !XIAOZHI_UI_ENABLE_3D
void qday_show_emoji_by_rtt_info(int index)
{
    RT_UNUSED(index);
}
#endif
