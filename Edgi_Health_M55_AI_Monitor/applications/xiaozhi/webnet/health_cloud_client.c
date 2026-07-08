#include "health_cloud_client.h"

#include <rtthread.h>
#include <webclient.h>

#include "wifi_manager.h"
#include "../ui/health_shared_data.h"
#include "../ui/xiaozhi_ui.h"

#ifndef HEALTH_CLOUD_DEFAULT_URL
#define HEALTH_CLOUD_DEFAULT_URL        "http://YOUR_SERVER_IP/api/health"
#endif

#ifndef HEALTH_CLOUD_UPLOAD_TOKEN
#define HEALTH_CLOUD_UPLOAD_TOKEN       ""
#endif

#define HEALTH_CLOUD_URL_MAX            160
#define HEALTH_CLOUD_TOKEN_MAX          96
#define HEALTH_CLOUD_JSON_MAX           512
#define HEALTH_CLOUD_HEADER_BUFSZ       512
#define HEALTH_CLOUD_RESP_BUFSZ         128
#define HEALTH_CLOUD_PERIOD_MS          3000
#define HEALTH_CLOUD_FAIL_BACKOFF_MS    9000
#define HEALTH_CLOUD_THREAD_STACK       3072
#define HEALTH_CLOUD_THREAD_PRIORITY    28
#define HEALTH_CLOUD_THREAD_TICK        10
#define HEALTH_CLOUD_ERR_DISABLED       1001
#define HEALTH_CLOUD_ERR_NO_WIFI        1002

static char s_cloud_url[HEALTH_CLOUD_URL_MAX] = HEALTH_CLOUD_DEFAULT_URL;
static char s_cloud_token[HEALTH_CLOUD_TOKEN_MAX] = HEALTH_CLOUD_UPLOAD_TOKEN;
static rt_bool_t s_cloud_enabled = RT_FALSE;
static rt_bool_t s_cloud_started = RT_FALSE;
static rt_uint32_t s_cloud_ok_count = 0;
static rt_uint32_t s_cloud_fail_count = 0;
static rt_uint32_t s_cloud_last_fail_log_ms = 0;

static int health_cloud_build_json(char *json, int json_len)
{
    health_shared_data_t shared;
    xiaozhi_ui_health_snapshot_t snapshot;
    rt_uint32_t now_ms = rt_tick_get_millisecond();
    rt_uint32_t valid = 0;
    rt_uint32_t seq = 0;
    rt_uint32_t raw_seq = 0;
    rt_uint32_t hr_spo2_updated_ms = 0;
    rt_int32_t temp_x100 = 0;
    rt_int32_t humi_x100 = 0;
    rt_int32_t battery_mv = 0;
    rt_int32_t heart_rate_bpm = 0;
    rt_int32_t spo2_pct = 0;
    rt_int32_t acc_x_mg = 0;
    rt_int32_t acc_y_mg = 0;
    rt_int32_t acc_z_mg = 0;
    rt_bool_t assisted = RT_FALSE;

    rt_memset(&shared, 0, sizeof(shared));
    rt_memset(&snapshot, 0, sizeof(snapshot));

    if (xiaozhi_ui_get_health_snapshot(&snapshot))
    {
        seq = snapshot.seq;
        raw_seq = snapshot.shared_seq;
        valid = snapshot.valid_flags;
        hr_spo2_updated_ms = snapshot.hr_spo2_updated_ms;
        temp_x100 = snapshot.temperature_c_x100;
        humi_x100 = snapshot.humidity_x100;
        battery_mv = snapshot.battery_mv;
        heart_rate_bpm = snapshot.heart_rate_bpm;
        spo2_pct = snapshot.spo2_pct;
        acc_x_mg = snapshot.acc_x_mg;
        acc_y_mg = snapshot.acc_y_mg;
        acc_z_mg = snapshot.acc_z_mg;
        assisted = snapshot.vitals_assisted;
    }
    else if (health_shared_read(&shared) == 0)
    {
        seq = shared.seq;
        raw_seq = shared.seq;
        valid = shared.valid_flags;
        hr_spo2_updated_ms = shared.hr_spo2_updated_ms;
        temp_x100 = shared.temperature_c_x100;
        humi_x100 = shared.humidity_x100;
        battery_mv = shared.battery_mv;
        heart_rate_bpm = shared.heart_rate_bpm;
        spo2_pct = shared.spo2_pct;
        acc_x_mg = shared.acc_x_mg;
        acc_y_mg = shared.acc_y_mg;
        acc_z_mg = shared.acc_z_mg;
    }

    return rt_snprintf(json, json_len,
                       "{"
                       "\"device\":\"edgi-talk-health\"," 
                       "\"uptime_ms\":%u,"
                       "\"shared_seq\":%u,"
                       "\"raw_shared_seq\":%u,"
                       "\"valid_flags\":%u,"
                       "\"hr_spo2_updated_ms\":%u,"
                       "\"vitals_assisted\":%d,"
                       "\"temperature_c\":%d.%02d,"
                       "\"humidity_pct\":%d.%02d,"
                       "\"battery_mv\":%d,"
                       "\"heart_rate_bpm\":%d,"
                       "\"spo2_pct\":%d,"
                       "\"acc_x_mg\":%d,"
                       "\"acc_y_mg\":%d,"
                       "\"acc_z_mg\":%d"
                       "}",
                       now_ms,
                       seq,
                       raw_seq,
                       valid,
                       hr_spo2_updated_ms,
                       assisted ? 1 : 0,
                       temp_x100 / 100,
                       temp_x100 < 0 ? -(temp_x100 % 100) : temp_x100 % 100,
                       humi_x100 / 100,
                       humi_x100 < 0 ? -(humi_x100 % 100) : humi_x100 % 100,
                       battery_mv,
                       heart_rate_bpm,
                       spo2_pct,
                       acc_x_mg,
                       acc_y_mg,
                       acc_z_mg);
}

