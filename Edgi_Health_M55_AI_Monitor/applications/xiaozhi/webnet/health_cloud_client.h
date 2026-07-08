#ifndef HEALTH_CLOUD_CLIENT_H
#define HEALTH_CLOUD_CLIENT_H

#include <rtthread.h>

#ifdef __cplusplus
extern "C" {
#endif

void health_cloud_client_start(void);
void health_cloud_client_set_enabled(rt_bool_t enabled);
rt_bool_t health_cloud_client_is_enabled(void);
rt_err_t health_cloud_client_set_url(const char *url);
const char *health_cloud_client_get_url(void);
rt_err_t health_cloud_client_send_once(void);

#ifdef __cplusplus
}
#endif

#endif
