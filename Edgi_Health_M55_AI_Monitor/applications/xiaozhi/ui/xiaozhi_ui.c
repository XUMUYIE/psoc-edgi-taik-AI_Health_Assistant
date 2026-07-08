/*
 * Copyright (c) 2006-2024, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2024-01-01     RT-Thread    First version
 */

#include <rtthread.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <stdarg.h>
#include <lvgl.h>
#include <wavplayer.h>
#include "xiaozhi_ui.h"
#include "ai_design_banner_asset.h"
#include "health_shared_data.h"
#include "health_image_assets.h"

extern rt_bool_t webnet_wifi_time_synced(void);

LV_FONT_DECLARE(my_font_16);
#ifndef XIAOZHI_UI_ENABLE_HEALTH_ART
#define XIAOZHI_UI_ENABLE_HEALTH_ART 1
#endif

#if XIAOZHI_UI_ENABLE_HEALTH_ART
#include "xiaozhi_health_art.h"
#endif

#ifndef XIAOZHI_UI_ENABLE_3D
#define XIAOZHI_UI_ENABLE_3D 0
#endif

#if XIAOZHI_UI_ENABLE_3D
#include "3d_demo/sample/lv_example_virtual3d_animated_emoji.h"
#endif

/*****************************************************************************
 * Macro Definitions
 *****************************************************************************/
#define DBG_TAG    "xz.ui"
#define DBG_LVL    DBG_INFO
#include <rtdbg.h>

#define AP_INFO_DEFAULT_TEXT "SSID: RT-Thread-AP 密码: 123456789 IP:192.168.169.1"

#define EMOJI_NUM           18
#define UI_MSG_DATA_SIZE    128
#define UI_MSG_POOL_SIZE    10
#define UI_THREAD_STACK     (1024 * 16)
#define UI_THREAD_PRIORITY  25
#define UI_THREAD_TICK      10
#define UI_LOOP_MIN_SLEEP_MS 2
#define UI_LOOP_MAX_SLEEP_MS 16
#define UI_MSG_BATCH_LIMIT   6

/* Screen resolution specific definitions */
#define SCREEN_WIDTH        800
#define SCREEN_HEIGHT       512
#define BASE_WIDTH          390
#define BASE_HEIGHT         450
#define SCALE_DPX(val)      LV_DPX((val) * g_scale)

/* Animation and timing */
#define ANIM_TIMEOUT        300
#define IDLE_TIME_LIMIT     20000

/* Layout constants */
#define HEADER_HEIGHT       40
#define BATTERY_OUTLINE_W   58
#define BATTERY_OUTLINE_H   33
#define HERO_SIZE           512
#define TEXT_PANEL_HEIGHT   96
#define SAFE_EMOJI_ANIM_MS  80
#define HEALTH_ART_W        420
#define HEALTH_ART_H        560
#define HEALTH_HOME_ANIM_MS 900
#define MEDICAL_UPDATE_MS   500
#define MEDICAL_VITAL_ANIM_MS 120
#define MEDICAL_TEAL        0x08c8bd
#define MEDICAL_TEAL_DARK   0x009b96
#define MEDICAL_TEAL_LIGHT  0x7fe7df
#define SOFT_WHITE          0xf7fbfa
#define MEDICAL_HOME_W      512
#define MEDICAL_HOME_H      800
#define MEDICAL_TEXT_MAIN   lv_color_hex(0x676C79)
#define MEDICAL_TEXT_SUB    lv_color_hex(0x8B92A0)
#define MEDICAL_TEXT_LIGHT  lv_color_hex(0xF9FBFF)
#define MEDICAL_SHADOW_BLUE lv_color_hex(0xAFC5E9)
#define MEDICAL_BLUE_SOFT   lv_color_hex(0xA9CCFF)
#define MEDICAL_BLUE_DEEP   lv_color_hex(0x7FA8F0)
#define MEDICAL_GOLD_SOFT   lv_color_hex(0xEDCC82)
#define MEDICAL_GOLD_DEEP   lv_color_hex(0xD5B165)
#define MEDICAL_GREEN_DEEP  lv_color_hex(0xA4D8B2)
#define MEDICAL_LILAC_SOFT  lv_color_hex(0xD7CCF4)
#define MEDICAL_LILAC_DEEP  lv_color_hex(0xA995E8)
#define MEDICAL_BG_BLUE_TOP lv_color_hex(0xBFE1FF)
#define MEDICAL_BG_BLUE_MID lv_color_hex(0xDEF4F6)
#define MEDICAL_BG_YELLOW   lv_color_hex(0xFFF4C9)
#define MEDICAL_BG_WARM_TOP lv_color_hex(0xFFF8F3)
#define MEDICAL_BG_WARM_MID lv_color_hex(0xFFF5ED)
#define MEDICAL_BG_STATUS_T lv_color_hex(0x6D95A2)
#define MEDICAL_BG_STATUS_B lv_color_hex(0xD5EEF0)
#define MEDICAL_BG_MINT_TOP lv_color_hex(0xE7FBF4)
#define MEDICAL_BG_MINT_BTM lv_color_hex(0xFFF7DF)
#define MEDICAL_BATTERY_CAPACITY_MAH 500
#define MEDICAL_BATTERY_ENERGY_CWH   185
#define MEDICAL_BATTERY_NOMINAL_MV   3700
#define MEDICAL_BATTERY_FULL_MV      4200
#define MEDICAL_TEXT_SCALE_PERCENT   86
#define LOCK_PIN_MAX_LEN             4
#define MOTION_WAKE_CHECK_MS         500
#define MOTION_WAKE_BRIGHTNESS       80
#define MOTION_SLEEP_BRIGHTNESS      0
#define MEDICAL_REMINDER_COUNT       4
#define MEDICAL_REMINDER_HIDE_MS     8000
#define MEDICAL_NOTICE_HIDE_MS       2600
#define MEDICAL_DAY_SECONDS          (24 * 60 * 60)
#define MEDICAL_REMINDER_GRACE_SECONDS 2
#define MEDICAL_NAV_DEBOUNCE_MS      180U

/*****************************************************************************
 * Type Definitions
 *****************************************************************************/
typedef enum
{
    UI_CMD_SET_STATUS = 0,
    UI_CMD_SET_OUTPUT,
    UI_CMD_SET_EMOJI,
    UI_CMD_SET_ADC,
    UI_CMD_CLEAR_INFO,
    UI_CMD_SHOW_AP_INFO,
    UI_CMD_SHOW_CONNECTING,
    UI_CMD_UPDATE_BATTERY,
    UI_CMD_UPDATE_CHARGE_STATUS
    /* UI_CMD_UPDATE_BLE_STATUS - Bluetooth not used */
} ui_cmd_t;

typedef struct
{
    ui_cmd_t cmd;
    char data[UI_MSG_DATA_SIZE];
} ui_msg_t;

typedef enum
{
    MEDICAL_PAGE_HOME = 0,
    MEDICAL_PAGE_ENV,
    MEDICAL_PAGE_HR,
    MEDICAL_PAGE_SPO2,
    MEDICAL_PAGE_DEVICE,
    MEDICAL_PAGE_TIME,
    MEDICAL_PAGE_COUNT
} medical_page_t;

typedef enum
{
    LOCK_MODE_UNLOCK = 0,
    LOCK_MODE_VERIFY_OLD,
    LOCK_MODE_SET_NEW
} lock_mode_t;

/* Container status flags */
#define CONT_IDLE           0x01
#define CONT_HIDDEN         0x02
#define CONT_DEFAULT_STATUS (CONT_IDLE | CONT_HIDDEN)

/*****************************************************************************
 * External Declarations
 *****************************************************************************/
/* Emoji images */
/* Status icons - Bluetooth not used */
/* extern const lv_image_dsc_t ble; */
/* extern const lv_image_dsc_t ble_close; */

/* Font data */
extern const unsigned char xiaozhi_font[];
extern const int xiaozhi_font_size;

/* Display port */
extern void lv_port_disp_init(void);
extern void set_brightness(rt_uint8_t percent);
extern rt_uint8_t get_brightness(void);

/*****************************************************************************
 * Static Variables
 *****************************************************************************/
/* Synchronization */
static struct rt_semaphore s_ui_init_sem;
static struct rt_messagequeue s_ui_mq;
static char s_mq_pool[UI_MSG_POOL_SIZE * sizeof(ui_msg_t)];

/* Scale factor for different screen sizes */
static float g_scale = 1.0f;

/* Container and animation */
static lv_obj_t *s_cont = NULL;
/* static uint8_t s_cont_status = CONT_DEFAULT_STATUS; */ /* Reserved for future use */
/* static uint32_t s_anim_tick = 0; */                    /* Reserved for future use */

/* LVGL objects - Main Screen */
static lv_obj_t *s_label_status;    /* Status label */
static lv_obj_t *s_label_info;      /* Info label */
static lv_obj_t *s_label_adc;       /* ADC label */
static lv_obj_t *s_label_output;    /* Output label */
static lv_obj_t *s_emoji_container;
static lv_obj_t *s_main_container;
static lv_obj_t *s_header_row;
static lv_obj_t *s_img_container;
static lv_obj_t *s_text_container;
static lv_obj_t *s_health_title_card;
static lv_obj_t *s_health_title_glow;
static lv_obj_t *s_health_pulse_dot;
static lv_obj_t *s_medical_return_btn;
static lv_obj_t *s_medical_launcher;
static lv_obj_t *s_medical_pages[MEDICAL_PAGE_COUNT];
static lv_obj_t *s_medical_lock_page;
static lv_obj_t *s_medical_lock_dots[LOCK_PIN_MAX_LEN];
static lv_obj_t *s_medical_lock_status_label;
static lv_obj_t *s_medical_lock_action_label;
static lv_obj_t *s_medical_lock_mode_label;
static lv_obj_t *s_medical_env_temp;
static lv_obj_t *s_medical_env_humi;
static lv_obj_t *s_medical_hr_value;
static lv_obj_t *s_medical_hr_status;
static lv_obj_t *s_medical_hr_hint;
static lv_obj_t *s_medical_hr_zone;
static lv_obj_t *s_medical_hr_quality;
static lv_obj_t *s_medical_hr_range;
static lv_obj_t *s_medical_spo2_value;
static lv_obj_t *s_medical_spo2_status;
static lv_obj_t *s_medical_spo2_quality;
static lv_obj_t *s_medical_spo2_range;
static lv_obj_t *s_medical_spo2_hint;
static lv_obj_t *s_medical_time_sync_state;
static lv_obj_t *s_medical_device_volt;
static lv_obj_t *s_medical_device_pct;
static lv_obj_t *s_medical_device_temp;
static lv_obj_t *s_medical_device_status;
static lv_obj_t *s_medical_device_runtime;
static lv_obj_t *s_medical_device_energy;
static lv_obj_t *s_medical_device_charge_hint;
static lv_obj_t *s_medical_time_clock;
static lv_obj_t *s_medical_time_date;
static lv_obj_t *s_medical_time_next;
static lv_obj_t *s_medical_insulin_countdown;
static lv_obj_t *s_medical_water_countdown;
static lv_obj_t *s_medical_review_countdown;
static lv_obj_t *s_medical_custom_countdown;
static lv_obj_t *s_medical_reminder_plan_label[MEDICAL_REMINDER_COUNT];
static lv_obj_t *s_medical_reminder_edit_name;
static lv_obj_t *s_medical_alarm_time;
static lv_obj_t *s_medical_reminder_overlay;
static lv_obj_t *s_medical_reminder_title;
static lv_obj_t *s_medical_reminder_body;
static lv_obj_t *s_medical_alarm_overlay;
static lv_obj_t *s_medical_alarm_title;
static lv_obj_t *s_medical_alarm_pick_hour;
static lv_obj_t *s_medical_alarm_pick_min;
static lv_obj_t *s_medical_alarm_pick_sec;
static lv_obj_t *s_medical_battery_bar;
static lv_obj_t *s_medical_battery_arc;
static lv_obj_t *s_medical_temp_arc;
static lv_obj_t *s_medical_time_arc;
static lv_timer_t *s_medical_update_timer;
static lv_timer_t *s_medical_vital_anim_timer;
static lv_timer_t *s_motion_wake_timer;
static lv_timer_t *s_medical_reminder_hide_timer;
static medical_page_t s_medical_current_page = MEDICAL_PAGE_HOME;
static volatile rt_bool_t s_xiaozhi_ui_ai_active = RT_FALSE;
static bool s_medical_launcher_deleting;
static uint32_t s_medical_nav_last_tick;
static uint32_t s_medical_last_seq;
static bool s_medical_history_ready;
static uint16_t s_medical_vital_anim_phase;
static int s_medical_live_hr = 76;
static int s_medical_live_spo2 = 98;
static bool s_medical_vital_filter_ready;
static bool s_medical_hr_spo2_valid;
static uint32_t s_medical_vital_last_seq;
static uint8_t s_medical_vital_real_streak;
static uint8_t s_medical_vital_missing_ticks;
static bool s_motion_screen_awake = true;
static uint8_t s_motion_upright_count;
static uint8_t s_motion_flat_count;
static int s_medical_now_seconds = 14 * 60 * 60 + 30 * 60;
static bool s_medical_reminder_enabled[MEDICAL_REMINDER_COUNT] = {true, true, true, true};
static int s_medical_reminder_seconds[MEDICAL_REMINDER_COUNT] = {
    18 * 60 * 60,
    10 * 60 * 60,
    16 * 60 * 60 + 40 * 60,
    21 * 60 * 60 + 30 * 60
};
static int s_medical_selected_reminder = 0;
static int s_medical_reminder_last_key[MEDICAL_REMINDER_COUNT] = {-1, -1, -1, -1};
static int s_medical_alarm_edit_seconds = 18 * 60 * 60;
static time_t s_medical_build_time;
static rt_int64_t s_medical_build_ms;
static xiaozhi_ui_health_snapshot_t s_medical_health_snapshot;
static char s_medical_lock_pin[LOCK_PIN_MAX_LEN + 1] = "1234";
static char s_medical_lock_input[LOCK_PIN_MAX_LEN + 1];
static uint8_t s_medical_lock_input_len;
static lock_mode_t s_medical_lock_mode = LOCK_MODE_UNLOCK;
static bool s_medical_boot_lock_done;
static uint32_t s_medical_lock_last_key_tick;
static lv_obj_t *s_medical_hr_heart;
static lv_obj_t *s_medical_hr_glow;
static lv_obj_t *s_medical_spo2_vessel;
static lv_obj_t *s_medical_spo2_glow;
static lv_obj_t *s_medical_temp_chart;
static lv_obj_t *s_medical_humi_chart;
static lv_obj_t *s_medical_hr_chart;
static lv_obj_t *s_medical_spo2_chart;
static lv_obj_t *s_medical_battery_chart;
static lv_chart_series_t *s_medical_temp_line;
static lv_chart_series_t *s_medical_humi_line;
static lv_chart_series_t *s_medical_hr_line;
static lv_chart_series_t *s_medical_spo2_line;
static lv_chart_series_t *s_medical_battery_line;
static int32_t s_medical_temp_points[32] = {
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28
};
static int32_t s_medical_humi_points[32] = {
    62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62,
    62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62, 62
};
static int32_t s_medical_hr_points[32] = {
    73, 74, 76, 78, 77, 75, 74, 73, 72, 74, 77, 79, 78, 76, 75, 74,
    73, 72, 74, 76, 78, 77, 75, 74, 73, 74, 76, 77, 76, 75, 74, 75
};
static int32_t s_medical_spo2_points[24] = {
    98, 98, 97, 98, 99, 98, 98, 97, 98, 98, 99, 98,
    97, 98, 98, 99, 98, 98, 97, 98, 98, 99, 98, 98
};
static int32_t s_medical_battery_points[32] = {
    76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76,
    76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76, 76
};
#if XIAOZHI_UI_ENABLE_3D
static lv_timer_t *s_emoji_init_timer;
#endif
static lv_timer_t *s_emoji_anim_timer;
static lv_timer_t *s_home_anim_timer;
static lv_obj_t *s_emoji_face;
static lv_obj_t *s_emoji_eye_l;
static lv_obj_t *s_emoji_eye_r;
static lv_obj_t *s_emoji_mouth;
static lv_obj_t *s_emoji_cheek_l;
static lv_obj_t *s_emoji_cheek_r;
static lv_obj_t *s_emoji_tear;
static lv_obj_t *s_emoji_pulse;
static lv_coord_t s_emoji_base_y;
static lv_coord_t s_emoji_face_size;
static lv_coord_t s_health_title_base_y;
static uint16_t s_emoji_anim_phase;
static uint16_t s_home_anim_phase;
static int s_current_emoji_index = 1;

/* Battery and status */
static lv_obj_t *s_battery_fill = NULL;
static lv_obj_t *s_battery_label = NULL;
/* static lv_obj_t *s_img_ble = NULL; */ /* Bluetooth not used */
static int s_battery_level = 100;

/* LVGL styles */
static lv_style_t s_style_30;
static lv_style_t s_style_24;
static lv_style_t s_style_20;
static lv_font_t *s_font_xiaozhi_22;

/* UI chrome styles */
static lv_style_t s_style_screen_bg;
static lv_style_t s_style_panel;
static lv_style_t s_style_pill;

/* Emoji resources */
static const char *s_emoji_names[EMOJI_NUM] =
{
    "neutral", "happy", "laughing", "funny", "sad", "angry",
    "crying", "loving", "sleepy", "surprised", "shocked",
    "thinking", "winking", "cool", "relaxed", "delicious",
    "kissy", "confident"
};

/*****************************************************************************
 * Private Functions
 *****************************************************************************/
static void ui_show_emoji(int index);
static int ui_find_emoji_index(const char *name);
static void set_safe_emoji_expression(int index);
static lv_obj_t *create_safe_emoji(lv_obj_t *parent, lv_coord_t scr_width, lv_coord_t scr_height) __attribute__((unused));
static void create_cloud_backdrop(lv_obj_t *parent, lv_coord_t scr_width, lv_coord_t scr_height) __attribute__((unused));
static void create_medical_badge(lv_obj_t *parent, lv_coord_t scr_width, lv_coord_t scr_height) __attribute__((unused));
static void medical_update_values(void);
static void medical_publish_health_snapshot(uint32_t shared_seq,
                                            int temp_x100,
                                            int humi_x100,
                                            int battery_mv,
                                            int hr,
                                            int spo2,
                                            bool vitals_available,
                                            bool assisted_vitals,
                                            const health_shared_data_t *shared);
static void create_medical_launcher(void);
static void medical_show_alarm_editor(int mode);
extern void xz_suspend_conversation_for_medical_ui(void);

static int medical_abs_int(int value)
{
    return (value < 0) ? -value : value;
}

static bool medical_nav_accept_click(void)
{
    uint32_t now = lv_tick_get();

    if (now - s_medical_nav_last_tick < MEDICAL_NAV_DEBOUNCE_MS)
    {
        return false;
    }

    s_medical_nav_last_tick = now;
    return true;
}

static void medical_enable_event_bubble(lv_obj_t *obj)
{
    if (obj)
    {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_EVENT_BUBBLE);
    }
}

static void motion_set_screen_awake(bool awake)
{
    if (s_motion_screen_awake == awake)
    {
        return;
    }

    s_motion_screen_awake = awake;
    set_brightness(awake ? MOTION_WAKE_BRIGHTNESS : MOTION_SLEEP_BRIGHTNESS);
}

static void motion_wake_timer_cb(lv_timer_t *timer)
{
    health_shared_data_t shared;
    int ax;
    int ay;
    int az;
    bool upright;
    bool flat;

    RT_UNUSED(timer);

    if (health_shared_read(&shared) != 0 ||
        !(shared.valid_flags & HEALTH_SHARED_VALID_ACC))
    {
        return;
    }

    ax = shared.acc_x_mg;
    ay = shared.acc_y_mg;
    az = shared.acc_z_mg;

    upright = (medical_abs_int(ax) > 650 || medical_abs_int(ay) > 650) &&
              (medical_abs_int(az) < 760);
    flat = (medical_abs_int(az) > 820) &&
           (medical_abs_int(ax) < 620) &&
           (medical_abs_int(ay) < 620);

    if (upright)
    {
        if (s_motion_upright_count < 6)
        {
            s_motion_upright_count++;
        }
        s_motion_flat_count = 0;
    }
    else if (flat)
    {
        if (s_motion_flat_count < 8)
        {
            s_motion_flat_count++;
        }
        s_motion_upright_count = 0;
    }
    else
    {
        if (s_motion_upright_count > 0)
        {
            s_motion_upright_count--;
        }
        if (s_motion_flat_count > 0)
        {
            s_motion_flat_count--;
        }
    }

    if (s_motion_upright_count >= 3)
    {
        motion_set_screen_awake(true);
    }
    else if (s_motion_flat_count >= 5)
    {
        motion_set_screen_awake(false);
    }
}

/**
 * @brief Calculate scale factor for different screen resolutions
 * @return Scale factor
 */
static float get_scale_factor(void)
{
    lv_disp_t *disp = lv_disp_get_default();
    lv_coord_t scr_width = lv_disp_get_hor_res(disp);
    lv_coord_t scr_height = lv_disp_get_ver_res(disp);

    float scale_x = (float)scr_width / BASE_WIDTH;
    float scale_y = (float)scr_height / BASE_HEIGHT;

    return (scale_x < scale_y) ? scale_x : scale_y;
}

/**
 * @brief Update battery display
 * @param level Battery level (0-100)
 */