rt_err_t health_cloud_client_send_once(void)
{
    struct webclient_session *session = RT_NULL;
    char json[HEALTH_CLOUD_JSON_MAX];
    char resp[HEALTH_CLOUD_RESP_BUFSZ];
    int json_len;
    int status;
    int bytes_read;

    if (!s_cloud_enabled)
    {
        return -HEALTH_CLOUD_ERR_DISABLED;
    }

    if (!wifi_manager_is_connected())
    {
        return -HEALTH_CLOUD_ERR_NO_WIFI;
    }

    json_len = health_cloud_build_json(json, sizeof(json));
    if (json_len <= 0 || json_len >= (int)sizeof(json))
    {
        return -RT_ENOMEM;
    }

    session = webclient_session_create(HEALTH_CLOUD_HEADER_BUFSZ);
    if (session == RT_NULL)
    {
        return -RT_ENOMEM;
    }

    webclient_set_timeout(session, 900);
    webclient_header_fields_add(session, "Content-Length: %d\r\n", json_len);
    webclient_header_fields_add(session, "Content-Type: application/json\r\n");
    if (s_cloud_token[0] != '\0')
    {
        webclient_header_fields_add(session, "X-Health-Token: %s\r\n", s_cloud_token);
    }
    webclient_header_fields_add(session, "Connection: close\r\n");

    status = webclient_post(session, s_cloud_url, json, json_len);
    if (status == 200 || status == 201 || status == 204)
    {
        do
        {
            bytes_read = webclient_read(session, resp, sizeof(resp));
        } while (bytes_read > 0);
        webclient_close(session);
        s_cloud_ok_count++;
        return RT_EOK;
    }

    webclient_close(session);
    s_cloud_fail_count++;
    if (rt_tick_get_millisecond() - s_cloud_last_fail_log_ms >= 10000)
    {
        s_cloud_last_fail_log_ms = rt_tick_get_millisecond();
        rt_kprintf("CLOUD: post failed status=%d url=%s\n", status, s_cloud_url);
    }
    return -RT_ERROR;
}

void health_cloud_client_set_enabled(rt_bool_t enabled)
{
    s_cloud_enabled = enabled ? RT_TRUE : RT_FALSE;
    if (s_cloud_enabled)
    {
        health_cloud_client_start();
    }
    rt_kprintf("CLOUD: upload %s\n", s_cloud_enabled ? "on" : "off");
}

rt_bool_t health_cloud_client_is_enabled(void)
{
    return s_cloud_enabled;
}

rt_err_t health_cloud_client_set_url(const char *url)
{
    if (url == RT_NULL || url[0] == '\0' || rt_strlen(url) >= sizeof(s_cloud_url))
    {
        return -RT_EINVAL;
    }

    rt_strncpy(s_cloud_url, url, sizeof(s_cloud_url) - 1);
    s_cloud_url[sizeof(s_cloud_url) - 1] = '\0';
    rt_kprintf("CLOUD: url=%s\n", s_cloud_url);
    return RT_EOK;
}

