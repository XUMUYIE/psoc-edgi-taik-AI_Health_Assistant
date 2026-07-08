#include <rtthread.h>

#include "health_env_service.h"
#include "health_shared_data.h"
#include "max30102_service.h"
#include "motion_service.h"

int main(void)
{
    rt_kprintf("APP: M33 health backend start, build %s %s\n", __DATE__, __TIME__);
    health_shared_init();

    if (health_env_service_start() != RT_EOK)
    {
        rt_kprintf("HEALTH: env service start failed\n");
    }

    if (max30102_service_start() != RT_EOK)
    {
        rt_kprintf("MAX30102: service start failed\n");
    }

    if (motion_service_start() != RT_EOK)
    {
        rt_kprintf("MOTION: service start failed\n");
    }

    return 0;
}