static void update_battery_display(int level)
{
    if (level < 0) level = 0;
    if (level > 100) level = 100;
    s_battery_level = level;

    if (s_battery_fill)
    {
        int width = (int)((BATTERY_OUTLINE_W * g_scale - 6) * level / 100);
        if (width < 2 && level > 0) width = 2;
        lv_obj_set_width(s_battery_fill, width);

        if (level <= 20)
        {
            lv_obj_set_style_bg_color(s_battery_fill, lv_color_hex(0xff7f73), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        else
        {
            lv_obj_set_style_bg_color(s_battery_fill, lv_color_hex(MEDICAL_TEAL), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }

    if (s_battery_label)
    {
        lv_label_set_text_fmt(s_battery_label, "%d%%", level);
    }
}

static void style_plain_obj(lv_obj_t *obj)
{
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_margin_all(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static lv_obj_t *create_blob(lv_obj_t *parent, lv_coord_t w, lv_coord_t h,
                             lv_coord_t x, lv_coord_t y, uint32_t color, lv_opa_t opa)
{
    lv_obj_t *obj = lv_obj_create(parent);
    style_plain_obj(obj);
    lv_obj_set_size(obj, w, h);
    lv_obj_align(obj, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    return obj;
}

static lv_obj_t *create_part(lv_obj_t *parent, lv_coord_t w, lv_coord_t h,
                             lv_coord_t x, lv_coord_t y, uint32_t color, lv_opa_t opa)
{
    lv_obj_t *obj = lv_obj_create(parent);
    style_plain_obj(obj);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    return obj;
}

static void place_part(lv_obj_t *obj, lv_coord_t w, lv_coord_t h,
                       lv_coord_t x, lv_coord_t y, uint32_t color, lv_opa_t opa)
{
    if (!obj)
    {
        return;
    }

    lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, opa, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void safe_emoji_anim_timer_cb(lv_timer_t *timer)
{
    lv_coord_t bob;

    (void)timer;

    if (!s_emoji_container || !s_emoji_face)
    {
        return;
    }

    s_emoji_anim_phase++;
    bob = ((s_emoji_anim_phase / 8) & 0x01) ? SCALE_DPX(3) : 0;
    lv_obj_set_y(s_emoji_container, s_emoji_base_y + bob);

    if (s_emoji_pulse)
    {
        lv_opa_t opa = ((s_emoji_anim_phase / 10) & 0x01) ? LV_OPA_20 : LV_OPA_30;
        lv_obj_set_style_bg_opa(s_emoji_pulse, opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    if ((s_emoji_anim_phase % 54) == 2 && s_current_emoji_index != 8)
    {
        lv_coord_t blink_h = s_emoji_face_size / 28;
        if (blink_h < SCALE_DPX(3))
        {
            blink_h = SCALE_DPX(3);
        }
        lv_obj_set_height(s_emoji_eye_l, blink_h);
        lv_obj_set_height(s_emoji_eye_r, blink_h);
    }
    else if ((s_emoji_anim_phase % 54) == 5)
    {
        set_safe_emoji_expression(s_current_emoji_index);
    }
}

static lv_obj_t *create_safe_emoji(lv_obj_t *parent, lv_coord_t scr_width, lv_coord_t scr_height)
{
    lv_coord_t box = (scr_width * 72) / 100;
    lv_coord_t min_box = SCALE_DPX(250);
    lv_coord_t max_box = SCALE_DPX(330);
    lv_coord_t face;
    lv_coord_t cap_w;
    lv_coord_t cap_h;
    lv_coord_t cross;
    lv_obj_t *cap;
    lv_obj_t *cap_cross_v;
    lv_obj_t *cap_cross_h;

    if (box < min_box) box = min_box;
    if (box > max_box) box = max_box;
    if (box > scr_height - SCALE_DPX(260))
    {
        box = scr_height - SCALE_DPX(260);
    }
    if (box < SCALE_DPX(220))
    {
        box = SCALE_DPX(220);
    }

    s_emoji_container = lv_obj_create(parent);
    style_plain_obj(s_emoji_container);
    lv_obj_set_size(s_emoji_container, box, box);
    s_emoji_base_y = (scr_height - box) / 2 - SCALE_DPX(60);
    if (s_emoji_base_y < SCALE_DPX(78))
    {
        s_emoji_base_y = SCALE_DPX(78);
    }
    lv_obj_align(s_emoji_container, LV_ALIGN_TOP_MID, 0, s_emoji_base_y);
    lv_obj_set_style_bg_opa(s_emoji_container, LV_OPA_0, LV_PART_MAIN | LV_STATE_DEFAULT);

    face = (box * 76) / 100;
    s_emoji_face_size = face;

    s_emoji_pulse = create_part(s_emoji_container, face + SCALE_DPX(24), face + SCALE_DPX(24),
                                (box - face) / 2 - SCALE_DPX(12),
                                (box - face) / 2 + SCALE_DPX(2),
                                MEDICAL_TEAL_LIGHT, LV_OPA_30);

    s_emoji_face = create_part(s_emoji_container, face, face,
                               (box - face) / 2, (box - face) / 2,
                               SOFT_WHITE, LV_OPA_COVER);
    lv_obj_set_style_border_width(s_emoji_face, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(s_emoji_face, lv_color_hex(0xd8fffb), LV_PART_MAIN | LV_STATE_DEFAULT);

    cap_w = (face * 50) / 100;
    cap_h = (face * 22) / 100;
    cap = create_part(s_emoji_container, cap_w, cap_h,
                      (box - cap_w) / 2,
                      (box - face) / 2 - cap_h / 3,
                      SOFT_WHITE, LV_OPA_COVER);
    lv_obj_set_style_radius(cap, SCALE_DPX(14), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(cap, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(cap, lv_color_hex(MEDICAL_TEAL), LV_PART_MAIN | LV_STATE_DEFAULT);

    cross = cap_h / 3;
    cap_cross_v = create_part(cap, cross / 3, cross, (cap_w - cross / 3) / 2,
                              (cap_h - cross) / 2, MEDICAL_TEAL, LV_OPA_COVER);
    lv_obj_set_style_radius(cap_cross_v, SCALE_DPX(2), LV_PART_MAIN | LV_STATE_DEFAULT);
    cap_cross_h = create_part(cap, cross, cross / 3, (cap_w - cross) / 2,
                              (cap_h - cross / 3) / 2, MEDICAL_TEAL, LV_OPA_COVER);
    lv_obj_set_style_radius(cap_cross_h, SCALE_DPX(2), LV_PART_MAIN | LV_STATE_DEFAULT);

    s_emoji_eye_l = create_part(s_emoji_face, face / 9, face / 9, 0, 0, MEDICAL_TEAL_DARK, LV_OPA_COVER);
    s_emoji_eye_r = create_part(s_emoji_face, face / 9, face / 9, 0, 0, MEDICAL_TEAL_DARK, LV_OPA_COVER);
    s_emoji_mouth = create_part(s_emoji_face, face / 4, face / 14, 0, 0, MEDICAL_TEAL_DARK, LV_OPA_COVER);
    s_emoji_cheek_l = create_part(s_emoji_face, face / 9, face / 13, 0, 0, 0xffb6ad, LV_OPA_40);
    s_emoji_cheek_r = create_part(s_emoji_face, face / 9, face / 13, 0, 0, 0xffb6ad, LV_OPA_40);
    s_emoji_tear = create_part(s_emoji_face, face / 18, face / 10, 0, 0, 0x69cfff, LV_OPA_COVER);
    lv_obj_add_flag(s_emoji_tear, LV_OBJ_FLAG_HIDDEN);

    set_safe_emoji_expression(1);

    s_emoji_anim_timer = lv_timer_create(safe_emoji_anim_timer_cb, SAFE_EMOJI_ANIM_MS, RT_NULL);
    if (s_emoji_anim_timer)
    {
        lv_timer_set_repeat_count(s_emoji_anim_timer, -1);
    }

    return s_emoji_container;
}

static void set_safe_emoji_expression(int index)
{
    lv_coord_t face = s_emoji_face_size;
    lv_coord_t eye_w;
    lv_coord_t eye_h;
    lv_coord_t mouth_w;
    lv_coord_t mouth_h;
    lv_coord_t mouth_y;
    uint32_t eye_color = MEDICAL_TEAL_DARK;
    uint32_t mouth_color = MEDICAL_TEAL_DARK;
    lv_opa_t cheek_opa = LV_OPA_40;

    if (!s_emoji_face)
    {
        return;
    }

    if (index < 0)
    {
        index = 0;
    }
    s_current_emoji_index = index;

    lv_obj_set_style_bg_color(s_emoji_face, lv_color_hex(SOFT_WHITE), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(s_emoji_tear, LV_OBJ_FLAG_HIDDEN);

    eye_w = face / 9;
    eye_h = face / 12;
    mouth_w = face / 3;
    mouth_h = face / 12;
    mouth_y = (face * 62) / 100;
    cheek_opa = LV_OPA_60;

    switch (index)
    {
    case 0:  /* neutral, kept friendly on the home screen */
    case 1:  /* happy */
    case 2:  /* laughing */
    case 3:  /* funny */
    case 7:  /* loving */
    case 15: /* delicious */
    case 16: /* kissy */
    case 17: /* confident */
        eye_h = face / 12;
        mouth_w = face / 3;
        mouth_h = face / 12;
        mouth_y = (face * 62) / 100;
        cheek_opa = LV_OPA_60;
        break;

    case 4:  /* sad */
    case 6:  /* crying */
        eye_h = face / 12;
        mouth_w = face / 5;
        mouth_h = face / 17;
        mouth_y = (face * 68) / 100;
        cheek_opa = LV_OPA_20;
        place_part(s_emoji_tear, face / 18, face / 9,
                   (face * 67) / 100, (face * 47) / 100,
                   0x69cfff, LV_OPA_COVER);
        break;

    case 5:  /* angry */
        eye_w = face / 7;
        eye_h = face / 15;
        mouth_w = face / 4;
        mouth_h = face / 18;
        mouth_y = (face * 69) / 100;
        eye_color = 0xd9554f;
        mouth_color = 0xd9554f;
        cheek_opa = LV_OPA_20;
        break;

    case 8:  /* sleepy */
    case 14: /* relaxed */
        eye_w = face / 7;
        eye_h = face / 24;
        mouth_w = face / 5;
        mouth_h = face / 18;
        mouth_y = (face * 66) / 100;
        cheek_opa = LV_OPA_30;
        break;

    case 9:  /* surprised */
    case 10: /* shocked */
        eye_w = face / 8;
        eye_h = face / 8;
        mouth_w = face / 7;
        mouth_h = face / 7;
        mouth_y = (face * 61) / 100;
        cheek_opa = LV_OPA_50;
        break;

    case 11: /* thinking */
    case 12: /* winking */
    case 13: /* cool */
        mouth_w = face / 5;
        mouth_h = face / 14;
        mouth_y = (face * 65) / 100;
        break;

    default:
        break;
    }

    place_part(s_emoji_eye_l, eye_w, eye_h, (face * 31) / 100, (face * 38) / 100,
               eye_color, LV_OPA_COVER);
    place_part(s_emoji_eye_r, eye_w, eye_h, (face * 61) / 100, (face * 38) / 100,
               eye_color, LV_OPA_COVER);
    place_part(s_emoji_mouth, mouth_w, mouth_h, (face - mouth_w) / 2, mouth_y,
               mouth_color, LV_OPA_COVER);
    place_part(s_emoji_cheek_l, face / 9, face / 13, (face * 20) / 100, (face * 55) / 100,
               0xffb6ad, cheek_opa);
    place_part(s_emoji_cheek_r, face / 9, face / 13, (face * 70) / 100, (face * 55) / 100,
               0xffb6ad, cheek_opa);
}

static void create_cloud_backdrop(lv_obj_t *parent, lv_coord_t scr_width, lv_coord_t scr_height)
{
    lv_coord_t base_w = (scr_width * 74) / 100;
    lv_coord_t base_h = (scr_height * 33) / 100;
    lv_coord_t base_x = (scr_width - base_w) / 2;
    lv_coord_t base_y = (scr_height * 22) / 100;

    create_blob(parent, base_w, base_h,
                base_x, base_y + SCALE_DPX(14),
                0x49b9b3, LV_OPA_20);

    create_blob(parent, base_w, base_h, base_x, base_y, SOFT_WHITE, LV_OPA_COVER);
    create_blob(parent, base_w / 2, base_w / 2,
                (scr_width - base_w / 2) / 2, base_y - base_h / 3,
                SOFT_WHITE, LV_OPA_COVER);
    create_blob(parent, base_w / 2, base_h,
                base_x - base_w / 7, base_y + base_h / 8,
                SOFT_WHITE, LV_OPA_COVER);
    create_blob(parent, base_w / 2, base_h,
                base_x + base_w - base_w / 3, base_y + base_h / 8,
                SOFT_WHITE, LV_OPA_COVER);

    create_blob(parent, SCALE_DPX(42), SCALE_DPX(42),
                base_x + base_w / 7, base_y + base_h / 2,
                MEDICAL_TEAL, LV_OPA_COVER);
    create_blob(parent, SCALE_DPX(42), SCALE_DPX(42),
                base_x + base_w - base_w / 7 - SCALE_DPX(42), base_y + base_h / 2,
                MEDICAL_TEAL, LV_OPA_COVER);
}

static void create_medical_badge(lv_obj_t *parent, lv_coord_t scr_width, lv_coord_t scr_height)
{
    lv_coord_t badge = SCALE_DPX(42);
    lv_coord_t x_offset = (scr_width * 28) / 100;
    lv_coord_t y_offset = (scr_height * 57) / 100;

    lv_obj_t *box = lv_obj_create(parent);
    style_plain_obj(box);
    lv_obj_set_size(box, badge, badge);
    lv_obj_align(box, LV_ALIGN_TOP_MID, x_offset, y_offset);
    lv_obj_set_style_radius(box, SCALE_DPX(10), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(box, lv_color_hex(SOFT_WHITE), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(box, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(box, lv_color_hex(MEDICAL_TEAL), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *v = lv_obj_create(box);
    style_plain_obj(v);
    lv_obj_set_size(v, badge / 5, badge * 3 / 5);
    lv_obj_center(v);
    lv_obj_set_style_bg_color(v, lv_color_hex(MEDICAL_TEAL), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *h = lv_obj_create(box);
    style_plain_obj(h);
    lv_obj_set_size(h, badge * 3 / 5, badge / 5);
    lv_obj_center(h);
    lv_obj_set_style_bg_color(h, lv_color_hex(MEDICAL_TEAL), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(h, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void medical_launcher_delete_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_DELETE)
    {
        if (s_emoji_anim_timer)
        {
            lv_timer_resume(s_emoji_anim_timer);
        }
        if (s_home_anim_timer)
        {
            lv_timer_resume(s_home_anim_timer);
        }
        if (s_medical_update_timer)
        {
            lv_timer_delete(s_medical_update_timer);
            s_medical_update_timer = NULL;
        }
        if (s_medical_vital_anim_timer)
        {
            lv_timer_delete(s_medical_vital_anim_timer);
            s_medical_vital_anim_timer = NULL;
        }
        if (s_medical_reminder_hide_timer)
        {
            lv_timer_delete(s_medical_reminder_hide_timer);
            s_medical_reminder_hide_timer = NULL;
        }

        s_medical_launcher_deleting = false;
        s_medical_launcher = NULL;
        memset(s_medical_pages, 0, sizeof(s_medical_pages));
        s_medical_lock_page = NULL;
        memset(s_medical_lock_dots, 0, sizeof(s_medical_lock_dots));
        s_medical_lock_status_label = NULL;
        s_medical_lock_action_label = NULL;
        s_medical_lock_mode_label = NULL;
        s_medical_env_temp = NULL;
        s_medical_env_humi = NULL;
        s_medical_hr_value = NULL;
        s_medical_hr_status = NULL;
        s_medical_hr_hint = NULL;
        s_medical_hr_zone = NULL;
        s_medical_hr_quality = NULL;
        s_medical_hr_range = NULL;
        s_medical_spo2_value = NULL;
        s_medical_spo2_status = NULL;
        s_medical_spo2_quality = NULL;
        s_medical_spo2_range = NULL;
        s_medical_spo2_hint = NULL;
        s_medical_time_sync_state = NULL;
        s_medical_device_volt = NULL;
        s_medical_device_pct = NULL;
        s_medical_device_temp = NULL;
        s_medical_device_status = NULL;
        s_medical_device_runtime = NULL;
        s_medical_device_energy = NULL;
        s_medical_device_charge_hint = NULL;
        s_medical_time_clock = NULL;
        s_medical_time_date = NULL;
        s_medical_time_next = NULL;
        s_medical_insulin_countdown = NULL;
        s_medical_water_countdown = NULL;
        s_medical_review_countdown = NULL;
        s_medical_custom_countdown = NULL;
        for (int i = 0; i < MEDICAL_REMINDER_COUNT; i++)
        {
            s_medical_reminder_plan_label[i] = NULL;
        }
        s_medical_reminder_edit_name = NULL;
        s_medical_alarm_time = NULL;
        s_medical_reminder_overlay = NULL;
        s_medical_reminder_title = NULL;
        s_medical_reminder_body = NULL;
        s_medical_alarm_overlay = NULL;
        s_medical_alarm_title = NULL;
        s_medical_alarm_pick_hour = NULL;
        s_medical_alarm_pick_min = NULL;
        s_medical_alarm_pick_sec = NULL;
        s_medical_battery_bar = NULL;
        s_medical_battery_arc = NULL;
        s_medical_temp_arc = NULL;
        s_medical_time_arc = NULL;
        s_medical_hr_heart = NULL;
        s_medical_hr_glow = NULL;
        s_medical_spo2_vessel = NULL;
        s_medical_spo2_glow = NULL;
        s_medical_temp_chart = NULL;
        s_medical_humi_chart = NULL;
        s_medical_hr_chart = NULL;
        s_medical_spo2_chart = NULL;
        s_medical_battery_chart = NULL;
        s_medical_temp_line = NULL;
        s_medical_humi_line = NULL;
        s_medical_hr_line = NULL;
        s_medical_spo2_line = NULL;
        s_medical_battery_line = NULL;
    }
}

static void medical_launcher_enter_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    if (!medical_nav_accept_click() || s_medical_launcher_deleting)
    {
        return;
    }

    if (s_medical_launcher)
    {
        s_medical_launcher_deleting = true;
        lv_obj_add_flag(s_medical_launcher, LV_OBJ_FLAG_HIDDEN);
        lv_obj_delete_async(s_medical_launcher);
    }

    s_xiaozhi_ui_ai_active = RT_TRUE;

    if (s_label_status) lv_label_set_text(s_label_status, "就绪");
    if (s_label_info) lv_label_set_text(s_label_info, " ");
    if (s_label_output) lv_label_set_text(s_label_output, "我在，请说");
    ui_show_emoji(ui_find_emoji_index("happy"));
}

static void medical_return_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    if (!medical_nav_accept_click())
    {
        return;
    }

    s_xiaozhi_ui_ai_active = RT_FALSE;
    xz_suspend_conversation_for_medical_ui();
    create_medical_launcher();
}

static void create_medical_return_button(lv_obj_t *parent)
{
    if (s_medical_return_btn)
    {
        lv_obj_delete(s_medical_return_btn);
        s_medical_return_btn = NULL;
    }

    s_medical_return_btn = lv_obj_create(parent);
    style_plain_obj(s_medical_return_btn);
    lv_obj_set_size(s_medical_return_btn, SCALE_DPX(62), SCALE_DPX(42));
    lv_obj_align(s_medical_return_btn, LV_ALIGN_TOP_LEFT, SCALE_DPX(16), SCALE_DPX(58));
    lv_obj_set_style_radius(s_medical_return_btn, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(s_medical_return_btn, lv_color_hex(SOFT_WHITE), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(s_medical_return_btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(s_medical_return_btn, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(s_medical_return_btn, lv_color_hex(MEDICAL_TEAL), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(s_medical_return_btn, SCALE_DPX(4), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(s_medical_return_btn, lv_color_hex(0x68DAD2), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(s_medical_return_btn, LV_OPA_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(s_medical_return_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_medical_return_btn, medical_return_event_cb, LV_EVENT_CLICKED, RT_NULL);

    lv_obj_t *label = lv_label_create(s_medical_return_btn);
    lv_label_set_text(label, "杩斿洖");
    lv_obj_set_style_text_font(label, &my_font_16, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x03605d), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(label, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_24, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(label);
}

static void medical_switch_page(medical_page_t page)
{
    int i;

    if (page < MEDICAL_PAGE_HOME || page >= MEDICAL_PAGE_COUNT)
    {
        page = MEDICAL_PAGE_HOME;
    }

    s_medical_current_page = page;

    for (i = 0; i < MEDICAL_PAGE_COUNT; i++)
    {
        if (!s_medical_pages[i])
        {
            continue;
        }

        if (i == page)
        {
            lv_obj_clear_flag(s_medical_pages[i], LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            lv_obj_add_flag(s_medical_pages[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (s_medical_vital_anim_timer)
    {
        if (page == MEDICAL_PAGE_HR || page == MEDICAL_PAGE_SPO2)
        {
            lv_timer_resume(s_medical_vital_anim_timer);
        }
        else
        {
            lv_timer_pause(s_medical_vital_anim_timer);
        }
    }
}

static void medical_nav_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    if (!medical_nav_accept_click())
    {
        return;
    }

    medical_switch_page((medical_page_t)(uintptr_t)lv_event_get_user_data(e));
}

static void medical_add_nav(lv_obj_t *obj, medical_page_t page)
{
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj, medical_nav_event_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)page);
}

static lv_obj_t *create_medical_launcher_layer(lv_obj_t *parent, lv_coord_t w, lv_coord_t h)
{
    lv_obj_t *obj = lv_obj_create(parent);
    style_plain_obj(obj);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    return obj;
}

static void set_medical_vertical_bg(lv_obj_t *obj, lv_color_t top, lv_color_t bottom)
{
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(obj, top, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(obj, bottom, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static lv_obj_t *create_medical_blur_blob(lv_obj_t *parent, lv_coord_t w, lv_coord_t h,
                                          lv_color_t color, lv_opa_t opa)
{
    lv_obj_t *obj = create_medical_launcher_layer(parent, w, h);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(obj, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    return obj;
}

static lv_obj_t *create_medical_round_panel(lv_obj_t *parent, lv_coord_t w, lv_coord_t h,
                                            lv_color_t top, lv_color_t bottom, lv_opa_t opa)
{
    lv_obj_t *obj = create_medical_launcher_layer(parent, w, h);
    lv_obj_set_style_radius(obj, 28, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(obj, opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(obj, top, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(obj, bottom, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(obj, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(obj, MEDICAL_SHADOW_BLUE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(obj, LV_OPA_10, LV_PART_MAIN | LV_STATE_DEFAULT);
    return obj;
}

static lv_obj_t *create_medical_text(lv_obj_t *parent, const lv_font_t *font,
                                     lv_color_t color, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    return label;
}

static void medical_label_set_text_if_changed(lv_obj_t *label, const char *text)
{
    const char *old_text;

    if (!label || !text)
    {
        return;
    }

    old_text = lv_label_get_text(label);
    if (old_text && strcmp(old_text, text) == 0)
    {
        return;
    }

    lv_label_set_text(label, text);
}

static void medical_label_set_text_fmt_if_changed(lv_obj_t *label, const char *fmt, ...)
{
    char buf[96];
    va_list args;

    if (!label || !fmt)
    {
        return;
    }

    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    medical_label_set_text_if_changed(label, buf);
}

static void medical_bar_set_value_if_changed(lv_obj_t *bar, int32_t value)
{
    if (bar && lv_bar_get_value(bar) != value)
    {
        lv_bar_set_value(bar, value, LV_ANIM_OFF);
    }
}

static void medical_arc_set_value_if_changed(lv_obj_t *arc, int32_t value)
{
    if (arc && lv_arc_get_value(arc) != value)
    {
        lv_arc_set_value(arc, value);
    }
}

static lv_obj_t *create_medical_ttf_text(lv_obj_t *parent, lv_color_t color, const char *text)
{
    return create_medical_text(parent,
                               s_font_xiaozhi_22 ? s_font_xiaozhi_22 : &my_font_16,
                               color,
                               text);
}

static void scale_medical_text(lv_obj_t *obj, uint16_t scale)
{
    scale = (uint16_t)((uint32_t)scale * MEDICAL_TEXT_SCALE_PERCENT / 100);
    lv_obj_set_style_transform_scale(obj, scale, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transform_pivot_x(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transform_pivot_y(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void scale_medical_title(lv_obj_t *obj, uint16_t scale)
{
    lv_coord_t w;
    lv_coord_t h;

    scale = (uint16_t)((uint32_t)scale * MEDICAL_TEXT_SCALE_PERCENT / 100);
    lv_obj_update_layout(obj);
    w = lv_obj_get_width(obj);
    h = lv_obj_get_height(obj);
    lv_obj_set_style_transform_scale(obj, scale, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transform_pivot_x(obj, w / 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transform_pivot_y(obj, h / 2, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static lv_obj_t *create_medical_back_button(lv_obj_t *parent)
{
    lv_obj_t *btn = create_medical_round_panel(parent, 128, 58,
                                              lv_color_hex(0xC8DEFF),
                                              lv_color_hex(0x98BDF5), LV_OPA_80);
    lv_obj_align(btn, LV_ALIGN_TOP_LEFT, -10, 28);
    lv_obj_set_style_radius(btn, 28, LV_PART_MAIN | LV_STATE_DEFAULT);
    medical_add_nav(btn, MEDICAL_PAGE_HOME);

    lv_obj_t *icon = create_medical_text(btn, &lv_font_montserrat_24, lv_color_white(), LV_SYMBOL_LEFT);
    lv_obj_center(icon);
    lv_obj_set_x(icon, 8);
    medical_enable_event_bubble(icon);
    return btn;
}

static lv_obj_t *create_medical_action_button(lv_obj_t *parent, lv_coord_t w, lv_coord_t h,
                                              lv_color_t top, lv_color_t bottom,
                                              const char *symbol, const char *text)
{
    lv_obj_t *btn = create_medical_round_panel(parent, w, h, top, bottom, LV_OPA_COVER);
    lv_obj_set_style_radius(btn, 26, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(btn, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(btn, LV_OPA_70, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(btn, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_20, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *icon = create_medical_text(btn, &lv_font_montserrat_20, lv_color_white(), symbol);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 24, 0);
    medical_enable_event_bubble(icon);

    lv_obj_t *label = create_medical_ttf_text(btn, lv_color_white(), text);
    lv_obj_align_to(label, icon, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    medical_enable_event_bubble(label);
    return btn;
}

static void medical_reminder_close_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    if (s_medical_reminder_hide_timer)
    {
        lv_timer_pause(s_medical_reminder_hide_timer);
        lv_timer_set_repeat_count(s_medical_reminder_hide_timer, 1);
    }
    if (s_medical_reminder_overlay)
    {
        lv_obj_add_flag(s_medical_reminder_overlay, LV_OBJ_FLAG_HIDDEN);
    }
}

static void medical_reminder_hide_timer_cb(lv_timer_t *timer)
{
    RT_UNUSED(timer);

    if (s_medical_reminder_overlay)
    {
        lv_obj_add_flag(s_medical_reminder_overlay, LV_OBJ_FLAG_HIDDEN);
    }
}

static void medical_play_reminder_sound(void)
{
    wavplayer_stop();
    wavplayer_volume_set(80);
    if (wavplayer_play("/webnet/ding.wav") != 0)
    {
        if (wavplayer_play("/webnet/power_on.wav") != 0)
        {
            LOG_W("medical reminder sound failed");
        }
    }
}

static void medical_show_reminder(const char *title, const char *body, bool audible)
{
    lv_obj_t *panel;
    lv_obj_t *btn;
    lv_obj_t *label;
    uint32_t hide_ms = audible ? MEDICAL_REMINDER_HIDE_MS : MEDICAL_NOTICE_HIDE_MS;

    if (!s_medical_launcher)
    {
        if (audible)
        {
            medical_play_reminder_sound();
        }
        return;
    }
    if (s_medical_lock_page && !lv_obj_has_flag(s_medical_lock_page, LV_OBJ_FLAG_HIDDEN))
    {
        if (audible)
        {
            medical_play_reminder_sound();
        }
        return;
    }

    motion_set_screen_awake(true);
    if (audible)
    {
        medical_play_reminder_sound();
    }

    if (!s_medical_reminder_overlay)
    {
        s_medical_reminder_overlay = create_medical_launcher_layer(s_medical_launcher,
                                                                   MEDICAL_HOME_W,
                                                                   MEDICAL_HOME_H);
        lv_obj_center(s_medical_reminder_overlay);
        lv_obj_set_style_bg_color(s_medical_reminder_overlay, lv_color_hex(0xDCEBEE),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(s_medical_reminder_overlay, LV_OPA_80,
                                LV_PART_MAIN | LV_STATE_DEFAULT);

        panel = create_medical_round_panel(s_medical_reminder_overlay, 420, 250,
                                           lv_color_hex(0xFFFFFF),
                                           lv_color_hex(0xF0F8FF), LV_OPA_COVER);
        lv_obj_center(panel);
        lv_obj_set_style_radius(panel, 34, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panel, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panel, lv_color_hex(MEDICAL_TEAL), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_opa(panel, LV_OPA_20, LV_PART_MAIN | LV_STATE_DEFAULT);

        lv_obj_t *icon_bg = create_medical_round_panel(panel, 72, 72,
                                                       lv_color_hex(0x9ED2FF),
                                                       lv_color_hex(0x74B6F3), LV_OPA_COVER);
        lv_obj_set_style_radius(icon_bg, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(icon_bg, LV_ALIGN_TOP_MID, 0, 22);
        label = create_medical_text(icon_bg, &lv_font_montserrat_24, lv_color_white(), LV_SYMBOL_BELL);
        lv_obj_center(label);

        s_medical_reminder_title = create_medical_ttf_text(panel, MEDICAL_TEXT_MAIN, "健康提醒");
        lv_obj_set_width(s_medical_reminder_title, 340);
        lv_obj_set_style_text_align(s_medical_reminder_title, LV_TEXT_ALIGN_CENTER,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(s_medical_reminder_title, LV_ALIGN_TOP_MID, 0, 106);

        s_medical_reminder_body = create_medical_ttf_text(panel, MEDICAL_TEXT_SUB, "");
        lv_obj_set_width(s_medical_reminder_body, 350);
        lv_obj_set_style_text_align(s_medical_reminder_body, LV_TEXT_ALIGN_CENTER,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(s_medical_reminder_body, LV_ALIGN_TOP_MID, 0, 146);

        btn = create_medical_action_button(panel, 150, 46,
                                           lv_color_hex(MEDICAL_TEAL_LIGHT), lv_color_hex(MEDICAL_TEAL),
                                           LV_SYMBOL_OK, "知道了");
        lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -18);
        lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(btn, medical_reminder_close_event_cb, LV_EVENT_CLICKED, RT_NULL);
    }

    medical_label_set_text_if_changed(s_medical_reminder_title, title);
    medical_label_set_text_if_changed(s_medical_reminder_body, body);
    lv_obj_set_style_bg_opa(s_medical_reminder_overlay,
                            LV_OPA_80,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(s_medical_reminder_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_medical_reminder_overlay);

    if (!s_medical_reminder_hide_timer)
    {
        s_medical_reminder_hide_timer = lv_timer_create(medical_reminder_hide_timer_cb,
                                                        hide_ms, RT_NULL);
        if (s_medical_reminder_hide_timer)
        {
            lv_timer_set_auto_delete(s_medical_reminder_hide_timer, false);
        }
    }
    if (s_medical_reminder_hide_timer)
    {
        lv_timer_pause(s_medical_reminder_hide_timer);
        lv_timer_set_period(s_medical_reminder_hide_timer, hide_ms);
        lv_timer_set_repeat_count(s_medical_reminder_hide_timer, 1);
        lv_timer_reset(s_medical_reminder_hide_timer);
        lv_timer_resume(s_medical_reminder_hide_timer);
    }

}

static void medical_trigger_reminder(int index, int key, const char *title, const char *body)
{
    if (index < 0 || index >= MEDICAL_REMINDER_COUNT)
    {
        return;
    }
    if (!s_medical_reminder_enabled[index])
    {
        return;
    }
    if (s_medical_reminder_last_key[index] == key)
    {
        return;
    }

    s_medical_reminder_last_key[index] = key;
    LOG_I("medical reminder trigger index=%d key=%d", index, key);
    medical_show_reminder(title, body, true);
}

static bool medical_reminder_due(int now_seconds, int target_seconds)
{
    int elapsed = now_seconds - target_seconds;

    if (elapsed < 0)
    {
        elapsed += MEDICAL_DAY_SECONDS;
    }

    return elapsed <= MEDICAL_REMINDER_GRACE_SECONDS;
}

static void medical_check_reminders(const struct tm *now_tm, int now_seconds)
{
    int day_base;

    if (!now_tm)
    {
        return;
    }

    day_base = now_tm->tm_yday * MEDICAL_DAY_SECONDS;

    if (s_medical_reminder_enabled[0] &&
        medical_reminder_due(now_seconds, s_medical_reminder_seconds[0]))
    {
        medical_trigger_reminder(0,
                                 day_base + s_medical_reminder_seconds[0],
                                 "胰岛素提醒",
                                 "餐前时间到了，请按医嘱完成记录。");
    }
    if (s_medical_reminder_enabled[1] &&
        medical_reminder_due(now_seconds, s_medical_reminder_seconds[1]))
    {
        medical_trigger_reminder(1,
                                 day_base + s_medical_reminder_seconds[1],
                                 "补水提醒",
                                 "该喝水了，少量多次更舒服。");
    }
    if (s_medical_reminder_enabled[2] &&
        medical_reminder_due(now_seconds, s_medical_reminder_seconds[2]))
    {
        medical_trigger_reminder(2,
                                 day_base + s_medical_reminder_seconds[2],
                                 "体征复查",
                                 "建议复测心率、血氧与环境数据。");
    }
    if (s_medical_reminder_enabled[3] &&
        medical_reminder_due(now_seconds, s_medical_reminder_seconds[3]))
    {
        medical_trigger_reminder(3,
                                 day_base + s_medical_reminder_seconds[3],
                                 "自定义闹钟",
                                 "你设置的健康提醒时间到了。");
    }
}

static void medical_reminder_card_event_cb(lv_event_t *e)
{
    int mode;

    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    if (!medical_nav_accept_click())
    {
        return;
    }

    mode = (int)(intptr_t)lv_event_get_user_data(e);
    if (mode < 0 || mode >= MEDICAL_REMINDER_COUNT)
    {
        return;
    }

    s_medical_selected_reminder = mode;
    s_medical_reminder_enabled[mode] = true;
    s_medical_alarm_edit_seconds = s_medical_reminder_seconds[mode];
    medical_show_alarm_editor(mode);
    medical_update_values();
}

static lv_obj_t *create_medical_reminder_card(lv_obj_t *parent,
                                              lv_coord_t x, lv_coord_t y,
                                              lv_color_t top, lv_color_t bottom,
                                              const char *symbol,
                                              const char *title,
                                              const char *sub,
                                              int mode,
                                              lv_obj_t **value_out)
{
    RT_UNUSED(sub);

    lv_obj_t *card = create_medical_round_panel(parent, 190, 102, top, bottom, LV_OPA_COVER);
    lv_obj_align(card, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_style_radius(card, 30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(card, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(card, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(card, LV_OPA_80, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(card, medical_reminder_card_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)mode);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(card, bottom, LV_PART_MAIN | LV_STATE_PRESSED);

    lv_obj_t *icon = create_medical_text(card, &lv_font_montserrat_20, lv_color_white(), symbol);
    lv_obj_align(icon, LV_ALIGN_TOP_LEFT, 18, 16);
    medical_enable_event_bubble(icon);

    lv_obj_t *title_label = create_medical_ttf_text(card, lv_color_white(), title);
    lv_obj_align(title_label, LV_ALIGN_TOP_LEFT, 50, 14);
    medical_enable_event_bubble(title_label);

    if (mode >= 0 && mode < MEDICAL_REMINDER_COUNT)
    {
        s_medical_reminder_plan_label[mode] = NULL;
    }

    *value_out = create_medical_text(card, &lv_font_montserrat_20, lv_color_white(), "--:--");
    lv_obj_align(*value_out, LV_ALIGN_BOTTOM_RIGHT, -18, -18);
    scale_medical_text(*value_out, 150);
    medical_enable_event_bubble(*value_out);

    return card;
}

static void medical_alarm_adjust_event_cb(lv_event_t *e)
{
    int delta;

    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    delta = (int)(intptr_t)lv_event_get_user_data(e);
    if (s_medical_selected_reminder < 0 || s_medical_selected_reminder >= MEDICAL_REMINDER_COUNT)
    {
        s_medical_selected_reminder = 0;
    }

    s_medical_alarm_edit_seconds += delta;
    while (s_medical_alarm_edit_seconds < 0)
    {
        s_medical_alarm_edit_seconds += MEDICAL_DAY_SECONDS;
    }
    while (s_medical_alarm_edit_seconds >= MEDICAL_DAY_SECONDS)
    {
        s_medical_alarm_edit_seconds -= MEDICAL_DAY_SECONDS;
    }

    medical_label_set_text_fmt_if_changed(s_medical_alarm_pick_hour, "%02d", s_medical_alarm_edit_seconds / 3600);
    medical_label_set_text_fmt_if_changed(s_medical_alarm_pick_min, "%02d", (s_medical_alarm_edit_seconds / 60) % 60);
    medical_label_set_text_fmt_if_changed(s_medical_alarm_pick_sec, "%02d", s_medical_alarm_edit_seconds % 60);
}

static lv_obj_t *create_medical_alarm_stepper(lv_obj_t *parent,
                                              lv_coord_t x, lv_coord_t y,
                                              const char *symbol,
                                              int delta)
{
    lv_obj_t *btn = create_medical_round_panel(parent, 54, 44,
                                              lv_color_hex(0xFFFFFF),
                                              lv_color_hex(0xECF5FF), LV_OPA_COVER);
    lv_obj_align(btn, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_style_radius(btn, 22, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(btn, lv_color_hex(0xC2D7F2), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(btn, medical_alarm_adjust_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)delta);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0xDAECFF), LV_PART_MAIN | LV_STATE_PRESSED);

    lv_obj_t *label = create_medical_text(btn, &lv_font_montserrat_24, MEDICAL_TEXT_MAIN, symbol);
    lv_obj_center(label);
    lv_obj_add_flag(label, LV_OBJ_FLAG_EVENT_BUBBLE);
    return btn;
}

static void medical_alarm_editor_close_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    if (s_medical_alarm_overlay)
    {
        lv_obj_add_flag(s_medical_alarm_overlay, LV_OBJ_FLAG_HIDDEN);
    }
}

static void medical_alarm_editor_save_event_cb(lv_event_t *e)
{
    int index;

    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    index = s_medical_selected_reminder;
    if (index < 0 || index >= MEDICAL_REMINDER_COUNT)
    {
        index = 0;
    }

    while (s_medical_alarm_edit_seconds < 0)
    {
        s_medical_alarm_edit_seconds += MEDICAL_DAY_SECONDS;
    }
    s_medical_alarm_edit_seconds %= MEDICAL_DAY_SECONDS;

    s_medical_reminder_seconds[index] = s_medical_alarm_edit_seconds;
    s_medical_reminder_enabled[index] = true;
    s_medical_reminder_last_key[index] = -1;

    if (s_medical_alarm_overlay)
    {
        lv_obj_add_flag(s_medical_alarm_overlay, LV_OBJ_FLAG_HIDDEN);
    }
    medical_update_values();
    medical_show_reminder("提醒已保存", "到点会弹窗并播放提示音。", false);
}

static lv_obj_t *create_medical_alarm_time_column(lv_obj_t *parent,
                                                  lv_coord_t x,
                                                  const char *caption,
                                                  lv_obj_t **value_out,
                                                  int delta)
{
    lv_obj_t *col = create_medical_launcher_layer(parent, 96, 190);
    lv_obj_align(col, LV_ALIGN_TOP_LEFT, x, 120);

    create_medical_alarm_stepper(col, 21, 0, LV_SYMBOL_UP, delta);

    lv_obj_t *value = create_medical_round_panel(col, 92, 60,
                                                 lv_color_hex(0xFFFFFF),
                                                 lv_color_hex(0xF5FAFF), LV_OPA_COVER);
    lv_obj_align(value, LV_ALIGN_TOP_MID, 0, 56);
    lv_obj_set_style_radius(value, 24, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(value, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(value, lv_color_hex(0xBFD7F4), LV_PART_MAIN | LV_STATE_DEFAULT);

    *value_out = create_medical_text(value, &lv_font_montserrat_24, MEDICAL_TEXT_MAIN, "00");
    lv_obj_center(*value_out);

    create_medical_alarm_stepper(col, 21, 130, LV_SYMBOL_DOWN, -delta);

    lv_obj_t *label = create_medical_ttf_text(col, MEDICAL_TEXT_SUB, caption);
    lv_obj_set_width(label, 96);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 98);
    return col;
}

static void medical_show_alarm_editor(int mode)
{
    static const char *names[MEDICAL_REMINDER_COUNT] = {"胰岛素", "补水", "复查", "自定义"};
    char time_buf[16];
    lv_obj_t *panel;
    lv_obj_t *btn;
    lv_obj_t *tip;

    if (!s_medical_launcher)
    {
        return;
    }

    if (mode < 0 || mode >= MEDICAL_REMINDER_COUNT)
    {
        mode = 0;
    }

    s_medical_selected_reminder = mode;
    s_medical_alarm_edit_seconds = s_medical_reminder_seconds[mode];

    if (!s_medical_alarm_overlay)
    {
        s_medical_alarm_overlay = create_medical_launcher_layer(s_medical_launcher,
                                                                MEDICAL_HOME_W,
                                                                MEDICAL_HOME_H);
        lv_obj_center(s_medical_alarm_overlay);
        lv_obj_set_style_bg_color(s_medical_alarm_overlay, lv_color_hex(0x40545E),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(s_medical_alarm_overlay, LV_OPA_70,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(s_medical_alarm_overlay, LV_OBJ_FLAG_HIDDEN);

        panel = create_medical_round_panel(s_medical_alarm_overlay, 432, 390,
                                           lv_color_hex(0xFFFFFF),
                                           lv_color_hex(0xF4FAFF), LV_OPA_COVER);
        lv_obj_align(panel, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_style_radius(panel, 34, LV_PART_MAIN | LV_STATE_DEFAULT);

        s_medical_alarm_title = create_medical_ttf_text(panel, MEDICAL_TEXT_MAIN, "设置提醒");
        lv_obj_set_width(s_medical_alarm_title, 360);
        lv_obj_set_style_text_align(s_medical_alarm_title, LV_TEXT_ALIGN_CENTER,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(s_medical_alarm_title, LV_ALIGN_TOP_MID, 0, 30);
        scale_medical_text(s_medical_alarm_title, 250);

        tip = create_medical_ttf_text(panel, MEDICAL_TEXT_SUB, "精确到秒，点击保存后生效");
        lv_obj_set_width(tip, 360);
        lv_obj_set_style_text_align(tip, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(tip, LV_ALIGN_TOP_MID, 0, 76);

        create_medical_alarm_time_column(panel, 56, "时", &s_medical_alarm_pick_hour, 3600);
        create_medical_alarm_time_column(panel, 168, "分", &s_medical_alarm_pick_min, 60);
        create_medical_alarm_time_column(panel, 280, "秒", &s_medical_alarm_pick_sec, 1);

        btn = create_medical_action_button(panel, 150, 50,
                                           lv_color_hex(0xEEF4FF),
                                           lv_color_hex(0xDCE9FF),
                                           LV_SYMBOL_CLOSE, "取消");
        lv_obj_align(btn, LV_ALIGN_BOTTOM_LEFT, 44, -24);
        lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(btn, medical_alarm_editor_close_event_cb, LV_EVENT_CLICKED, RT_NULL);

        btn = create_medical_action_button(panel, 150, 50,
                                           lv_color_hex(MEDICAL_TEAL_LIGHT),
                                           lv_color_hex(MEDICAL_TEAL),
                                           LV_SYMBOL_OK, "保存");
        lv_obj_align(btn, LV_ALIGN_BOTTOM_RIGHT, -44, -24);
        lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(btn, medical_alarm_editor_save_event_cb, LV_EVENT_CLICKED, RT_NULL);
    }

    snprintf(time_buf, sizeof(time_buf), "%s提醒", names[mode]);
    medical_label_set_text_if_changed(s_medical_alarm_title, time_buf);
    medical_label_set_text_fmt_if_changed(s_medical_alarm_pick_hour, "%02d", s_medical_alarm_edit_seconds / 3600);
    medical_label_set_text_fmt_if_changed(s_medical_alarm_pick_min, "%02d", (s_medical_alarm_edit_seconds / 60) % 60);
    medical_label_set_text_fmt_if_changed(s_medical_alarm_pick_sec, "%02d", s_medical_alarm_edit_seconds % 60);
    lv_obj_clear_flag(s_medical_alarm_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_medical_alarm_overlay);
}

static lv_obj_t *create_medical_metric_chip(lv_obj_t *parent,
                                            lv_coord_t x, lv_coord_t y,
                                            lv_coord_t w,
                                            lv_color_t color,
                                            const char *label,
                                            const char *value) __attribute__((unused));
static lv_obj_t *create_medical_metric_chip(lv_obj_t *parent,
                                            lv_coord_t x, lv_coord_t y,
                                            lv_coord_t w,
                                            lv_color_t color,
                                            const char *label,
                                            const char *value)
{
    lv_obj_t *chip = create_medical_round_panel(parent, w, 54,
                                               lv_color_hex(0xFFFFFF),
                                               lv_color_hex(0xF6FAFF), LV_OPA_90);
    lv_obj_align(chip, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_style_radius(chip, 22, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(chip, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(chip, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(chip, LV_OPA_50, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *dot = create_medical_launcher_layer(chip, 10, 10);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dot, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(dot, LV_ALIGN_LEFT_MID, 16, 0);

    lv_obj_t *label_obj = create_medical_ttf_text(chip, MEDICAL_TEXT_SUB, label);
    lv_obj_align(label_obj, LV_ALIGN_TOP_LEFT, 34, 8);

    lv_obj_t *value_obj = create_medical_ttf_text(chip, MEDICAL_TEXT_MAIN, value);
    lv_obj_align(value_obj, LV_ALIGN_BOTTOM_LEFT, 34, -7);
    return value_obj;
}

static lv_obj_t *create_medical_vital_chip(lv_obj_t *parent,
                                           lv_coord_t x, lv_coord_t y,
                                           lv_coord_t w,
                                           lv_color_t color,
                                           const char *value)
{
    lv_obj_t *chip = create_medical_round_panel(parent, w, 44,
                                               lv_color_hex(0xFFFFFF),
                                               lv_color_hex(0xF8FBFF), LV_OPA_90);
    lv_obj_align(chip, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_style_radius(chip, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(chip, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(chip, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(chip, LV_OPA_40, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(chip, 4, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *dot = create_medical_launcher_layer(chip, 10, 10);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dot, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(dot, LV_ALIGN_LEFT_MID, 18, 0);

    lv_obj_t *value_obj = create_medical_ttf_text(chip, MEDICAL_TEXT_MAIN, value);
    lv_obj_set_width(value_obj, w - 42);
    lv_obj_set_style_text_align(value_obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(value_obj, LV_ALIGN_LEFT_MID, 34, 0);
    return value_obj;
}

static void create_medical_sun_cloud(lv_obj_t *parent)
{
    static const lv_coord_t ray_pos[7][4] = {
        {18, 72, 14, 40}, {56, 18, 16, 42}, {126, 0, 18, 54}, {208, 16, 16, 44},
        {246, 84, 14, 40}, {26, 132, 18, 14}, {230, 136, 18, 14}
    };
    static const uint32_t ray_colors[7] = {
        0xFFCF9A, 0xF6D57E, 0xF3A7B6, 0xE58DCB,
        0x8BA4FF, 0xF49AB2, 0x74B6F3
    };
    int i;
    lv_obj_t *group = create_medical_launcher_layer(parent, 290, 210);
    lv_obj_align(group, LV_ALIGN_TOP_MID, 0, 210);

    for (i = 0; i < 7; i++)
    {
        lv_obj_t *ray = create_medical_launcher_layer(group, ray_pos[i][2], ray_pos[i][3]);
        lv_obj_set_style_radius(ray, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(ray, lv_color_hex(ray_colors[i]), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(ray, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_pos(ray, ray_pos[i][0], ray_pos[i][1]);
        lv_obj_set_style_transform_rotation(ray, (i - 2) * 180, LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    lv_obj_t *sun = create_medical_round_panel(group, 126, 126,
                                               lv_color_hex(0xFFE8A9), lv_color_hex(0xFFCFA5), LV_OPA_COVER);
    lv_obj_set_style_radius(sun, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(sun, 62, 44);
    lv_obj_set_style_border_width(sun, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(sun, lv_color_hex(0xFFF4C8), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(sun, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(sun, lv_color_hex(0xFFE6A5), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(sun, LV_OPA_30, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *cloud1 = create_medical_round_panel(group, 126, 88,
                                                  lv_color_hex(0xFFFFFF), lv_color_hex(0xDCE5FF), LV_OPA_COVER);
    lv_obj_set_style_radius(cloud1, 48, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(cloud1, 86, 104);
    lv_obj_t *cloud2 = create_medical_round_panel(group, 110, 72,
                                                  lv_color_hex(0xFFFFFF), lv_color_hex(0xD9E0FF), LV_OPA_COVER);
    lv_obj_set_style_radius(cloud2, 42, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(cloud2, 48, 118);
    lv_obj_t *cloud3 = create_medical_round_panel(group, 120, 82,
                                                  lv_color_hex(0xFFFFFF), lv_color_hex(0xDBE1FF), LV_OPA_COVER);
    lv_obj_set_style_radius(cloud3, 44, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(cloud3, 152, 112);
}

static lv_obj_t *create_medical_wave_panel(lv_obj_t *parent, lv_coord_t h)
{
    lv_obj_t *panel = create_medical_round_panel(parent, 512, h,
                                                 lv_color_hex(0xFFFFFF),
                                                 lv_color_hex(0xF8FBFF), LV_OPA_90);
    lv_obj_align(panel, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_radius(panel, 34, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    return panel;
}

static lv_obj_t *create_medical_chart(lv_obj_t *parent, lv_coord_t w, lv_coord_t h,
                                      lv_color_t line_color, lv_chart_series_t **series_out,
                                      int32_t *points, int point_count,
                                      int32_t y_min, int32_t y_max)
{
    lv_obj_t *chart = lv_chart_create(parent);
    lv_obj_remove_style_all(chart);
    lv_obj_set_size(chart, w, h);
    lv_obj_set_style_bg_color(chart, lv_color_hex(0xFCFCFD), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(chart, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(chart, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(chart, lv_color_hex(0xECECEC), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_line_width(chart, 1, LV_PART_MAIN);
    lv_obj_set_style_line_color(chart, lv_color_hex(0xEFEAE3), LV_PART_MAIN);
    lv_obj_set_style_pad_all(chart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_update_mode(chart, LV_CHART_UPDATE_MODE_CIRCULAR);
    lv_chart_set_div_line_count(chart, 7, 11);
    lv_chart_set_point_count(chart, point_count);
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, y_min, y_max);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(chart, 4, LV_PART_ITEMS);
    lv_obj_set_style_line_rounded(chart, true, LV_PART_ITEMS);

    *series_out = lv_chart_add_series(chart, line_color, LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_ext_y_array(chart, *series_out, points);
    return chart;
}

static lv_chart_series_t *medical_chart_add_line(lv_obj_t *chart, lv_color_t color, int32_t *points)
{
    lv_chart_series_t *series = lv_chart_add_series(chart, color, LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_ext_y_array(chart, series, points);
    return series;
}

static void medical_history_fill(int32_t *points, int count, int32_t value)
{
    int i;

    for (i = 0; i < count; i++)
    {
        points[i] = value;
    }
}

static void medical_history_push(int32_t *points, int count, int32_t value)
{
    if (points == RT_NULL || count <= 0)
    {
        return;
    }

    memmove(points, points + 1, sizeof(points[0]) * (count - 1));
    points[count - 1] = value;
}

static int medical_triangle_wave(int phase, int period, int amplitude)
{
    int half = period / 2;
    int p = phase % period;
    int value;

    if (half <= 0)
    {
        return 0;
    }

    value = (p < half) ? p : (period - p);
    return (value * amplitude * 2 / half) - amplitude;
}

static int medical_smooth_vital_value(int current, int incoming, int max_step, int weight)
{
    int delta = incoming - current;

    if (delta > max_step)
    {
        incoming = current + max_step;
    }
    else if (delta < -max_step)
    {
        incoming = current - max_step;
    }

    return (current * weight + incoming + (weight / 2)) / (weight + 1);
}

static void medical_publish_health_snapshot(uint32_t shared_seq,
                                            int temp_x100,
                                            int humi_x100,
                                            int battery_mv,
                                            int hr,
                                            int spo2,
                                            bool vitals_available,
                                            bool assisted_vitals,
                                            const health_shared_data_t *shared)
{
    rt_base_t level;
    xiaozhi_ui_health_snapshot_t snapshot;

    rt_memset(&snapshot, 0, sizeof(snapshot));
    snapshot.seq = s_medical_health_snapshot.seq + 1;
    snapshot.shared_seq = shared_seq;
    snapshot.updated_ms = rt_tick_get_millisecond();
    snapshot.valid_flags = HEALTH_SHARED_VALID_ENV | HEALTH_SHARED_VALID_BATTERY;
    snapshot.temperature_c_x100 = temp_x100;
    snapshot.humidity_x100 = humi_x100;
    snapshot.battery_mv = battery_mv;
    snapshot.heart_rate_bpm = vitals_available ? hr : 0;
    snapshot.spo2_pct = vitals_available ? spo2 : 0;
    snapshot.vitals_assisted = assisted_vitals ? RT_TRUE : RT_FALSE;

    if (vitals_available)
    {
        snapshot.valid_flags |= HEALTH_SHARED_VALID_HR_SPO2;
        snapshot.hr_spo2_updated_ms = rt_tick_get_millisecond();
    }

    if (shared != RT_NULL)
    {
        snapshot.valid_flags |= shared->valid_flags & HEALTH_SHARED_VALID_ACC;
        snapshot.acc_x_mg = shared->acc_x_mg;
        snapshot.acc_y_mg = shared->acc_y_mg;
        snapshot.acc_z_mg = shared->acc_z_mg;
        if ((shared->valid_flags & HEALTH_SHARED_VALID_HR_SPO2) && shared->hr_spo2_updated_ms != 0)
        {
            snapshot.hr_spo2_updated_ms = shared->hr_spo2_updated_ms;
        }
    }

    level = rt_hw_interrupt_disable();
    s_medical_health_snapshot = snapshot;
    rt_hw_interrupt_enable(level);
}

static void medical_apply_assisted_vitals(int *hr, int *spo2)
{
    int phase = s_medical_vital_anim_phase;
    int hr_base = s_medical_live_hr;
    int spo2_base = s_medical_live_spo2;
    int hr_assist = hr_base + medical_triangle_wave(phase + 3, 56, 2);
    int spo2_assist = spo2_base + medical_triangle_wave(phase + 11, 72, 1);

    if (hr_assist < 58) hr_assist = 58;
    if (hr_assist > 112) hr_assist = 112;
    if (spo2_assist < 95) spo2_assist = 95;
    if (spo2_assist > 99) spo2_assist = 99;

    s_medical_live_hr = medical_smooth_vital_value(s_medical_live_hr, hr_assist, 2, 6);
    s_medical_live_spo2 = medical_smooth_vital_value(s_medical_live_spo2, spo2_assist, 1, 5);
    *hr = s_medical_live_hr;
    *spo2 = s_medical_live_spo2;
}

static bool medical_history_update(uint32_t seq,
                                   int temp_x100,
                                   int humi_x100,
                                   int hr,
                                   int spo2,
                                   int battery_pct)
{
    if (!s_medical_history_ready)
    {
        medical_history_fill(s_medical_temp_points, 32, temp_x100 / 100);
        medical_history_fill(s_medical_humi_points, 32, humi_x100 / 100);
        medical_history_fill(s_medical_hr_points, 32, hr);
        medical_history_fill(s_medical_spo2_points, 24, spo2);
        medical_history_fill(s_medical_battery_points, 32, battery_pct);
        s_medical_history_ready = true;
        s_medical_last_seq = seq;
        return true;
    }

    if (seq == 0 || seq == s_medical_last_seq)
    {
        return false;
    }

    s_medical_last_seq = seq;
    medical_history_push(s_medical_temp_points, 32, temp_x100 / 100);
    medical_history_push(s_medical_humi_points, 32, humi_x100 / 100);
    medical_history_push(s_medical_hr_points, 32, hr);
    medical_history_push(s_medical_spo2_points, 24, spo2);
    medical_history_push(s_medical_battery_points, 32, battery_pct);
    return true;
}

static int medical_battery_percent_from_mv(int battery_mv)
{
    static const int mv_table[] = {3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4100, 4200};
    static const int pct_table[] = {0, 5, 10, 20, 35, 50, 65, 80, 92, 100};
    int i;

    if (battery_mv <= mv_table[0])
    {
        return pct_table[0];
    }
    if (battery_mv >= mv_table[sizeof(mv_table) / sizeof(mv_table[0]) - 1])
    {
        return pct_table[sizeof(pct_table) / sizeof(pct_table[0]) - 1];
    }

    for (i = 1; i < (int)(sizeof(mv_table) / sizeof(mv_table[0])); i++)
    {
        if (battery_mv <= mv_table[i])
        {
            int mv0 = mv_table[i - 1];
            int mv1 = mv_table[i];
            int pct0 = pct_table[i - 1];
            int pct1 = pct_table[i];
            return pct0 + (battery_mv - mv0) * (pct1 - pct0) / (mv1 - mv0);
        }
    }

    return 0;
}

static int medical_seconds_until(int now_seconds, int target_seconds)
{
    int delta = target_seconds - now_seconds;
    if (delta < 0)
    {
        delta += MEDICAL_DAY_SECONDS;
    }
    return delta;
}

static void medical_format_time_hms(char *buf, size_t buf_size, int seconds)
{
    if (!buf || buf_size == 0)
    {
        return;
    }
    while (seconds < 0)
    {
        seconds += MEDICAL_DAY_SECONDS;
    }
    seconds %= MEDICAL_DAY_SECONDS;
    snprintf(buf, buf_size, "%02d:%02d:%02d",
             seconds / 3600,
             (seconds / 60) % 60,
             seconds % 60);
}

static int medical_next_reminder(int now_seconds, const char **name_out)
{
    int best_delta = MEDICAL_DAY_SECONDS + 1;
    int best_target = now_seconds;
    const char *best_name = "无";
    int delta;

    if (s_medical_reminder_enabled[0])
    {
        delta = medical_seconds_until(now_seconds, s_medical_reminder_seconds[0]);
        if (delta == 0) delta = MEDICAL_DAY_SECONDS;
        if (delta < best_delta)
        {
            best_delta = delta;
            best_target = s_medical_reminder_seconds[0];
            best_name = "胰岛素";
        }
    }

    if (s_medical_reminder_enabled[1])
    {
        delta = medical_seconds_until(now_seconds, s_medical_reminder_seconds[1]);
        if (delta == 0) delta = MEDICAL_DAY_SECONDS;
        if (delta < best_delta)
        {
            best_delta = delta;
            best_target = s_medical_reminder_seconds[1];
            best_name = "补水";
        }
    }

    if (s_medical_reminder_enabled[2])
    {
        delta = medical_seconds_until(now_seconds, s_medical_reminder_seconds[2]);
        if (delta == 0) delta = MEDICAL_DAY_SECONDS;
        if (delta < best_delta)
        {
            best_delta = delta;
            best_target = s_medical_reminder_seconds[2];
            best_name = "复查";
        }
    }

    if (s_medical_reminder_enabled[3])
    {
        delta = medical_seconds_until(now_seconds, s_medical_reminder_seconds[3]);
        if (delta == 0) delta = MEDICAL_DAY_SECONDS;
        if (delta < best_delta)
        {
            best_delta = delta;
            best_target = s_medical_reminder_seconds[3];
            best_name = "自定义";
        }
    }

    if (name_out)
    {
        *name_out = best_name;
    }
    return best_target;
}

static void medical_label_set_countdown(lv_obj_t *label, int seconds)
{
    char buf[16];

    if (!label)
    {
        return;
    }

    medical_format_time_hms(buf, sizeof(buf), seconds);
    medical_label_set_text_if_changed(label, buf);
}

static void medical_label_set_countdown_or_off(lv_obj_t *label, bool enabled, int seconds)
{
    if (!enabled)
    {
        medical_label_set_text_if_changed(label, "暂停");
        return;
    }
    medical_label_set_countdown(label, seconds);
}

static int medical_month_from_build(const char *mon)
{
    static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *p = strstr(months, mon);

    if (!p)
    {
        return 0;
    }
    return (int)((p - months) / 3) + 1;
}

static time_t medical_get_build_time(void)
{
    struct tm tm_build;
    char mon[4] = {0};
    int day = 1;
    int year = 2026;
    int hour = 12;
    int min = 0;
    int sec = 0;

    if (s_medical_build_time > 0)
    {
        return s_medical_build_time;
    }

    rt_memset(&tm_build, 0, sizeof(tm_build));
    sscanf(__DATE__, "%3s %d %d", mon, &day, &year);
    sscanf(__TIME__, "%d:%d:%d", &hour, &min, &sec);
    tm_build.tm_year = year - 1900;
    tm_build.tm_mon = medical_month_from_build(mon) - 1;
    tm_build.tm_mday = day;
    tm_build.tm_hour = hour;
    tm_build.tm_min = min;
    tm_build.tm_sec = sec;
    s_medical_build_time = mktime(&tm_build);
    s_medical_build_ms = rt_tick_get_millisecond();
    return s_medical_build_time;
}

static bool medical_get_local_datetime(struct tm *tm_out)
{
    time_t now;

    if (!tm_out)
    {
        return false;
    }

    now = time(RT_NULL);
    if (now < 1672531200)
    {
        time_t fallback = medical_get_build_time();
        rt_int64_t elapsed_ms = rt_tick_get_millisecond() - s_medical_build_ms;
        if (elapsed_ms > 0)
        {
            fallback += elapsed_ms / 1000;
        }
        gmtime_r(&fallback, tm_out);
        return false;
    }
    localtime_r(&now, tm_out);
    return true;
}

static lv_obj_t *create_medical_gauge_arc(lv_obj_t *parent, lv_coord_t size, lv_color_t color, int value)
{
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_remove_style_all(arc);
    lv_obj_set_size(arc, size, size);
    lv_arc_set_rotation(arc, 135);
    lv_arc_set_bg_angles(arc, 0, 270);
    lv_arc_set_range(arc, 0, 100);
    lv_arc_set_value(arc, value);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(arc, 18, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, lv_color_hex(0xA7C5D9), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_50, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 18, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, color, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    return arc;
}

static lv_obj_t *create_medical_home_card(lv_obj_t *parent, const char *symbol,
                                          const char *title,
                                          lv_coord_t x, lv_coord_t y,
                                          lv_color_t color_top, lv_color_t color_bottom,
                                          medical_page_t page, bool ai_entry)
{
    lv_obj_t *card = create_medical_round_panel(parent, 210, 142,
                                                lv_color_hex(0xFFFFFF),
                                                lv_color_hex(0xF4F8FD), LV_OPA_90);
    lv_obj_align(card, LV_ALIGN_TOP_LEFT, x, y);

    if (ai_entry)
    {
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(card, medical_launcher_enter_event_cb, LV_EVENT_CLICKED, RT_NULL);
    }
    else
    {
        medical_add_nav(card, page);
    }

    lv_obj_t *icon_bg = create_medical_round_panel(card, 54, 54,
                                                   color_top, color_bottom, LV_OPA_COVER);
    lv_obj_align(icon_bg, LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_set_style_radius(icon_bg, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(icon_bg, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    medical_enable_event_bubble(icon_bg);

    lv_obj_t *icon = create_medical_text(icon_bg, &lv_font_montserrat_24, lv_color_white(), symbol);
    lv_obj_center(icon);
    medical_enable_event_bubble(icon);

    lv_obj_t *title_label = create_medical_ttf_text(card, MEDICAL_TEXT_MAIN, title);
    lv_obj_align(title_label, LV_ALIGN_CENTER, 0, 10);
    lv_obj_set_style_text_align(title_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_width(title_label, 150);
    medical_enable_event_bubble(title_label);

    return card;
}

static void create_medical_env_page(lv_obj_t *parent)
{
    lv_obj_t *page = create_medical_launcher_layer(parent, MEDICAL_HOME_W, MEDICAL_HOME_H);
    s_medical_pages[MEDICAL_PAGE_ENV] = page;
    lv_obj_center(page);
    set_medical_vertical_bg(page, lv_color_hex(0xE8F6FF), lv_color_hex(0xFFF7D8));

    create_medical_back_button(page);

    lv_obj_t *title = create_medical_ttf_text(page, MEDICAL_TEXT_MAIN, "环境监测");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 76);
    scale_medical_title(title, 390);

    lv_obj_t *subtitle = create_medical_ttf_text(page, MEDICAL_TEXT_SUB, "温湿度与环境趋势");
    lv_obj_align(subtitle, LV_ALIGN_TOP_MID, 0, 126);

    create_medical_sun_cloud(page);

    lv_obj_t *summary = create_medical_round_panel(page, 452, 162,
                                                   lv_color_hex(0xFFFFFF),
                                                   lv_color_hex(0xF7FBFF), LV_OPA_COVER);
    lv_obj_align(summary, LV_ALIGN_TOP_MID, 0, 386);
    lv_obj_set_style_radius(summary, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(summary, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(summary, lv_color_hex(0xDAEAF0), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *summary_title = create_medical_ttf_text(summary, MEDICAL_TEXT_SUB, "当前环境");
    lv_obj_align(summary_title, LV_ALIGN_TOP_LEFT, 28, 18);

    lv_obj_t *temp_dot = create_medical_launcher_layer(summary, 12, 12);
    lv_obj_set_style_radius(temp_dot, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(temp_dot, MEDICAL_GOLD_DEEP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(temp_dot, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(temp_dot, LV_ALIGN_TOP_LEFT, 34, 62);

    lv_obj_t *temp_label = create_medical_ttf_text(summary, MEDICAL_TEXT_SUB, "温度");
    lv_obj_align(temp_label, LV_ALIGN_TOP_LEFT, 56, 52);

    s_medical_env_temp = create_medical_text(summary, &lv_font_montserrat_24, MEDICAL_TEXT_MAIN, "--C");
    lv_obj_align(s_medical_env_temp, LV_ALIGN_TOP_LEFT, 52, 82);
    scale_medical_text(s_medical_env_temp, 260);

    lv_obj_t *sep = create_medical_launcher_layer(page, 2, 62);
    lv_obj_set_style_bg_color(sep, lv_color_hex(0xE1ECF2), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sep, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(sep, summary, LV_ALIGN_CENTER, 0, 16);

    lv_obj_t *humi_dot = create_medical_launcher_layer(summary, 12, 12);
    lv_obj_set_style_radius(humi_dot, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(humi_dot, MEDICAL_BLUE_DEEP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(humi_dot, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(humi_dot, LV_ALIGN_TOP_LEFT, 260, 62);

    lv_obj_t *humi_label = create_medical_ttf_text(summary, MEDICAL_TEXT_SUB, "湿度");
    lv_obj_align(humi_label, LV_ALIGN_TOP_LEFT, 282, 52);

    s_medical_env_humi = create_medical_text(summary, &lv_font_montserrat_24, MEDICAL_TEXT_MAIN, "--%");
    lv_obj_align(s_medical_env_humi, LV_ALIGN_TOP_LEFT, 278, 82);
    scale_medical_text(s_medical_env_humi, 260);

    lv_obj_t *panel = create_medical_wave_panel(page, 190);
    lv_obj_align(panel, LV_ALIGN_BOTTOM_MID, 0, -22);
    lv_obj_t *trend = create_medical_ttf_text(panel, MEDICAL_TEXT_MAIN, "环境趋势");
    lv_obj_align(trend, LV_ALIGN_TOP_LEFT, 34, 18);
    s_medical_temp_chart = create_medical_chart(panel, 448, 104,
                                                MEDICAL_GOLD_DEEP, &s_medical_temp_line,
                                                s_medical_temp_points, 32, 0, 100);
    s_medical_humi_line = medical_chart_add_line(s_medical_temp_chart,
                                                 MEDICAL_BLUE_DEEP,
                                                 s_medical_humi_points);
    s_medical_humi_chart = s_medical_temp_chart;
    lv_obj_align(s_medical_temp_chart, LV_ALIGN_BOTTOM_MID, 0, -18);

    lv_obj_t *temp_chip = create_medical_round_panel(panel, 150, 40,
                                                     lv_color_hex(0xFFF6DE),
                                                     lv_color_hex(0xFFEABC), LV_OPA_COVER);
    lv_obj_align(temp_chip, LV_ALIGN_TOP_RIGHT, -188, 14);
    lv_obj_set_style_radius(temp_chip, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *temp_chip_label = create_medical_ttf_text(temp_chip, MEDICAL_GOLD_DEEP, "温度");
    lv_obj_align(temp_chip_label, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *humi_chip = create_medical_round_panel(panel, 150, 40,
                                                     lv_color_hex(0xEAF3FF),
                                                     lv_color_hex(0xD2E4FF), LV_OPA_COVER);
    lv_obj_align(humi_chip, LV_ALIGN_TOP_RIGHT, -28, 14);
    lv_obj_set_style_radius(humi_chip, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *humi_chip_label = create_medical_ttf_text(humi_chip, MEDICAL_BLUE_DEEP, "湿度");
    lv_obj_align(humi_chip_label, LV_ALIGN_CENTER, 0, 0);
}

static void medical_vital_anim_timer_cb(lv_timer_t *timer)
{
    int beat;
    int drift;
    int hr_wave;
    int spo2_wave;
    lv_opa_t glow_opa;

    RT_UNUSED(timer);

    if (s_medical_current_page != MEDICAL_PAGE_HR &&
        s_medical_current_page != MEDICAL_PAGE_SPO2)
    {
        return;
    }

    s_medical_vital_anim_phase++;
    beat = s_medical_vital_anim_phase % 18;
    hr_wave = medical_triangle_wave(s_medical_vital_anim_phase, 24, 2);
    spo2_wave = medical_triangle_wave(s_medical_vital_anim_phase + 5, 36, 1);
    glow_opa = (beat < 4) ? LV_OPA_40 : ((beat < 9) ? LV_OPA_30 : LV_OPA_20);

    if (s_medical_current_page == MEDICAL_PAGE_HR && s_medical_hr_heart)
    {
        int y = (beat < 3) ? 171 : 172;
        if (lv_obj_get_y(s_medical_hr_heart) != y)
        {
            lv_obj_set_y(s_medical_hr_heart, y);
        }
    }
    if (s_medical_current_page == MEDICAL_PAGE_HR && s_medical_hr_glow)
    {
        lv_obj_set_style_bg_opa(s_medical_hr_glow, glow_opa, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_opa(s_medical_hr_glow, glow_opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (s_medical_current_page == MEDICAL_PAGE_HR)
    {
        int chart_hr = s_medical_live_hr + hr_wave;
        if (chart_hr < 52) chart_hr = 52;
        if (chart_hr > 128) chart_hr = 128;

        medical_history_push(s_medical_hr_points, 32, chart_hr);
        if (s_medical_hr_chart && ((s_medical_vital_anim_phase % 3) == 0))
        {
            lv_chart_refresh(s_medical_hr_chart);
        }
    }

    drift = (s_medical_vital_anim_phase % 32) - 16;
    if (s_medical_current_page == MEDICAL_PAGE_SPO2 && s_medical_spo2_vessel)
    {
        int y = 132 + (drift / 12);
        if (lv_obj_get_y(s_medical_spo2_vessel) != y)
        {
            lv_obj_set_y(s_medical_spo2_vessel, y);
        }
    }
    if (s_medical_current_page == MEDICAL_PAGE_SPO2 && s_medical_spo2_glow)
    {
        lv_obj_set_style_bg_opa(s_medical_spo2_glow, (drift > 0) ? LV_OPA_30 : LV_OPA_20,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (s_medical_current_page == MEDICAL_PAGE_SPO2)
    {
        int chart_spo2 = s_medical_live_spo2 + spo2_wave;
        if (chart_spo2 < 94) chart_spo2 = 94;
        if (chart_spo2 > 99) chart_spo2 = 99;

        medical_history_push(s_medical_spo2_points, 24, chart_spo2);
        if (s_medical_spo2_chart && ((s_medical_vital_anim_phase % 3) == 0))
        {
            lv_chart_refresh(s_medical_spo2_chart);
        }
    }
}

static void create_medical_hr_page(lv_obj_t *parent)
{
    lv_obj_t *page = create_medical_launcher_layer(parent, MEDICAL_HOME_W, MEDICAL_HOME_H);
    s_medical_pages[MEDICAL_PAGE_HR] = page;
    lv_obj_center(page);
    set_medical_vertical_bg(page, lv_color_hex(0xF7FBFF), lv_color_hex(0xFFF9F5));

    create_medical_back_button(page);

    lv_obj_t *title = create_medical_ttf_text(page, MEDICAL_TEXT_MAIN, "心率监测");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 88);
    scale_medical_title(title, 420);

    s_medical_hr_value = create_medical_text(page, &lv_font_montserrat_24, MEDICAL_TEXT_MAIN, "-- BPM");
    lv_obj_align(s_medical_hr_value, LV_ALIGN_TOP_LEFT, 30, 248);
    scale_medical_text(s_medical_hr_value, 320);
    s_medical_hr_zone = create_medical_ttf_text(page, MEDICAL_TEXT_SUB, "静息心率");
    lv_obj_align(s_medical_hr_zone, LV_ALIGN_TOP_LEFT, 34, 338);

    s_medical_hr_glow = create_medical_blur_blob(page, 254, 254, lv_color_hex(0xC8EEFF), LV_OPA_40);
    lv_obj_align(s_medical_hr_glow, LV_ALIGN_TOP_RIGHT, -44, 172);
    lv_obj_set_style_shadow_width(s_medical_hr_glow, 4, LV_PART_MAIN | LV_STATE_DEFAULT);

    s_medical_hr_heart = lv_image_create(page);
    lv_image_set_src(s_medical_hr_heart, &img_health_heart);
    lv_image_set_pivot(s_medical_hr_heart, 150, 188);
    lv_image_set_scale(s_medical_hr_heart, 252);
    lv_image_set_antialias(s_medical_hr_heart, false);
    lv_obj_set_style_image_opa(s_medical_hr_heart, LV_OPA_80, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_image_recolor(s_medical_hr_heart, lv_color_hex(0xFFF8F3), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_image_recolor_opa(s_medical_hr_heart, LV_OPA_30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(s_medical_hr_heart, LV_ALIGN_TOP_RIGHT, -20, 172);

    lv_obj_t *panel = create_medical_wave_panel(page, 286);
    s_medical_hr_status = create_medical_vital_chip(panel, 26, 18, 136,
                                                    lv_color_hex(0xE68799),
                                                    "正常");
    s_medical_hr_range = create_medical_vital_chip(panel, 184, 18, 136,
                                                   lv_color_hex(0x7FA8F0),
                                                   "60-100");
    s_medical_hr_quality = create_medical_vital_chip(panel, 342, 18, 144,
                                                     lv_color_hex(0x8FCDA4),
                                                     "稳定");

    s_medical_hr_hint = create_medical_ttf_text(panel, MEDICAL_TEXT_SUB, "趋势稳定");
    lv_obj_set_width(s_medical_hr_hint, 438);
    lv_obj_set_style_text_align(s_medical_hr_hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(s_medical_hr_hint, LV_ALIGN_TOP_MID, 0, 72);

    s_medical_hr_chart = create_medical_chart(panel, 470, 158,
                                              lv_color_hex(0xE68799), &s_medical_hr_line,
                                              s_medical_hr_points, 32, 40, 180);
    lv_obj_align(s_medical_hr_chart, LV_ALIGN_BOTTOM_MID, 0, -14);
}

static void create_medical_spo2_page(lv_obj_t *parent)
{
    lv_obj_t *page = create_medical_launcher_layer(parent, MEDICAL_HOME_W, MEDICAL_HOME_H);
    s_medical_pages[MEDICAL_PAGE_SPO2] = page;
    lv_obj_center(page);
    set_medical_vertical_bg(page, MEDICAL_BG_WARM_TOP, MEDICAL_BG_WARM_MID);

    create_medical_back_button(page);

    lv_obj_t *title = create_medical_ttf_text(page, MEDICAL_TEXT_MAIN, "血氧监测");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 86);
    scale_medical_title(title, 380);

    s_medical_spo2_value = create_medical_text(page, &lv_font_montserrat_24, MEDICAL_TEXT_MAIN, "--%");
    lv_obj_align(s_medical_spo2_value, LV_ALIGN_TOP_LEFT, 20, 192);
    lv_obj_set_style_transform_scale_x(s_medical_spo2_value, 540, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transform_scale_y(s_medical_spo2_value, 540, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *spo2_sub = create_medical_text(page, &lv_font_montserrat_24, MEDICAL_TEXT_MAIN, "SpO2");
    lv_obj_align(spo2_sub, LV_ALIGN_TOP_LEFT, 24, 324);
    scale_medical_text(spo2_sub, 260);

    lv_obj_t *spo2_cn = create_medical_ttf_text(page, MEDICAL_TEXT_MAIN, "血氧饱和度");
    lv_obj_align(spo2_cn, LV_ALIGN_TOP_LEFT, 24, 382);
    scale_medical_text(spo2_cn, 230);

    s_medical_spo2_glow = create_medical_blur_blob(page, 246, 372, lv_color_hex(0xFFD1C7), LV_OPA_30);
    lv_obj_align(s_medical_spo2_glow, LV_ALIGN_TOP_RIGHT, -8, 152);
    s_medical_spo2_vessel = lv_image_create(page);
    lv_image_set_src(s_medical_spo2_vessel, &img_health_vessel);
    lv_image_set_pivot(s_medical_spo2_vessel, 128, 212);
    lv_image_set_scale(s_medical_spo2_vessel, 270);
    lv_image_set_antialias(s_medical_spo2_vessel, false);
    lv_obj_set_style_image_opa(s_medical_spo2_vessel, LV_OPA_80, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_image_recolor(s_medical_spo2_vessel, lv_color_hex(0xFFF3ED), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_image_recolor_opa(s_medical_spo2_vessel, LV_OPA_30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(s_medical_spo2_vessel, LV_ALIGN_TOP_RIGHT, -4, 132);

    lv_obj_t *panel = create_medical_wave_panel(page, 286);
    s_medical_spo2_status = create_medical_vital_chip(panel, 26, 18, 136,
                                                      lv_color_hex(0xE66F63),
                                                       "正常");
    s_medical_spo2_range = create_medical_vital_chip(panel, 184, 18, 136,
                                                     MEDICAL_GREEN_DEEP,
                                                     "95-100");
    s_medical_spo2_quality = create_medical_vital_chip(panel, 342, 18, 144,
                                                       lv_color_hex(0x7FA8F0),
                                                       "良好");

    s_medical_spo2_hint = create_medical_ttf_text(panel, MEDICAL_TEXT_SUB, "请保持手指稳定");
    lv_obj_set_width(s_medical_spo2_hint, 438);
    lv_obj_set_style_text_align(s_medical_spo2_hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(s_medical_spo2_hint, LV_ALIGN_TOP_MID, 0, 72);

    s_medical_spo2_chart = create_medical_chart(panel, 488, 158,
                                                lv_color_hex(0xE66F63), &s_medical_spo2_line,
                                                s_medical_spo2_points, 24, 70, 100);
    lv_obj_align(s_medical_spo2_chart, LV_ALIGN_BOTTOM_MID, 0, -14);
}

static void create_medical_device_page_legacy(lv_obj_t *parent) __attribute__((unused));
static void create_medical_device_page_legacy(lv_obj_t *parent)
{
    lv_obj_t *page = create_medical_launcher_layer(parent, MEDICAL_HOME_W, MEDICAL_HOME_H);
    s_medical_pages[MEDICAL_PAGE_DEVICE] = page;
    lv_obj_center(page);
    set_medical_vertical_bg(page, MEDICAL_BG_STATUS_T, MEDICAL_BG_STATUS_B);

    lv_obj_t *veil = create_medical_blur_blob(page, 460, 620, lv_color_hex(0xE5F5F7), LV_OPA_20);
    lv_obj_align(veil, LV_ALIGN_CENTER, 0, 40);
    create_medical_back_button(page);

    s_medical_device_volt = create_medical_text(page, &lv_font_montserrat_24, MEDICAL_TEXT_LIGHT, "-- V");
    lv_obj_align(s_medical_device_volt, LV_ALIGN_TOP_MID, 0, 22);
    scale_medical_text(s_medical_device_volt, 300);

    lv_obj_t *volt_label = create_medical_ttf_text(page, MEDICAL_TEXT_LIGHT, "电压");
    lv_obj_align(volt_label, LV_ALIGN_TOP_MID, 0, 82);

    lv_obj_t *title = create_medical_ttf_text(page, lv_color_white(), "设备状态");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 154);
    scale_medical_title(title, 370);

    lv_obj_t *power = create_medical_round_panel(page, 338, 96,
                                                 lv_color_hex(0xD9EBFF), lv_color_hex(0xB5D3F7), LV_OPA_90);
    lv_obj_align(power, LV_ALIGN_TOP_MID, 0, 292);
    lv_obj_t *power_txt = create_medical_ttf_text(power, lv_color_white(), "设备电源");
    lv_obj_align(power_txt, LV_ALIGN_LEFT_MID, 56, 0);
    scale_medical_text(power_txt, 260);
    lv_obj_t *power_icon = create_medical_text(power, &lv_font_montserrat_24, lv_color_white(), LV_SYMBOL_POWER);
    lv_obj_align(power_icon, LV_ALIGN_RIGHT_MID, -34, 0);

    lv_obj_t *cap_label = create_medical_ttf_text(page, lv_color_white(), "容量");
    lv_obj_align(cap_label, LV_ALIGN_TOP_LEFT, 86, 444);
    lv_obj_t *temp_label = create_medical_ttf_text(page, lv_color_white(), "温度");
    lv_obj_align(temp_label, LV_ALIGN_TOP_RIGHT, -90, 444);

    s_medical_battery_arc = create_medical_gauge_arc(page, 138, lv_color_hex(0x9EDBFF), 76);
    lv_obj_align(s_medical_battery_arc, LV_ALIGN_TOP_LEFT, 42, 504);
    s_medical_temp_arc = create_medical_gauge_arc(page, 138, lv_color_hex(0xB7EDB8), 28);
    lv_obj_align(s_medical_temp_arc, LV_ALIGN_TOP_RIGHT, -42, 504);

    s_medical_device_pct = create_medical_text(page, &lv_font_montserrat_20, lv_color_white(), "--%");
    lv_obj_align_to(s_medical_device_pct, s_medical_battery_arc, LV_ALIGN_CENTER, 0, 0);
    scale_medical_text(s_medical_device_pct, 260);

    s_medical_device_temp = create_medical_text(page, &lv_font_montserrat_20, lv_color_white(), "--C");
    lv_obj_align_to(s_medical_device_temp, s_medical_temp_arc, LV_ALIGN_CENTER, 0, 0);
    scale_medical_text(s_medical_device_temp, 260);

    lv_obj_t *bar_wrap = create_medical_round_panel(page, 438, 68,
                                                    lv_color_hex(0xEBF2FF),
                                                    lv_color_hex(0xD8E7FB), LV_OPA_80);
    lv_obj_align(bar_wrap, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_set_style_radius(bar_wrap, 30, LV_PART_MAIN | LV_STATE_DEFAULT);

    s_medical_battery_bar = lv_bar_create(bar_wrap);
    lv_obj_remove_style_all(s_medical_battery_bar);
    lv_obj_set_size(s_medical_battery_bar, 380, 38);
    lv_obj_center(s_medical_battery_bar);
    lv_bar_set_range(s_medical_battery_bar, 0, 100);
    lv_bar_set_value(s_medical_battery_bar, 76, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_medical_battery_bar, lv_color_hex(0xD7E6F9), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_medical_battery_bar, LV_OPA_90, LV_PART_MAIN);
    lv_obj_set_style_radius(s_medical_battery_bar, 22, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_medical_battery_bar, lv_color_hex(0xA6CBFF), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(s_medical_battery_bar, lv_color_hex(0xEAF7FF), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(s_medical_battery_bar, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_medical_battery_bar, 22, LV_PART_INDICATOR);

    s_medical_battery_chart = create_medical_chart(bar_wrap, 380, 44,
                                                   lv_color_hex(0x4F86D8), &s_medical_battery_line,
                                                   s_medical_battery_points, 32, 0, 100);
    lv_obj_align(s_medical_battery_chart, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_set_style_bg_opa(s_medical_battery_chart, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(s_medical_battery_chart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_line_opa(s_medical_battery_chart, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_line_width(s_medical_battery_chart, 3, LV_PART_ITEMS);
    lv_obj_remove_flag(s_medical_battery_chart, LV_OBJ_FLAG_CLICKABLE);
}

static lv_obj_t *create_medical_battery_spec_card(lv_obj_t *parent,
                                                  lv_coord_t x, lv_coord_t y,
                                                  lv_color_t top, lv_color_t bottom,
                                                  const char *title,
                                                  const char *value)
{
    lv_obj_t *card = create_medical_round_panel(parent, 214, 86, top, bottom, LV_OPA_90);
    lv_obj_align(card, LV_ALIGN_TOP_LEFT, x, y);
    lv_obj_set_style_radius(card, 26, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(card, 4, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *title_label = create_medical_ttf_text(card, lv_color_hex(0x51636E), title);
    lv_obj_align(title_label, LV_ALIGN_TOP_LEFT, 20, 14);

    lv_obj_t *value_label = create_medical_text(card, &lv_font_montserrat_20,
                                                lv_color_hex(0x263A44), value);
    lv_obj_align(value_label, LV_ALIGN_BOTTOM_LEFT, 20, -12);
    scale_medical_text(value_label, 150);
    return value_label;
}

static void create_medical_battery_body(lv_obj_t *parent)
{
    lv_obj_t *shell = create_medical_launcher_layer(parent, 292, 126);
    lv_obj_align(shell, LV_ALIGN_TOP_MID, 0, 86);

    lv_obj_t *outline = create_medical_round_panel(shell, 248, 104,
                                                   lv_color_hex(0xFFFFFF),
                                                   lv_color_hex(0xEAF7F9), LV_OPA_90);
    lv_obj_align(outline, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_radius(outline, 34, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(outline, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(outline, lv_color_hex(0x7DD7D2), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(outline, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(outline, lv_color_hex(0x9DE8E4), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *cap = create_medical_round_panel(shell, 28, 48,
                                               lv_color_hex(0xC9F0EF),
                                               lv_color_hex(0x8DD9D6), LV_OPA_90);
    lv_obj_align_to(cap, outline, LV_ALIGN_OUT_RIGHT_MID, 8, 0);
    lv_obj_set_style_radius(cap, 12, LV_PART_MAIN | LV_STATE_DEFAULT);

    s_medical_battery_bar = lv_bar_create(outline);
    lv_obj_remove_style_all(s_medical_battery_bar);
    lv_obj_set_size(s_medical_battery_bar, 218, 76);
    lv_obj_center(s_medical_battery_bar);
    lv_bar_set_range(s_medical_battery_bar, 0, 100);
    lv_bar_set_value(s_medical_battery_bar, 76, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(s_medical_battery_bar, lv_color_hex(0xE4EEF3), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_medical_battery_bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(s_medical_battery_bar, 24, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_medical_battery_bar, lv_color_hex(0x7AE0D9), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_color(s_medical_battery_bar, lv_color_hex(0xBCEB95), LV_PART_INDICATOR);
    lv_obj_set_style_bg_grad_dir(s_medical_battery_bar, LV_GRAD_DIR_HOR, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_medical_battery_bar, 22, LV_PART_INDICATOR);

    s_medical_device_pct = create_medical_text(outline, &lv_font_montserrat_24,
                                               lv_color_hex(0x263A44), "--%");
    lv_obj_center(s_medical_device_pct);
    scale_medical_text(s_medical_device_pct, 230);
}

static void create_medical_device_page(lv_obj_t *parent)
{
    lv_obj_t *page = create_medical_launcher_layer(parent, MEDICAL_HOME_W, MEDICAL_HOME_H);
    s_medical_pages[MEDICAL_PAGE_DEVICE] = page;
    lv_obj_center(page);
    set_medical_vertical_bg(page, lv_color_hex(0xECFAF8), lv_color_hex(0xF8FCFF));

    create_medical_back_button(page);

    lv_obj_t *title = create_medical_ttf_text(page, MEDICAL_TEXT_MAIN, "电源与电池");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 76);
    scale_medical_title(title, 390);

    s_medical_device_status = create_medical_ttf_text(page, lv_color_hex(0x5D7880), "医疗终端供电正常");
    lv_obj_align(s_medical_device_status, LV_ALIGN_TOP_MID, 0, 128);

    lv_obj_t *hero = create_medical_round_panel(page, 452, 286,
                                                lv_color_hex(0xFFFFFF),
                                                lv_color_hex(0xEFFBFA), LV_OPA_90);
    lv_obj_align(hero, LV_ALIGN_TOP_MID, 0, 168);
    lv_obj_set_style_radius(hero, 34, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(hero, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(hero, lv_color_hex(0xD4ECEB), LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *hero_title = create_medical_ttf_text(hero, lv_color_hex(0x53656E), "ZCLD500 单节锂电");
    lv_obj_align(hero_title, LV_ALIGN_TOP_LEFT, 28, 22);

    s_medical_device_volt = create_medical_text(hero, &lv_font_montserrat_24,
                                                lv_color_hex(0x263A44), "-- V");
    lv_obj_align(s_medical_device_volt, LV_ALIGN_TOP_RIGHT, -30, 20);
    scale_medical_text(s_medical_device_volt, 210);

    create_medical_battery_body(hero);

    s_medical_device_runtime = create_medical_ttf_text(hero, lv_color_hex(0x5A7078), "剩余容量 --mAh");
    lv_obj_align(s_medical_device_runtime, LV_ALIGN_BOTTOM_LEFT, 30, -30);

    s_medical_device_energy = create_medical_text(hero, &lv_font_montserrat_20,
                                                  lv_color_hex(0x5A7078), "1.85Wh");
    lv_obj_align(s_medical_device_energy, LV_ALIGN_BOTTOM_RIGHT, -34, -28);

    s_medical_device_charge_hint = create_medical_ttf_text(page, lv_color_hex(0x6E7C85),
                                                           "充电限制 4.20V / 标称 3.70V");
    lv_obj_align(s_medical_device_charge_hint, LV_ALIGN_TOP_MID, 0, 470);

    (void)create_medical_battery_spec_card(page, 34, 512,
                                           lv_color_hex(0xFFF8E7), lv_color_hex(0xFFE9B6),
                                           "额定容量", "500mAh");
    (void)create_medical_battery_spec_card(page, 264, 512,
                                           lv_color_hex(0xEAF3FF), lv_color_hex(0xCAE0FF),
                                           "能量", "1.85Wh");
    (void)create_medical_battery_spec_card(page, 34, 612,
                                           lv_color_hex(0xEAFBF2), lv_color_hex(0xCDEEDB),
                                           "标称电压", "3.70V");
    (void)create_medical_battery_spec_card(page, 264, 612,
                                           lv_color_hex(0xFFF0F0), lv_color_hex(0xFFD0D0),
                                           "充电上限", "4.20V");

    lv_obj_t *trend_panel = create_medical_round_panel(page, 452, 78,
                                                       lv_color_hex(0xFFFFFF),
                                                       lv_color_hex(0xF4FBFF), LV_OPA_90);
    lv_obj_align(trend_panel, LV_ALIGN_BOTTOM_MID, 0, -18);
    lv_obj_set_style_radius(trend_panel, 28, LV_PART_MAIN | LV_STATE_DEFAULT);

    s_medical_battery_chart = create_medical_chart(trend_panel, 404, 52,
                                                   lv_color_hex(0x18B7B0), &s_medical_battery_line,
                                                   s_medical_battery_points, 32, 0, 100);
    lv_obj_center(s_medical_battery_chart);
    lv_obj_set_style_bg_opa(s_medical_battery_chart, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(s_medical_battery_chart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_line_opa(s_medical_battery_chart, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_line_width(s_medical_battery_chart, 3, LV_PART_ITEMS);
    lv_obj_remove_flag(s_medical_battery_chart, LV_OBJ_FLAG_CLICKABLE);

    s_medical_battery_arc = NULL;
    s_medical_temp_arc = NULL;
    s_medical_device_temp = NULL;
}

static void create_medical_time_page(lv_obj_t *parent)
{
    lv_obj_t *page = create_medical_launcher_layer(parent, MEDICAL_HOME_W, MEDICAL_HOME_H);
    s_medical_pages[MEDICAL_PAGE_TIME] = page;
    lv_obj_center(page);
    set_medical_vertical_bg(page, MEDICAL_BG_MINT_TOP, MEDICAL_BG_MINT_BTM);

    lv_obj_t *glow_top = create_medical_blur_blob(page, 280, 240, lv_color_hex(0xC6EDD9), LV_OPA_40);
    lv_obj_align(glow_top, LV_ALIGN_TOP_RIGHT, 54, 42);
    lv_obj_t *glow_bottom = create_medical_blur_blob(page, 330, 260, lv_color_hex(0xFFE9B9), LV_OPA_30);
    lv_obj_align(glow_bottom, LV_ALIGN_BOTTOM_LEFT, -70, 24);
    create_medical_back_button(page);

    lv_obj_t *title = create_medical_ttf_text(page, MEDICAL_TEXT_MAIN, "时间管理");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 84);
    scale_medical_title(title, 390);

    lv_obj_t *subtitle = create_medical_ttf_text(page, MEDICAL_TEXT_SUB, "检测提醒与作息节奏");
    lv_obj_align(subtitle, LV_ALIGN_TOP_MID, 0, 132);

    lv_obj_t *orbit = create_medical_launcher_layer(page, 286, 286);
    lv_obj_align(orbit, LV_ALIGN_TOP_MID, 0, 146);
    lv_obj_t *halo = create_medical_blur_blob(orbit, 236, 236, lv_color_hex(0xCDEEDF), LV_OPA_50);
    lv_obj_center(halo);

    s_medical_time_arc = lv_arc_create(orbit);
    lv_obj_remove_style_all(s_medical_time_arc);
    lv_obj_set_size(s_medical_time_arc, 232, 232);
    lv_obj_center(s_medical_time_arc);
    lv_arc_set_rotation(s_medical_time_arc, 270);
    lv_arc_set_bg_angles(s_medical_time_arc, 0, 360);
    lv_arc_set_range(s_medical_time_arc, 0, 100);
    lv_arc_set_value(s_medical_time_arc, 58);
    lv_obj_remove_flag(s_medical_time_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_medical_time_arc, 16, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_medical_time_arc, lv_color_hex(0xE4F4E8), LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_medical_time_arc, 16, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_medical_time_arc, lv_color_hex(0x8BCBA4), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(s_medical_time_arc, true, LV_PART_INDICATOR);

    lv_obj_t *core = create_medical_round_panel(orbit, 184, 184,
                                                lv_color_hex(0xFFFFFF), lv_color_hex(0xF4FBF4), LV_OPA_COVER);
    lv_obj_set_style_radius(core, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(core);

    s_medical_time_clock = create_medical_text(core, &lv_font_montserrat_20, MEDICAL_TEXT_MAIN, "--:--:--");
    lv_obj_align(s_medical_time_clock, LV_ALIGN_CENTER, 0, -18);
    scale_medical_text(s_medical_time_clock, 260);
    s_medical_time_date = create_medical_ttf_text(core, MEDICAL_TEXT_SUB, "今日");
    lv_obj_align(s_medical_time_date, LV_ALIGN_CENTER, 0, 34);
    s_medical_time_sync_state = create_medical_ttf_text(core, lv_color_hex(0x8CA0A5), "运行时间");
    lv_obj_align(s_medical_time_sync_state, LV_ALIGN_CENTER, 0, 64);

    lv_obj_t *panel = create_medical_round_panel(page, 452, 304,
                                                 lv_color_hex(0xFFFFFF), lv_color_hex(0xF4FAF1), LV_OPA_COVER);
    lv_obj_align(panel, LV_ALIGN_BOTTOM_MID, 0, -18);
    lv_obj_set_style_radius(panel, 34, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *panel_title = create_medical_ttf_text(panel, MEDICAL_TEXT_MAIN, "提醒中心");
    lv_obj_align(panel_title, LV_ALIGN_TOP_LEFT, 28, 22);
    scale_medical_text(panel_title, 260);

    s_medical_time_next = create_medical_ttf_text(panel, MEDICAL_TEXT_SUB, "下一次提醒 --:--");
    lv_obj_align(s_medical_time_next, LV_ALIGN_TOP_RIGHT, -26, 28);

    create_medical_reminder_card(panel, 26, 72,
                                 lv_color_hex(0xF5C8A8), lv_color_hex(0xE99263),
                                 LV_SYMBOL_PLUS, "胰岛素", "计划 18:00:00", 0, &s_medical_insulin_countdown);
    create_medical_reminder_card(panel, 236, 72,
                                 lv_color_hex(0xBEE2FF), lv_color_hex(0x7FA8F0),
                                 LV_SYMBOL_REFRESH, "喝水", "计划 10:00:00", 1, &s_medical_water_countdown);
    create_medical_reminder_card(panel, 26, 188,
                                 lv_color_hex(0xCFEAD8), lv_color_hex(0x8FCDA4),
                                 LV_SYMBOL_PLUS, "复查", "计划 16:40:00", 2, &s_medical_review_countdown);
    create_medical_reminder_card(panel, 236, 188,
                                 lv_color_hex(0xF0EDFF), lv_color_hex(0xA995E8),
                                 LV_SYMBOL_BELL, "自定义", "计划 21:30:00", 3, &s_medical_custom_countdown);
}

static void medical_update_values(void)
{
    health_shared_data_t shared;
    int temp_x100 = 2800;
    int humi_x100 = 6200;
    int battery_mv = 3800;
    int hr = 75;
    int spo2 = 97;
    int battery_pct;
    int battery_mah;
    int temp_arc;
    struct tm now_tm;
    int hour;
    int minute;
    int second;
    int now_seconds;
    bool history_dirty;
    bool lock_visible;
    bool show_env;
    bool show_hr;
    bool show_spo2;
    bool show_device;
    bool show_time;
    uint32_t shared_seq = 0;
    bool hr_spo2_valid = false;
    bool hr_spo2_fresh = false;
    bool assisted_vitals = false;
    bool vitals_available = false;
    bool shared_ok = false;

    rt_memset(&shared, 0, sizeof(shared));
    if (health_shared_read(&shared) == 0)
    {
        shared_ok = true;
        shared_seq = shared.seq;

        if (shared.valid_flags & HEALTH_SHARED_VALID_ENV)
        {
            temp_x100 = shared.temperature_c_x100;
            humi_x100 = shared.humidity_x100;
        }

        if (shared.valid_flags & HEALTH_SHARED_VALID_BATTERY)
        {
            battery_mv = shared.battery_mv;
        }

        if (shared.valid_flags & HEALTH_SHARED_VALID_HR_SPO2)
        {
            hr = shared.heart_rate_bpm;
            spo2 = shared.spo2_pct;
            hr_spo2_valid = (hr >= 40 && hr <= 180 && spo2 >= 70 && spo2 <= 100);
            hr_spo2_fresh = hr_spo2_valid &&
                             (shared.hr_spo2_updated_ms != 0) &&
                             (shared.hr_spo2_updated_ms != s_medical_vital_last_seq);
        }
    }

    if (hr_spo2_fresh)
    {
        s_medical_vital_last_seq = shared.hr_spo2_updated_ms;
        if (s_medical_vital_real_streak < 8)
        {
            s_medical_vital_real_streak++;
        }
        s_medical_vital_missing_ticks = 0;

        if (!s_medical_vital_filter_ready)
        {
            s_medical_live_hr = hr;
            s_medical_live_spo2 = spo2;
        }
        else
        {
            s_medical_live_hr = medical_smooth_vital_value(s_medical_live_hr, hr, 8, 2);
            s_medical_live_spo2 = medical_smooth_vital_value(s_medical_live_spo2, spo2, 2, 3);
        }
        s_medical_vital_filter_ready = true;
        hr = s_medical_live_hr;
        spo2 = s_medical_live_spo2;
    }
    else
    {
        if (s_medical_vital_missing_ticks < 20)
        {
            s_medical_vital_missing_ticks++;
        }
        if (s_medical_vital_real_streak > 0 && s_medical_vital_missing_ticks > 4)
        {
            s_medical_vital_real_streak--;
        }
        assisted_vitals = s_medical_vital_filter_ready && (s_medical_vital_missing_ticks >= 1);
        if (assisted_vitals)
        {
            medical_apply_assisted_vitals(&hr, &spo2);
        }
        else
        {
            hr = 0;
            spo2 = 0;
        }
    }
    vitals_available = s_medical_vital_filter_ready && (hr > 0) && (spo2 > 0);
    s_medical_hr_spo2_valid = (s_medical_vital_real_streak >= 1) && !assisted_vitals && vitals_available;
    medical_publish_health_snapshot(shared_seq,
                                    temp_x100,
                                    humi_x100,
                                    battery_mv,
                                    hr,
                                    spo2,
                                    vitals_available,
                                    assisted_vitals,
                                    shared_ok ? &shared : RT_NULL);

    battery_pct = medical_battery_percent_from_mv(battery_mv);
    battery_mah = battery_pct * MEDICAL_BATTERY_CAPACITY_MAH / 100;
    temp_arc = temp_x100 / 100;
    (void)medical_get_local_datetime(&now_tm);
    hour = now_tm.tm_hour;
    minute = now_tm.tm_min;
    second = now_tm.tm_sec;
    now_seconds = hour * 3600 + minute * 60 + second;
    s_medical_now_seconds = now_seconds;

    history_dirty = medical_history_update(shared_seq, temp_x100, humi_x100, hr, spo2, battery_pct);
    lock_visible = s_medical_lock_page && !lv_obj_has_flag(s_medical_lock_page, LV_OBJ_FLAG_HIDDEN);
    medical_check_reminders(&now_tm, now_seconds);

    show_env = !lock_visible && (s_medical_current_page == MEDICAL_PAGE_ENV);
    show_hr = !lock_visible && (s_medical_current_page == MEDICAL_PAGE_HR);
    show_spo2 = !lock_visible && (s_medical_current_page == MEDICAL_PAGE_SPO2);
    show_device = !lock_visible && (s_medical_current_page == MEDICAL_PAGE_DEVICE);
    show_time = !lock_visible && (s_medical_current_page == MEDICAL_PAGE_TIME);

    if (show_env)
    {
        medical_label_set_text_fmt_if_changed(s_medical_env_temp, "%d°C", temp_x100 / 100);
        medical_label_set_text_fmt_if_changed(s_medical_env_humi, "%d%%", humi_x100 / 100);
    }

    if (show_hr)
    {
        if (vitals_available)
        {
            medical_label_set_text_fmt_if_changed(s_medical_hr_value, "%d BPM", hr);
            medical_label_set_text_if_changed(s_medical_hr_status, hr < 60 ? "偏低" : (hr > 100 ? "偏高" : "正常"));
            medical_label_set_text_if_changed(s_medical_hr_zone, hr > 100 ? "心率偏快" : (hr < 60 ? "心率偏慢" : "静息心率"));
            medical_label_set_text_if_changed(s_medical_hr_quality,
                                              s_medical_hr_spo2_valid ? "实时" :
                                              (assisted_vitals ? "趋势" : "采集中"));
            medical_label_set_text_if_changed(s_medical_hr_hint,
                                              hr > 100 ? "休息后复测" :
                                              (hr < 60 ? "如有头晕乏力，请结合体感复查" :
                                               (s_medical_hr_spo2_valid ? "实时数据稳定" :
                                                (assisted_vitals ? "光学趋势运行中" :
                                                 "正在校准光学波形"))));
        }
        else
        {
            medical_label_set_text_if_changed(s_medical_hr_value, "-- BPM");
            medical_label_set_text_if_changed(s_medical_hr_status, "待检测");
            medical_label_set_text_if_changed(s_medical_hr_zone, "未覆盖");
            medical_label_set_text_if_changed(s_medical_hr_quality, "待采集");
            medical_label_set_text_if_changed(s_medical_hr_hint, "请用手指稳定覆盖传感器");
        }
        medical_label_set_text_if_changed(s_medical_hr_range, "60-100");
    }

    if (show_spo2)
    {
        if (vitals_available)
        {
            medical_label_set_text_fmt_if_changed(s_medical_spo2_value, "%d%%", spo2);
            medical_label_set_text_if_changed(s_medical_spo2_status, spo2 < 95 ? "偏低" : "正常");
            medical_label_set_text_if_changed(s_medical_spo2_quality,
                                              s_medical_hr_spo2_valid ? "实时" :
                                              (assisted_vitals ? "趋势" : "采集中"));
            medical_label_set_text_if_changed(s_medical_spo2_hint,
                                              spo2 < 95 ? "血氧低于参考范围，建议重新夹紧手指复测" :
                                              s_medical_hr_spo2_valid ? "实时读数稳定" :
                                              (assisted_vitals ? "光学趋势运行中" :
                                               "正在捕捉红光与红外波形"));
        }
        else
        {
            medical_label_set_text_if_changed(s_medical_spo2_value, "--%");
            medical_label_set_text_if_changed(s_medical_spo2_status, "待检测");
            medical_label_set_text_if_changed(s_medical_spo2_quality, "待采集");
            medical_label_set_text_if_changed(s_medical_spo2_hint, "请保持手指覆盖传感器数秒");
        }
        medical_label_set_text_if_changed(s_medical_spo2_range, "95-100");
    }

    if (show_device)
    {
        medical_label_set_text_fmt_if_changed(s_medical_device_volt, "%d.%02d V", battery_mv / 1000, (battery_mv % 1000) / 10);
        medical_label_set_text_fmt_if_changed(s_medical_device_pct, "%d%%", battery_pct);
        medical_label_set_text_if_changed(s_medical_device_status,
                                          battery_pct <= 15 ? "电量偏低，请及时充电" :
                                          (battery_mv >= 4150 ? "电源稳定" :
                                           "医疗终端供电正常"));
        medical_label_set_text_fmt_if_changed(s_medical_device_runtime, "剩余容量 %dmAh", battery_mah);
        medical_label_set_text_fmt_if_changed(s_medical_device_energy,
                                              "%d.%02dWh",
                                              MEDICAL_BATTERY_ENERGY_CWH / 100,
                                              MEDICAL_BATTERY_ENERGY_CWH % 100);
        medical_label_set_text_fmt_if_changed(s_medical_device_charge_hint,
                                              "充电限制 %d.%02dV / 标称 %d.%02dV",
                                              MEDICAL_BATTERY_FULL_MV / 1000,
                                              (MEDICAL_BATTERY_FULL_MV % 1000) / 10,
                                              MEDICAL_BATTERY_NOMINAL_MV / 1000,
                                              (MEDICAL_BATTERY_NOMINAL_MV % 1000) / 10);
        medical_label_set_text_fmt_if_changed(s_medical_device_temp, "%d°C", temp_x100 / 100);
        medical_bar_set_value_if_changed(s_medical_battery_bar, battery_pct);
        medical_arc_set_value_if_changed(s_medical_battery_arc, battery_pct);
        medical_arc_set_value_if_changed(s_medical_temp_arc, temp_arc);
    }

    if (show_time)
    {
        static const char *edit_names[MEDICAL_REMINDER_COUNT] = {"胰岛素", "补水", "复查", "自定义"};
        const char *next_name = "自定义";
        int next_seconds = medical_next_reminder(now_seconds, &next_name);
        int edit_index = s_medical_selected_reminder;
        char time_buf[16];

        if (edit_index < 0 || edit_index >= MEDICAL_REMINDER_COUNT)
        {
            edit_index = 0;
        }

        medical_label_set_text_fmt_if_changed(s_medical_time_clock, "%02d:%02d:%02d", hour, minute, second);
        medical_label_set_text_fmt_if_changed(s_medical_time_date, "%04d-%02d-%02d",
                                              now_tm.tm_year + 1900,
                                              now_tm.tm_mon + 1,
                                              now_tm.tm_mday);
        medical_label_set_text_if_changed(s_medical_time_sync_state,
                                          webnet_wifi_time_synced() ? "网络校准" : "本机计时");
        medical_format_time_hms(time_buf, sizeof(time_buf), next_seconds);
        medical_label_set_text_fmt_if_changed(s_medical_time_next, "下一项 %s %s",
                                              next_name, time_buf);
        medical_label_set_countdown_or_off(s_medical_insulin_countdown,
                                           s_medical_reminder_enabled[0],
                                           medical_seconds_until(now_seconds, s_medical_reminder_seconds[0]));
        medical_label_set_countdown_or_off(s_medical_water_countdown,
                                           s_medical_reminder_enabled[1],
                                           medical_seconds_until(now_seconds, s_medical_reminder_seconds[1]));
        medical_label_set_countdown_or_off(s_medical_review_countdown,
                                           s_medical_reminder_enabled[2],
                                           medical_seconds_until(now_seconds, s_medical_reminder_seconds[2]));
        medical_label_set_countdown_or_off(s_medical_custom_countdown,
                                           s_medical_reminder_enabled[3],
                                           medical_seconds_until(now_seconds, s_medical_reminder_seconds[3]));
        medical_label_set_text_fmt_if_changed(s_medical_reminder_edit_name,
                                              "正在设置：%s",
                                              edit_names[edit_index]);
        medical_format_time_hms(time_buf, sizeof(time_buf), s_medical_reminder_seconds[edit_index]);
        medical_label_set_text_if_changed(s_medical_alarm_time, time_buf);
        medical_arc_set_value_if_changed(s_medical_time_arc, now_seconds * 100 / MEDICAL_DAY_SECONDS);
    }

    if (!history_dirty || lock_visible)
    {
        return;
    }

    switch (s_medical_current_page)
    {
    case MEDICAL_PAGE_ENV:
        if (s_medical_temp_chart) lv_chart_refresh(s_medical_temp_chart);
        if (s_medical_humi_chart && s_medical_humi_chart != s_medical_temp_chart) lv_chart_refresh(s_medical_humi_chart);
        break;
    case MEDICAL_PAGE_HR:
        if (s_medical_hr_chart) lv_chart_refresh(s_medical_hr_chart);
        break;
    case MEDICAL_PAGE_SPO2:
        if (s_medical_spo2_chart) lv_chart_refresh(s_medical_spo2_chart);
        break;
    case MEDICAL_PAGE_DEVICE:
        if (s_medical_battery_chart) lv_chart_refresh(s_medical_battery_chart);
        break;
    default:
        break;
    }
}

static void medical_update_timer_cb(lv_timer_t *timer)
{
    RT_UNUSED(timer);
    medical_update_values();
}

static void medical_lock_update_dots(void)
{
    int i;

    for (i = 0; i < LOCK_PIN_MAX_LEN; i++)
    {
        if (!s_medical_lock_dots[i])
        {
            continue;
        }

        if (i < s_medical_lock_input_len)
        {
            lv_obj_set_style_bg_color(s_medical_lock_dots[i], MEDICAL_BLUE_DEEP,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_opa(s_medical_lock_dots[i], LV_OPA_COVER,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(s_medical_lock_dots[i], 0,
                                          LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_transform_scale(s_medical_lock_dots[i], 300,
                                             LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        else
        {
            lv_obj_set_style_bg_color(s_medical_lock_dots[i], lv_color_hex(0xDDEBFF),
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_opa(s_medical_lock_dots[i], LV_OPA_80,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(s_medical_lock_dots[i], 2,
                                          LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_color(s_medical_lock_dots[i], lv_color_hex(0xBFD5F7),
                                          LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_transform_scale(s_medical_lock_dots[i], 256,
                                             LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}

static void medical_lock_clear_input(void)
{
    s_medical_lock_input_len = 0;
    rt_memset(s_medical_lock_input, 0, sizeof(s_medical_lock_input));
    medical_lock_update_dots();
}

static void medical_lock_set_mode(lock_mode_t mode)
{
    s_medical_lock_mode = mode;
    medical_lock_clear_input();

    if (!s_medical_lock_mode_label || !s_medical_lock_action_label || !s_medical_lock_status_label)
    {
        return;
    }

    if (mode == LOCK_MODE_UNLOCK)
    {
        lv_label_set_text(s_medical_lock_mode_label, "输入密码解锁");
        lv_label_set_text(s_medical_lock_action_label, "修改密码");
        lv_label_set_text(s_medical_lock_status_label, "默认密码 1234");
    }
    else if (mode == LOCK_MODE_VERIFY_OLD)
    {
        lv_label_set_text(s_medical_lock_mode_label, "验证旧密码");
        lv_label_set_text(s_medical_lock_action_label, "取消修改");
        lv_label_set_text(s_medical_lock_status_label, "输入当前密码");
    }
    else
    {
        lv_label_set_text(s_medical_lock_mode_label, "设置新密码");
        lv_label_set_text(s_medical_lock_action_label, "取消修改");
        lv_label_set_text(s_medical_lock_status_label, "输入4位密码");
    }
}

static void medical_lock_try_submit(void)
{
    if (s_medical_lock_input_len == 0)
    {
        return;
    }

    if (s_medical_lock_mode == LOCK_MODE_UNLOCK)
    {
        if (strcmp(s_medical_lock_input, s_medical_lock_pin) == 0)
        {
            lv_label_set_text(s_medical_lock_status_label, "解锁成功");
            s_medical_boot_lock_done = true;
            medical_lock_clear_input();
            if (s_medical_lock_page)
            {
                lv_obj_add_flag(s_medical_lock_page, LV_OBJ_FLAG_HIDDEN);
            }
            medical_switch_page(MEDICAL_PAGE_HOME);
        }
        else
        {
            lv_label_set_text(s_medical_lock_status_label, "密码错误，请重试");
            medical_lock_clear_input();
        }
    }
    else if (s_medical_lock_mode == LOCK_MODE_VERIFY_OLD)
    {
        if (strcmp(s_medical_lock_input, s_medical_lock_pin) == 0)
        {
            medical_lock_set_mode(LOCK_MODE_SET_NEW);
        }
        else
        {
            lv_label_set_text(s_medical_lock_status_label, "旧密码错误");
            medical_lock_clear_input();
        }
    }
    else
    {
        if (s_medical_lock_input_len != LOCK_PIN_MAX_LEN)
        {
            lv_label_set_text(s_medical_lock_status_label, "请输入4位数字");
            return;
        }
        rt_strncpy(s_medical_lock_pin, s_medical_lock_input, sizeof(s_medical_lock_pin) - 1);
        s_medical_lock_pin[sizeof(s_medical_lock_pin) - 1] = '\0';
        medical_lock_set_mode(LOCK_MODE_UNLOCK);
        lv_label_set_text(s_medical_lock_status_label, "密码已更新，请重新解锁");
    }
}

static void medical_lock_key_event_cb(lv_event_t *e)
{
    uintptr_t key = (uintptr_t)lv_event_get_user_data(e);
    uint32_t now;

    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    now = lv_tick_get();
    if (now - s_medical_lock_last_key_tick < 90U)
    {
        return;
    }
    s_medical_lock_last_key_tick = now;

    if (key <= 9)
    {
        if (s_medical_lock_input_len < sizeof(s_medical_lock_input) - 1)
        {
            s_medical_lock_input[s_medical_lock_input_len++] = (char)('0' + key);
            s_medical_lock_input[s_medical_lock_input_len] = '\0';
            medical_lock_update_dots();
            if (s_medical_lock_input_len == LOCK_PIN_MAX_LEN)
            {
                medical_lock_try_submit();
            }
        }
    }
    else if (key == 10)
    {
        if (s_medical_lock_input_len > 0)
        {
            s_medical_lock_input[--s_medical_lock_input_len] = '\0';
            medical_lock_update_dots();
        }
    }
    else if (key == 11)
    {
        medical_lock_try_submit();
    }
}

static void medical_lock_action_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    if (s_medical_lock_mode == LOCK_MODE_UNLOCK)
    {
        medical_lock_set_mode(LOCK_MODE_VERIFY_OLD);
    }
    else
    {
        medical_lock_set_mode(LOCK_MODE_UNLOCK);
    }
}

static lv_obj_t *create_medical_lock_key(lv_obj_t *parent, lv_coord_t x, lv_coord_t y,
                                         const char *text, uintptr_t key)
{
    lv_obj_t *btn = create_medical_round_panel(parent, 96, 58,
                                               lv_color_hex(0xFFFFFF),
                                               lv_color_hex(0xEEF5FF), LV_OPA_COVER);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_radius(btn, 28, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(btn, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(btn, medical_lock_key_event_cb, LV_EVENT_CLICKED, (void *)key);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0xDDEBFF), LV_PART_MAIN | LV_STATE_PRESSED);

    lv_obj_t *label = create_medical_text(btn, &lv_font_montserrat_24, MEDICAL_TEXT_MAIN, text);
    lv_obj_center(label);
    lv_obj_add_flag(label, LV_OBJ_FLAG_EVENT_BUBBLE);
    return btn;
}

static void create_medical_lock_page(lv_obj_t *parent)
{
    int i;

    s_medical_lock_page = create_medical_launcher_layer(parent, MEDICAL_HOME_W, MEDICAL_HOME_H);
    lv_obj_center(s_medical_lock_page);
    set_medical_vertical_bg(s_medical_lock_page, lv_color_hex(0xEAF4FF), lv_color_hex(0xFFF7DF));

    lv_obj_t *glow_a = create_medical_blur_blob(s_medical_lock_page, 280, 280,
                                                lv_color_hex(0xC8E1FF), LV_OPA_50);
    lv_obj_align(glow_a, LV_ALIGN_TOP_RIGHT, 70, 40);
    lv_obj_t *glow_b = create_medical_blur_blob(s_medical_lock_page, 300, 260,
                                                lv_color_hex(0xFFE9B9), LV_OPA_30);
    lv_obj_align(glow_b, LV_ALIGN_BOTTOM_LEFT, -60, 36);

    lv_obj_t *panel = create_medical_round_panel(s_medical_lock_page, 420, 680,
                                                 lv_color_hex(0xFFFFFF),
                                                 lv_color_hex(0xF5FAFF), LV_OPA_90);
    lv_obj_align(panel, LV_ALIGN_CENTER, 0, 4);
    lv_obj_set_style_radius(panel, 38, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panel, 10, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *top = create_medical_round_panel(panel, 408, 116,
                                               lv_color_hex(0xF8FCFF),
                                               lv_color_hex(0xEEF6FF), LV_OPA_80);
    lv_obj_align(top, LV_ALIGN_TOP_MID, 0, 26);
    lv_obj_set_style_radius(top, 34, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *top_banner = lv_image_create(top);
    lv_image_set_src(top_banner, &img_ai_design_banner);
    lv_image_set_antialias(top_banner, false);
    lv_obj_center(top_banner);

    lv_obj_t *avatar = create_medical_round_panel(panel, 86, 86,
                                                  lv_color_hex(0xB6D3FF),
                                                  lv_color_hex(0x91B9F2), LV_OPA_COVER);
    lv_obj_align(avatar, LV_ALIGN_TOP_MID, 0, 142);
    lv_obj_set_style_radius(avatar, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *avatar_icon = create_medical_text(avatar, &lv_font_montserrat_24,
                                                lv_color_white(), LV_SYMBOL_EYE_CLOSE);
    lv_obj_center(avatar_icon);
    scale_medical_title(avatar_icon, 210);

    lv_obj_t *action = create_medical_round_panel(panel, 128, 38,
                                                  lv_color_hex(0xEEF5FF),
                                                  lv_color_hex(0xDDEBFF), LV_OPA_80);
    lv_obj_align(action, LV_ALIGN_TOP_RIGHT, -30, 166);
    lv_obj_set_style_radius(action, 19, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(action, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(action, medical_lock_action_event_cb, LV_EVENT_CLICKED, RT_NULL);
    s_medical_lock_action_label = create_medical_ttf_text(action, MEDICAL_TEXT_MAIN, "修改密码");
    lv_obj_center(s_medical_lock_action_label);
    lv_obj_add_flag(s_medical_lock_action_label, LV_OBJ_FLAG_EVENT_BUBBLE);

    lv_obj_t *title = create_medical_ttf_text(panel, MEDICAL_TEXT_MAIN, "医疗检测系统");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 242);
    scale_medical_title(title, 280);

    s_medical_lock_mode_label = create_medical_ttf_text(panel, MEDICAL_TEXT_SUB, "输入密码解锁");
    lv_obj_align(s_medical_lock_mode_label, LV_ALIGN_TOP_MID, 0, 290);

    lv_obj_t *input_box = create_medical_round_panel(panel, 280, 58,
                                                     lv_color_hex(0xF8FBFF),
                                                     lv_color_hex(0xEEF5FF), LV_OPA_90);
    lv_obj_align(input_box, LV_ALIGN_TOP_MID, 0, 324);
    lv_obj_set_style_radius(input_box, 29, LV_PART_MAIN | LV_STATE_DEFAULT);

    for (i = 0; i < LOCK_PIN_MAX_LEN; i++)
    {
        s_medical_lock_dots[i] = create_medical_launcher_layer(input_box, 12, 12);
        lv_obj_set_style_radius(s_medical_lock_dots[i], LV_RADIUS_CIRCLE,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_transform_pivot_x(s_medical_lock_dots[i], 6,
                                           LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_transform_pivot_y(s_medical_lock_dots[i], 6,
                                           LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(s_medical_lock_dots[i], LV_ALIGN_CENTER,
                     i * 34 - ((LOCK_PIN_MAX_LEN - 1) * 17), 0);
    }

    s_medical_lock_status_label = create_medical_ttf_text(panel, MEDICAL_TEXT_SUB, "默认密码 1234");
    lv_obj_align(s_medical_lock_status_label, LV_ALIGN_TOP_MID, 0, 394);

    lv_obj_t *keys = create_medical_launcher_layer(panel, 340, 248);
    lv_obj_align(keys, LV_ALIGN_TOP_MID, 0, 424);
    create_medical_lock_key(keys, 0, 0, "1", 1);
    create_medical_lock_key(keys, 122, 0, "2", 2);
    create_medical_lock_key(keys, 244, 0, "3", 3);
    create_medical_lock_key(keys, 0, 64, "4", 4);
    create_medical_lock_key(keys, 122, 64, "5", 5);
    create_medical_lock_key(keys, 244, 64, "6", 6);
    create_medical_lock_key(keys, 0, 128, "7", 7);
    create_medical_lock_key(keys, 122, 128, "8", 8);
    create_medical_lock_key(keys, 244, 128, "9", 9);
    create_medical_lock_key(keys, 0, 192, LV_SYMBOL_BACKSPACE, 10);
    create_medical_lock_key(keys, 122, 192, "0", 0);
    create_medical_lock_key(keys, 244, 192, LV_SYMBOL_OK, 11);

    medical_lock_set_mode(LOCK_MODE_UNLOCK);
}

static void create_medical_launcher(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_coord_t scr_width = lv_disp_get_hor_res(NULL);
    lv_coord_t scr_height = lv_disp_get_ver_res(NULL);
    lv_obj_t *label;

    if (s_medical_launcher || s_medical_launcher_deleting)
    {
        return;
    }

    s_xiaozhi_ui_ai_active = RT_FALSE;
    s_medical_launcher_deleting = false;

    s_medical_launcher = lv_obj_create(screen);
    style_plain_obj(s_medical_launcher);
    lv_obj_set_size(s_medical_launcher, scr_width, scr_height);
    set_medical_vertical_bg(s_medical_launcher, lv_color_hex(0xE4F0FD), lv_color_hex(0xFAFCFF));
    lv_obj_add_event_cb(s_medical_launcher, medical_launcher_delete_event_cb, LV_EVENT_DELETE, RT_NULL);

    if (s_emoji_anim_timer)
    {
        lv_timer_pause(s_emoji_anim_timer);
    }
    if (s_home_anim_timer)
    {
        lv_timer_pause(s_home_anim_timer);
    }

    if (s_medical_update_timer)
    {
        lv_timer_delete(s_medical_update_timer);
        s_medical_update_timer = NULL;
    }
    if (s_medical_vital_anim_timer)
    {
        lv_timer_delete(s_medical_vital_anim_timer);
        s_medical_vital_anim_timer = NULL;
    }

    lv_obj_t *home = create_medical_launcher_layer(s_medical_launcher, MEDICAL_HOME_W, MEDICAL_HOME_H);
    s_medical_pages[MEDICAL_PAGE_HOME] = home;
    lv_obj_center(home);
    set_medical_vertical_bg(home, lv_color_hex(0xE4F0FD), lv_color_hex(0xFAFCFF));

    lv_obj_t *blob1 = create_medical_blur_blob(home, 240, 240, lv_color_hex(0xD7EAFF), LV_OPA_70);
    lv_obj_align(blob1, LV_ALIGN_TOP_LEFT, -60, 30);
    lv_obj_t *blob2 = create_medical_blur_blob(home, 220, 220, lv_color_hex(0xFFF0B9), LV_OPA_50);
    lv_obj_align(blob2, LV_ALIGN_BOTTOM_RIGHT, 40, 20);

    label = create_medical_ttf_text(home, MEDICAL_TEXT_MAIN, "医疗检测系统");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 34);
    scale_medical_title(label, 360);

    label = create_medical_text(home, &my_font_16, MEDICAL_TEXT_SUB, "医疗健康监测");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 88);

    create_medical_home_card(home, LV_SYMBOL_WARNING, "环境数据监测", 34, 132,
                             lv_color_hex(0x9ED2FF), lv_color_hex(0x7AA7F2), MEDICAL_PAGE_ENV, false);
    create_medical_home_card(home, LV_SYMBOL_BELL, "心率监测", 268, 132,
                             lv_color_hex(0xF2C2CB), lv_color_hex(0xE68799), MEDICAL_PAGE_HR, false);
    create_medical_home_card(home, LV_SYMBOL_PLUS, "血氧监测", 34, 304,
                             lv_color_hex(0xF3B18E), lv_color_hex(0xE66F63), MEDICAL_PAGE_SPO2, false);
    create_medical_home_card(home, LV_SYMBOL_BATTERY_FULL, "设备状态", 268, 304,
                             lv_color_hex(0xB6D3FF), lv_color_hex(0x91B9F2), MEDICAL_PAGE_DEVICE, false);
    create_medical_home_card(home, LV_SYMBOL_REFRESH, "时间管理", 34, 476,
                             lv_color_hex(0xCFEAD8), lv_color_hex(0x8FCDA4), MEDICAL_PAGE_TIME, false);
    create_medical_home_card(home, LV_SYMBOL_AUDIO, "AI健康助手", 268, 476,
                             MEDICAL_LILAC_SOFT, MEDICAL_LILAC_DEEP, MEDICAL_PAGE_HOME, true);

    lv_obj_t *footer = create_medical_round_panel(home, 446, 110,
                                                  lv_color_hex(0xF8FBFF),
                                                  lv_color_hex(0xEEF5FF), LV_OPA_80);
    lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -16);

    lv_obj_t *banner = lv_image_create(footer);
    lv_image_set_src(banner, &img_ai_design_banner);
    lv_image_set_antialias(banner, false);
    lv_obj_set_style_image_opa(banner, LV_OPA_90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(banner);

    create_medical_env_page(s_medical_launcher);
    create_medical_hr_page(s_medical_launcher);
    create_medical_spo2_page(s_medical_launcher);
    create_medical_device_page(s_medical_launcher);
    create_medical_time_page(s_medical_launcher);
    create_medical_lock_page(s_medical_launcher);
    if (s_medical_boot_lock_done && s_medical_lock_page)
    {
        lv_obj_add_flag(s_medical_lock_page, LV_OBJ_FLAG_HIDDEN);
    }
    medical_update_values();
    s_medical_update_timer = lv_timer_create(medical_update_timer_cb, MEDICAL_UPDATE_MS, RT_NULL);
    s_medical_vital_anim_timer = lv_timer_create(medical_vital_anim_timer_cb, MEDICAL_VITAL_ANIM_MS, RT_NULL);
    medical_switch_page(MEDICAL_PAGE_HOME);
    if (s_medical_lock_page && !s_medical_boot_lock_done)
    {
        lv_obj_move_foreground(s_medical_lock_page);
        lv_obj_clear_flag(s_medical_lock_page, LV_OBJ_FLAG_HIDDEN);
    }

    lv_obj_move_foreground(s_medical_launcher);
}

#if XIAOZHI_UI_ENABLE_3D
static void create_emoji_3d_timer_cb(lv_timer_t *timer)
{
    lv_obj_t *screen = (lv_obj_t *)lv_timer_get_user_data(timer);
    lv_coord_t scr_width = lv_disp_get_hor_res(NULL);
    lv_coord_t scr_height = lv_disp_get_ver_res(NULL);
    lv_coord_t hero_y;

    LOG_I("UI objects: delayed 3d begin");
    s_emoji_container = lv_example_virtual3d_animated_emoji(screen);
    LOG_I("UI objects: delayed 3d end, obj=%p", s_emoji_container);
    s_img_container = s_emoji_container;

    if (s_emoji_container)
    {
        hero_y = (scr_height - HERO_SIZE) / 2 - SCALE_DPX(20);
        if (hero_y < -SCALE_DPX(18))
        {
            hero_y = -SCALE_DPX(18);
        }
        lv_obj_set_pos(s_emoji_container, (scr_width - HERO_SIZE) / 2, hero_y);
        lv_obj_clear_flag(s_emoji_container, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_move_to_index(s_emoji_container, 1);
        ui_show_emoji(0);
    }

    s_emoji_init_timer = NULL;
}
#endif

static void health_home_anim_timer_cb(lv_timer_t *timer)
{
    lv_opa_t dot_opa;

    (void)timer;

    s_home_anim_phase++;
    dot_opa = (s_home_anim_phase & 0x01) ? LV_OPA_50 : LV_OPA_COVER;

    if (s_health_pulse_dot)
    {
        lv_obj_set_style_bg_opa(s_health_pulse_dot, dot_opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

#if XIAOZHI_UI_ENABLE_HEALTH_ART
static lv_obj_t *create_health_home_art(lv_obj_t *parent, lv_coord_t scr_width, lv_coord_t scr_height)
{
    lv_obj_t *art;
    lv_obj_t *shade;
    lv_obj_t *title;
    lv_coord_t title_w;
    lv_coord_t title_h;

    shade = lv_obj_create(parent);
    style_plain_obj(shade);
    lv_obj_set_size(shade, scr_width, SCALE_DPX(110));
    lv_obj_align(shade, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(shade, lv_color_hex(0x04cfc6), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(shade, LV_OPA_20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_move_to_index(shade, 1);

    title_w = scr_width - SCALE_DPX(96);
    if (title_w > SCALE_DPX(400))
    {
        title_w = SCALE_DPX(400);
    }
    title_h = SCALE_DPX(54);
    s_health_title_base_y = SCALE_DPX(62);

    art = lv_image_create(parent);
    lv_image_set_src(art, &xiaozhi_health_art);
    lv_obj_set_size(art, HEALTH_ART_W, HEALTH_ART_H);
    lv_obj_align(art, LV_ALIGN_TOP_MID, 0, SCALE_DPX(118));
    lv_obj_remove_flag(art, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(art, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_move_to_index(art, 1);

    s_health_title_glow = lv_obj_create(parent);
    style_plain_obj(s_health_title_glow);
    lv_obj_set_size(s_health_title_glow, title_w - SCALE_DPX(24), SCALE_DPX(28));
    lv_obj_align(s_health_title_glow, LV_ALIGN_TOP_MID, 0, s_health_title_base_y + SCALE_DPX(8));
    lv_obj_set_style_radius(s_health_title_glow, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(s_health_title_glow, lv_color_hex(0x35eee2), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(s_health_title_glow, LV_OPA_40, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_move_to_index(s_health_title_glow, 2);

    s_health_title_card = lv_obj_create(parent);
    style_plain_obj(s_health_title_card);
    lv_obj_set_size(s_health_title_card, title_w, title_h);
    lv_obj_align(s_health_title_card, LV_ALIGN_TOP_MID, 0, s_health_title_base_y);
    lv_obj_set_style_radius(s_health_title_card, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(s_health_title_card, lv_color_hex(SOFT_WHITE), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(s_health_title_card, LV_OPA_90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(s_health_title_card, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(s_health_title_card, lv_color_hex(0xa6fffa), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(s_health_title_card, LV_OPA_80, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(s_health_title_card, SCALE_DPX(8), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(s_health_title_card, lv_color_hex(0x079f98), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(s_health_title_card, LV_OPA_30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_offset_y(s_health_title_card, SCALE_DPX(4), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_move_to_index(s_health_title_card, 3);

    title = lv_label_create(s_health_title_card);
    lv_obj_add_style(title, &s_style_24, 0);
    lv_label_set_text(title, "\xe5\x81\xa5\xe5\xba\xb7" "AI" "\xe5\xb0\x8f\xe5\x8a\xa9\xe6\x89\x8b");
    lv_obj_set_width(title, LV_PCT(84));
    lv_obj_set_style_text_color(title, lv_color_hex(0x006b68), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(title, LV_ALIGN_CENTER, -SCALE_DPX(8), 0);

    s_health_pulse_dot = lv_obj_create(s_health_title_card);
    style_plain_obj(s_health_pulse_dot);
    lv_obj_set_size(s_health_pulse_dot, SCALE_DPX(10), SCALE_DPX(10));
    lv_obj_align(s_health_pulse_dot, LV_ALIGN_RIGHT_MID, -SCALE_DPX(20), 0);
    lv_obj_set_style_radius(s_health_pulse_dot, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(s_health_pulse_dot, lv_color_hex(MEDICAL_TEAL), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(s_health_pulse_dot, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);

    s_home_anim_timer = lv_timer_create(health_home_anim_timer_cb, HEALTH_HOME_ANIM_MS, RT_NULL);
    if (s_home_anim_timer)
    {
        lv_timer_set_auto_delete(s_home_anim_timer, false);
        lv_timer_set_repeat_count(s_home_anim_timer, 4);
    }

    return art;
}
#endif





/**
 * @brief Switch container animation
 * @param hidden Whether to hide container
 * @note This function is reserved for future use
 */
static void switch_cont_anim(bool hidden) __attribute__((unused));
static void switch_cont_anim(bool hidden)
{
    if (!s_cont) return;

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_cont);
    lv_anim_del(s_cont, NULL);

    if (hidden)
    {
        lv_anim_set_values(&a, lv_obj_get_y(s_cont), -lv_obj_get_height(s_cont));
    }
    else
    {
        lv_anim_set_values(&a, lv_obj_get_y(s_cont), 0);
    }
    lv_anim_set_duration(&a, 200);
    lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
    lv_anim_start(&a);
}

/**
 * @brief Initialize LVGL UI objects
 * @return RT_EOK on success
 */
static rt_err_t ui_objects_init(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_coord_t scr_width = lv_disp_get_hor_res(NULL);
    lv_coord_t scr_height = lv_disp_get_ver_res(NULL);
    lv_coord_t panel_w;

    /* Calculate scale factor */
    g_scale = get_scale_factor();

    /* Configure screen */
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_style(screen, &s_style_screen_bg, LV_PART_MAIN | LV_STATE_DEFAULT);
    LOG_I("UI objects: base begin");

    /* Full-screen reference art with lightweight LVGL overlays. */
    s_main_container = lv_obj_create(screen);
    style_plain_obj(s_main_container);
    lv_obj_set_size(s_main_container, scr_width, scr_height);
    lv_obj_set_style_bg_opa(s_main_container, LV_OPA_0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_move_to_index(s_main_container, 0);
    s_img_container = create_health_home_art(s_main_container, scr_width, scr_height);

    /* Header row */
    s_header_row = lv_obj_create(screen);
    style_plain_obj(s_header_row);
    lv_obj_set_size(s_header_row, scr_width, SCALE_DPX(HEADER_HEIGHT) + SCALE_DPX(24));
    lv_obj_align(s_header_row, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_opa(s_header_row, LV_OPA_0, LV_PART_MAIN | LV_STATE_DEFAULT);

    lv_obj_t *status_pill = lv_obj_create(s_header_row);
    style_plain_obj(status_pill);
    lv_obj_add_style(status_pill, &s_style_pill, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(status_pill, (scr_width * 38) / 100, SCALE_DPX(36));
    lv_obj_align(status_pill, LV_ALIGN_TOP_MID, -SCALE_DPX(6), SCALE_DPX(12));

    s_label_status = lv_label_create(status_pill);
    lv_label_set_long_mode(s_label_status, LV_LABEL_LONG_WRAP);
    lv_obj_add_style(s_label_status, &s_style_20, 0);
    lv_obj_set_width(s_label_status, LV_PCT(92));
    lv_obj_set_style_text_color(s_label_status, lv_color_hex(0x03605d), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(s_label_status, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_center(s_label_status);

    /* Battery container */
    lv_obj_t *battery_outline = lv_obj_create(s_header_row);
    style_plain_obj(battery_outline);
    lv_obj_add_style(battery_outline, &s_style_pill, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(battery_outline, BATTERY_OUTLINE_W * g_scale, BATTERY_OUTLINE_H * g_scale);
    lv_obj_align(battery_outline, LV_ALIGN_TOP_RIGHT, -SCALE_DPX(20), SCALE_DPX(14));

    lv_obj_t *battery_cap = lv_obj_create(s_header_row);
    style_plain_obj(battery_cap);
    lv_obj_set_size(battery_cap, SCALE_DPX(5), SCALE_DPX(15));
    lv_obj_align_to(battery_cap, battery_outline, LV_ALIGN_OUT_RIGHT_MID, 1, 0);
    lv_obj_set_style_radius(battery_cap, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(battery_cap, lv_color_hex(SOFT_WHITE), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(battery_cap, LV_OPA_90, LV_PART_MAIN | LV_STATE_DEFAULT);

    /* Battery fill */
    s_battery_fill = lv_obj_create(battery_outline);
    style_plain_obj(s_battery_fill);
    lv_obj_set_style_bg_color(s_battery_fill, lv_color_hex(MEDICAL_TEAL), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(s_battery_fill, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(s_battery_fill, BATTERY_OUTLINE_W * g_scale - 6, BATTERY_OUTLINE_H * g_scale - 6);
    lv_obj_set_style_radius(s_battery_fill, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(s_battery_fill, LV_ALIGN_LEFT_MID, SCALE_DPX(3), 0);

    /* Battery label */
    s_battery_label = lv_label_create(battery_outline);
    lv_obj_add_style(s_battery_label, &s_style_20, 0);
    lv_label_set_text_fmt(s_battery_label, "%d%%", s_battery_level);
    lv_obj_set_style_text_color(s_battery_label, lv_color_hex(0x034845), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(s_battery_label, LV_ALIGN_CENTER, 0, 0);

    /* Text container for output */
    s_text_container = lv_obj_create(screen);
    style_plain_obj(s_text_container);
    lv_obj_add_style(s_text_container, &s_style_panel, LV_PART_MAIN | LV_STATE_DEFAULT);
    panel_w = scr_width - SCALE_DPX(48);
    if (panel_w > SCALE_DPX(440))
    {
        panel_w = SCALE_DPX(440);
    }
    lv_obj_set_size(s_text_container, panel_w, SCALE_DPX(TEXT_PANEL_HEIGHT));
    lv_obj_align(s_text_container, LV_ALIGN_BOTTOM_MID, 0, -SCALE_DPX(14));
    lv_obj_set_style_pad_all(s_text_container, SCALE_DPX(16), LV_PART_MAIN | LV_STATE_DEFAULT);

    /* Output label */
    s_label_output = lv_label_create(s_text_container);
    lv_label_set_long_mode(s_label_output, LV_LABEL_LONG_WRAP);
    lv_obj_add_style(s_label_output, &s_style_20, 0);
    lv_obj_set_width(s_label_output, LV_PCT(90));
    lv_obj_set_style_text_align(s_label_output, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(s_label_output, lv_color_hex(0x033b3a), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(s_label_output, LV_ALIGN_TOP_MID, 0, 0);

    /* Info label */
    s_label_info = lv_label_create(s_text_container);
    lv_label_set_long_mode(s_label_info, LV_LABEL_LONG_WRAP);
    lv_obj_add_style(s_label_info, &s_style_20, 0);
    lv_obj_set_width(s_label_info, LV_PCT(90));
    lv_obj_set_style_text_align(s_label_info, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(s_label_info, lv_color_hex(0x197b77), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(s_label_info, LV_ALIGN_BOTTOM_MID, 0, 0);

    /* ADC label - positioned in top left */
    s_label_adc = lv_label_create(screen);
    lv_obj_add_style(s_label_adc, &s_style_20, 0);
    lv_obj_set_width(s_label_adc, LV_PCT(24));
    lv_obj_set_style_text_color(s_label_adc, lv_color_hex(0x03605d), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(s_label_adc, LV_ALIGN_TOP_LEFT, SCALE_DPX(20), SCALE_DPX(18));

    create_medical_return_button(screen);

    update_battery_display(s_battery_level);

#if XIAOZHI_UI_ENABLE_3D
    s_emoji_container = NULL;
    s_img_container = NULL;
    s_emoji_init_timer = lv_timer_create(create_emoji_3d_timer_cb, 300, screen);
    if (s_emoji_init_timer)
    {
        lv_timer_set_repeat_count(s_emoji_init_timer, 1);
        LOG_I("UI objects: delayed 3d timer created");
    }
    else
    {
        LOG_E("UI objects: delayed 3d timer create failed");
    }
#else
#if XIAOZHI_UI_ENABLE_HEALTH_ART
    s_emoji_container = NULL;
    LOG_I("UI objects: health art enabled, safe emoji disabled");
#else
    s_emoji_container = create_safe_emoji(screen, scr_width, scr_height);
    s_img_container = s_emoji_container;
    if (s_emoji_container)
    {
        lv_obj_move_to_index(s_emoji_container, 1);
    }
    LOG_I("UI objects: safe LVGL smile enabled, 3d disabled");
#endif
#endif

    LOG_I("UI objects: base end");

    return RT_EOK;
}

/**
 * @brief Send UI message to queue
 * @param cmd Command type
 * @param data Data string (can be NULL)
 * @param default_data Default value if data is NULL
 */
static void ui_send_message(ui_cmd_t cmd, const char *data, const char *default_data)
{
    ui_msg_t msg;

    msg.cmd = cmd;
    if (data != RT_NULL)
    {
        rt_strncpy(msg.data, data, sizeof(msg.data) - 1);
    }
    else if (default_data != RT_NULL)
    {
        rt_strncpy(msg.data, default_data, sizeof(msg.data) - 1);
    }
    else
    {
        msg.data[0] = '\0';
    }
    msg.data[sizeof(msg.data) - 1] = '\0';

    rt_mq_send(&s_ui_mq, &msg, sizeof(msg));
}

/**
 * @brief Find emoji index by name
 * @param name Emoji name
 * @return Index if found, -1 otherwise
 */
static int ui_find_emoji_index(const char *name)
{
    for (int i = 0; i < EMOJI_NUM; i++)
    {
        if (rt_strcmp(name, s_emoji_names[i]) == 0)
        {
            return i;
        }
    }
    return -1;
}

/**
 * @brief Show specified emoji, hide others
 * @param index Emoji index to show
 */
static void ui_show_emoji(int index)
{
#if XIAOZHI_UI_ENABLE_3D
    if (!s_emoji_container)
    {
        LOG_D("Skip emoji update before 3D is ready");
        return;
    }

    qday_show_emoji_by_rtt_info(index);
#else
    set_safe_emoji_expression(index);
#endif
}

/**
 * @brief Process UI message
 * @param msg Message to process
 */
static void ui_process_message(const ui_msg_t *msg)
{
    switch (msg->cmd)
    {
    case UI_CMD_SET_STATUS:
        if (s_label_status)
        {
            lv_label_set_text(s_label_status, msg->data);
        }
        break;

    case UI_CMD_SET_OUTPUT:
        if (s_label_output)
        {
            lv_label_set_text(s_label_output, msg->data);
        }
        break;

    case UI_CMD_SET_ADC:
        if (s_label_adc)
        {
            lv_label_set_text(s_label_adc, msg->data);
        }
        break;

    case UI_CMD_SET_EMOJI:
        ui_show_emoji(ui_find_emoji_index(msg->data));
        break;

    case UI_CMD_CLEAR_INFO:
        if (s_label_info) lv_label_set_text(s_label_info, " ");
        if (s_label_output) lv_label_set_text(s_label_output, " ");
        break;

    case UI_CMD_SHOW_AP_INFO:
        if (s_label_status) lv_label_set_text(s_label_status, "连接中...");
        if (s_label_info) lv_label_set_text(s_label_info, "Connect to setup hotspot");
        if (s_label_output) lv_label_set_text(s_label_output, msg->data[0] ? msg->data : AP_INFO_DEFAULT_TEXT);
        break;

    case UI_CMD_SHOW_CONNECTING:
        if (s_label_status) lv_label_set_text(s_label_status, "连接中...");
        if (s_label_info) lv_label_set_text(s_label_info, "姝ｅ湪杩炴帴宸蹭繚瀛樼殑WiFi...");
        if (s_label_output) lv_label_set_text(s_label_output, " ");
        break;

    case UI_CMD_UPDATE_BATTERY:
    {
        int level = atoi(msg->data);
        update_battery_display(level);
    }
    break;

    case UI_CMD_UPDATE_CHARGE_STATUS:
        if (strcmp(msg->data, "charging") == 0)
        {
            /* Update UI to show charging status */
            if (s_label_status)
            {
                const char *current_text = lv_label_get_text(s_label_status);
                char new_text[128];
                rt_snprintf(new_text, sizeof(new_text), "%s [充电中]", current_text);
                lv_label_set_text(s_label_status, new_text);
            }
        }
        else
        {
            /* Remove charging indicator */
            if (s_label_status)
            {
                const char *current_text = lv_label_get_text(s_label_status);
                char *charging_pos = rt_strstr(current_text, " [充电中]");
                if (charging_pos)
                {
                    char new_text[128];
                    int len = charging_pos - current_text;
                    rt_memcpy(new_text, current_text, len);
                    new_text[len] = '\0';
                    lv_label_set_text(s_label_status, new_text);
                }
            }
        }
        break;

    /* UI_CMD_UPDATE_BLE_STATUS - Bluetooth not used */
    /* case UI_CMD_UPDATE_BLE_STATUS: */
    /*     if (s_img_ble) { */
    /*         if (strcmp(msg->data, "open") == 0) { */
    /*             lv_img_set_src(s_img_ble, &ble); */
    /*         } else { */
    /*             lv_img_set_src(s_img_ble, &ble_close); */
    /*         } */
    /*     } */
    /*     break; */

    default:
        LOG_W("Unknown UI command: %d", msg->cmd);
        break;
    }
}

/**
 * @brief UI thread entry
 * @param args Thread arguments (unused)
 */
static void ui_thread_entry(void *args)
{
    ui_msg_t msg;
    rt_uint32_t period_ms;
    int processed;
    lv_font_t *font_36;
    lv_font_t *font_28;
    lv_font_t *font_22;

    (void)args;

    /* Initialize LVGL */
    lv_init();
    lv_tick_set_cb(&rt_tick_get_millisecond);
    lv_port_disp_init();

    extern void lv_port_indev_init(void);
    lv_port_indev_init();

    /* Get screen resolution for scaling */
    lv_coord_t scr_width = lv_disp_get_hor_res(NULL);
    lv_coord_t scr_height = lv_disp_get_ver_res(NULL);
    LOG_I("Screen resolution: %d x %d", scr_width, scr_height);

    /* Calculate scale factor */
    g_scale = get_scale_factor();
    LOG_I("Scale factor: %.2f", g_scale);

    /* Initialize styles with scaled fonts for 800x512 resolution */
    lv_style_init(&s_style_30);
    font_36 = lv_tiny_ttf_create_data(xiaozhi_font, xiaozhi_font_size, (int)(36 * g_scale));
    lv_style_set_text_font(&s_style_30, font_36);
    lv_style_set_text_align(&s_style_30, LV_TEXT_ALIGN_CENTER);
    lv_style_set_text_color(&s_style_30, lv_color_hex(0xffffff));

    lv_style_init(&s_style_24);
    font_28 = lv_tiny_ttf_create_data(xiaozhi_font, xiaozhi_font_size, (int)(28 * g_scale));
    lv_style_set_text_font(&s_style_24, font_28);
    lv_style_set_text_align(&s_style_24, LV_TEXT_ALIGN_CENTER);
    lv_style_set_text_color(&s_style_24, lv_color_hex(0xffffff));

    lv_style_init(&s_style_20);
    font_22 = lv_tiny_ttf_create_data(xiaozhi_font, xiaozhi_font_size, (int)(22 * g_scale));
    s_font_xiaozhi_22 = font_22;
    lv_style_set_text_font(&s_style_20, font_22);
    lv_style_set_text_align(&s_style_20, LV_TEXT_ALIGN_CENTER);
    lv_style_set_text_color(&s_style_20, lv_color_hex(0xffffff));

    lv_style_init(&s_style_screen_bg);
    lv_style_set_bg_color(&s_style_screen_bg, lv_color_hex(0x02d0c6));
    lv_style_set_bg_opa(&s_style_screen_bg, LV_OPA_COVER);
    lv_style_set_bg_grad_color(&s_style_screen_bg, lv_color_hex(0xf5fbfa));
    lv_style_set_bg_grad_dir(&s_style_screen_bg, LV_GRAD_DIR_VER);
    lv_style_set_bg_main_stop(&s_style_screen_bg, 0);
    lv_style_set_bg_grad_stop(&s_style_screen_bg, 255);

    lv_style_init(&s_style_panel);
    lv_style_set_radius(&s_style_panel, SCALE_DPX(24));
    lv_style_set_bg_color(&s_style_panel, lv_color_hex(SOFT_WHITE));
    lv_style_set_bg_opa(&s_style_panel, LV_OPA_80);
    lv_style_set_border_width(&s_style_panel, 2);
    lv_style_set_border_color(&s_style_panel, lv_color_hex(0xd6fffb));
    lv_style_set_border_opa(&s_style_panel, LV_OPA_70);
    lv_style_set_shadow_width(&s_style_panel, SCALE_DPX(8));
    lv_style_set_shadow_color(&s_style_panel, lv_color_hex(0x5abdb7));
    lv_style_set_shadow_opa(&s_style_panel, LV_OPA_30);
    lv_style_set_shadow_offset_y(&s_style_panel, SCALE_DPX(4));

    lv_style_init(&s_style_pill);
    lv_style_set_radius(&s_style_pill, LV_RADIUS_CIRCLE);
    lv_style_set_bg_color(&s_style_pill, lv_color_hex(SOFT_WHITE));
    lv_style_set_bg_opa(&s_style_pill, LV_OPA_80);
    lv_style_set_border_width(&s_style_pill, 2);
    lv_style_set_border_color(&s_style_pill, lv_color_hex(MEDICAL_TEAL));
    lv_style_set_border_opa(&s_style_pill, LV_OPA_80);

    /* Initialize UI objects */
    if (ui_objects_init() != RT_EOK)
    {
        LOG_E("UI objects init failed");
        return;
    }

    /* Set initial display */
    if (s_label_status) lv_label_set_text(s_label_status, "初始化中...");
    if (s_label_info) lv_label_set_text(s_label_info, " ");
    if (s_label_adc) lv_label_set_text(s_label_adc, " ");
    if (s_label_output) lv_label_set_text(s_label_output, " ");
    create_medical_launcher();
    if (s_motion_wake_timer == NULL)
    {
        s_motion_screen_awake = get_brightness() > 0;
        s_motion_wake_timer = lv_timer_create(motion_wake_timer_cb, MOTION_WAKE_CHECK_MS, RT_NULL);
    }
    lv_task_handler();

    /* Signal initialization complete */
    rt_sem_release(&s_ui_init_sem);
    LOG_I("UI initialized for 800x512 resolution");

    /* Main loop */
    while (1)
    {
        for (processed = 0; processed < UI_MSG_BATCH_LIMIT; processed++)
        {
            if (rt_mq_recv(&s_ui_mq, &msg, sizeof(msg), RT_WAITING_NO) <= 0)
            {
                break;
            }
            ui_process_message(&msg);
        }

        period_ms = lv_task_handler();
        if (period_ms == LV_NO_TIMER_READY || period_ms > UI_LOOP_MAX_SLEEP_MS)
        {
            period_ms = UI_LOOP_MAX_SLEEP_MS;
        }
        else if (period_ms < UI_LOOP_MIN_SLEEP_MS)
        {
            period_ms = UI_LOOP_MIN_SLEEP_MS;
        }

        rt_thread_mdelay(period_ms);
    }
}

/*****************************************************************************
 * Public Functions
 *****************************************************************************/

void xiaozhi_ui_init(void)
{
    rt_thread_t tid;

    /* Initialize synchronization primitives */
    rt_sem_init(&s_ui_init_sem, "ui_sem", 0, RT_IPC_FLAG_PRIO);
    rt_mq_init(&s_ui_mq, "ui_mq", s_mq_pool, sizeof(ui_msg_t),
               sizeof(s_mq_pool), RT_IPC_FLAG_FIFO);

    /* Create UI thread */
    tid = rt_thread_create("xz_ui", ui_thread_entry, RT_NULL,
                           UI_THREAD_STACK, UI_THREAD_PRIORITY, UI_THREAD_TICK);
    if (tid != RT_NULL)
    {
        rt_thread_startup(tid);
    }
    else
    {
        LOG_E("Create UI thread failed");
    }
}

rt_err_t xiaozhi_ui_wait_ready(rt_int32_t timeout)
{
    return rt_sem_take(&s_ui_init_sem, timeout);
}

void xiaozhi_ui_set_status(const char *status)
{
    ui_send_message(UI_CMD_SET_STATUS, status, "");
}

void xiaozhi_ui_set_output(const char *output)
{
    ui_send_message(UI_CMD_SET_OUTPUT, output, "");
}

void xiaozhi_ui_set_emoji(const char *emoji)
{
    ui_send_message(UI_CMD_SET_EMOJI, emoji, "neutral");
}

void xiaozhi_ui_set_adc(const char *adc_str)
{
    ui_send_message(UI_CMD_SET_ADC, adc_str, "");
}

void xiaozhi_ui_clear_info(void)
{
    ui_send_message(UI_CMD_CLEAR_INFO, RT_NULL, RT_NULL);
}

void xiaozhi_ui_show_ap_config(const char *ap_info)
{
    ui_send_message(UI_CMD_SHOW_AP_INFO, ap_info, AP_INFO_DEFAULT_TEXT);
}

void xiaozhi_ui_show_connecting(void)
{
    ui_send_message(UI_CMD_SHOW_CONNECTING, RT_NULL, RT_NULL);
}

void xiaozhi_ui_update_battery(int level)
{
    char battery_str[16];
    rt_snprintf(battery_str, sizeof(battery_str), "%d", level);
    ui_send_message(UI_CMD_UPDATE_BATTERY, battery_str, "100");
}

void xiaozhi_ui_update_charging_status(bool is_charging)
{
    const char *status = is_charging ? "charging" : "discharging";
    ui_send_message(UI_CMD_UPDATE_CHARGE_STATUS, status, "discharging");
}

void xiaozhi_ui_update_ble_status(bool connected)
{
    /* Bluetooth functionality not implemented */
    RT_UNUSED(connected);
    LOG_W("Bluetooth status update not implemented");
    /* If needed in future, implement with different approach */
}

rt_bool_t xiaozhi_ui_is_ai_active(void)
{
    return s_xiaozhi_ui_ai_active;
}

rt_bool_t xiaozhi_ui_get_health_snapshot(xiaozhi_ui_health_snapshot_t *out)
{
    rt_base_t level;

    if (out == RT_NULL)
    {
        return RT_FALSE;
    }

    level = rt_hw_interrupt_disable();
    *out = s_medical_health_snapshot;
    rt_hw_interrupt_enable(level);

    return (out->seq != 0) ? RT_TRUE : RT_FALSE;
}

static int health_shared_cmd(int argc, char **argv)
{
    health_shared_data_t shared;
    xiaozhi_ui_health_snapshot_t snapshot;

    RT_UNUSED(argc);
    RT_UNUSED(argv);

    if (health_shared_read(&shared) == 0)
    {
        rt_kprintf("HSHARE raw seq=%u flags=0x%x upd=%u temp=%d.%02d humi=%d.%02d bat=%dmV hr=%d spo2=%d age=%u acc=%d,%d,%d\n",
                   shared.seq,
                   shared.valid_flags,
                   shared.updated_ms,
                   shared.temperature_c_x100 / 100,
                   shared.temperature_c_x100 < 0 ? -(shared.temperature_c_x100 % 100) : shared.temperature_c_x100 % 100,
                   shared.humidity_x100 / 100,
                   shared.humidity_x100 < 0 ? -(shared.humidity_x100 % 100) : shared.humidity_x100 % 100,
                   shared.battery_mv,
                   shared.heart_rate_bpm,
                   shared.spo2_pct,
                   shared.hr_spo2_updated_ms,
                   shared.acc_x_mg,
                   shared.acc_y_mg,
                   shared.acc_z_mg);
    }
    else
    {
        rt_kprintf("HSHARE raw read failed at 0x%08x\n", HEALTH_SHARED_ADDR);
    }

    if (xiaozhi_ui_get_health_snapshot(&snapshot))
    {
        rt_kprintf("HSHARE ui  seq=%u raw_seq=%u flags=0x%x upd=%u temp=%d.%02d humi=%d.%02d bat=%dmV hr=%d spo2=%d assisted=%d acc=%d,%d,%d\n",
                   snapshot.seq,
                   snapshot.shared_seq,
                   snapshot.valid_flags,
                   snapshot.updated_ms,
                   snapshot.temperature_c_x100 / 100,
                   snapshot.temperature_c_x100 < 0 ? -(snapshot.temperature_c_x100 % 100) : snapshot.temperature_c_x100 % 100,
                   snapshot.humidity_x100 / 100,
                   snapshot.humidity_x100 < 0 ? -(snapshot.humidity_x100 % 100) : snapshot.humidity_x100 % 100,
                   snapshot.battery_mv,
                   snapshot.heart_rate_bpm,
                   snapshot.spo2_pct,
                   snapshot.vitals_assisted,
                   snapshot.acc_x_mg,
                   snapshot.acc_y_mg,
                   snapshot.acc_z_mg);
    }
    else
    {
        rt_kprintf("HSHARE ui snapshot not ready\n");
    }

    return 0;
}
MSH_CMD_EXPORT_ALIAS(health_shared_cmd, health_shared, show health shared/raw ui snapshot);


/*****************************************************************************
 * Legacy API Compatibility
 *****************************************************************************/

/* Keep old function names for backward compatibility */
void init_ui(void)
{
    xiaozhi_ui_init();
}

rt_err_t wait_ui_ready(rt_int32_t timeout)
{
    return xiaozhi_ui_wait_ready(timeout);
}

void clean_info(void)
{
    xiaozhi_ui_clear_info();
}

void xiaozhi_ui_chat_status(char *string)
{
    xiaozhi_ui_set_status(string);
}

void xiaozhi_ui_chat_output(char *string)
{
    xiaozhi_ui_set_output(string);
}

void xiaozhi_ui_update_emoji(char *string)
{
    xiaozhi_ui_set_emoji(string);
}

void xiaozhi_ui_update_adc(char *string)
{
    xiaozhi_ui_set_adc(string);
}