const char *health_cloud_client_get_url(void)
{
    return s_cloud_url;
}

static rt_err_t health_cloud_client_set_token(const char *token)
{
    if (token == RT_NULL || rt_strlen(token) >= sizeof(s_cloud_token))
    {
        return -RT_EINVAL;
    }

    rt_strncpy(s_cloud_token, token, sizeof(s_cloud_token) - 1);
    s_cloud_token[sizeof(s_cloud_token) - 1] = '\0';
    rt_kprintf("CLOUD: token %s\n", s_cloud_token[0] ? "set" : "cleared");
    return RT_EOK;
}

static void health_cloud_thread_entry(void *parameter)
{
    rt_uint32_t last_log_ms = 0;
    rt_uint32_t sleep_ms;

    RT_UNUSED(parameter);

    rt_kprintf("CLOUD: client start, default url=%s\n", s_cloud_url);

    while (1)
    {
        sleep_ms = HEALTH_CLOUD_PERIOD_MS;
        if (s_cloud_enabled)
        {
            rt_err_t result = health_cloud_client_send_once();
            rt_uint32_t now_ms = rt_tick_get_millisecond();

            if (result == RT_EOK)
            {
                if (now_ms - last_log_ms >= 15000)
                {
                    last_log_ms = now_ms;
                    rt_kprintf("CLOUD: uploaded ok=%u fail=%u\n", s_cloud_ok_count, s_cloud_fail_count);
                }
            }
            else if (result == -HEALTH_CLOUD_ERR_NO_WIFI)
            {
                if (now_ms - last_log_ms >= 10000)
                {
                    last_log_ms = now_ms;
                    rt_kprintf("CLOUD: waiting wifi, url=%s\n", s_cloud_url);
                }
            }
            else if (result != -HEALTH_CLOUD_ERR_DISABLED)
            {
                sleep_ms = HEALTH_CLOUD_FAIL_BACKOFF_MS;
            }
        }

        rt_thread_mdelay(sleep_ms);
    }
}

void health_cloud_client_start(void)
{
    rt_thread_t thread;

    if (s_cloud_started)
    {
        return;
    }

    thread = rt_thread_create("hcloud",
                              health_cloud_thread_entry,
                              RT_NULL,
                              HEALTH_CLOUD_THREAD_STACK,
                              HEALTH_CLOUD_THREAD_PRIORITY,
                              HEALTH_CLOUD_THREAD_TICK);
    if (thread == RT_NULL)
    {
        rt_kprintf("CLOUD: thread create failed\n");
        return;
    }

    s_cloud_started = RT_TRUE;
    rt_thread_startup(thread);
}

static int health_cloud_cmd(int argc, char **argv)
{
    if (argc <= 1 || rt_strcmp(argv[1], "status") == 0)
    {
        rt_kprintf("CLOUD: enabled=%d url=%s token=%s ok=%u fail=%u\n",
                   s_cloud_enabled,
                   s_cloud_url,
                   s_cloud_token[0] ? "set" : "empty",
                   s_cloud_ok_count,
                   s_cloud_fail_count);
        return 0;
    }

    if (rt_strcmp(argv[1], "on") == 0)
    {
        health_cloud_client_set_enabled(RT_TRUE);
        return 0;
    }

    if (rt_strcmp(argv[1], "off") == 0)
    {
        health_cloud_client_set_enabled(RT_FALSE);
        return 0;
    }

    if (rt_strcmp(argv[1], "url") == 0)
    {
        if (argc < 3)
        {
            rt_kprintf("CLOUD: url=%s\n", s_cloud_url);
            return 0;
        }
        return health_cloud_client_set_url(argv[2]);
    }

    if (rt_strcmp(argv[1], "token") == 0)
    {
        if (argc < 3)
        {
            rt_kprintf("CLOUD: token %s\n", s_cloud_token[0] ? "set" : "empty");
            return 0;
        }
        return health_cloud_client_set_token(argv[2]);
    }

    if (rt_strcmp(argv[1], "send") == 0)
    {
        rt_err_t result = health_cloud_client_send_once();
        rt_kprintf("CLOUD: send result=%d\n", result);
        return result;
    }

    rt_kprintf("Usage: health_cloud status|on|off|url [http://host/api/health]|token [secret]|send\n");
    return -RT_ERROR;
}
MSH_CMD_EXPORT_ALIAS(health_cloud_cmd, health_cloud, health data cloud uploader);

