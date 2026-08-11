#include "ble_hid_remote.h"
#include "board_config.h"

#include "nrf_sdh.h"
#include "nrf_sdh_ble.h"
#include "nrf_sdh_soc.h"
#include "nrf_ble_gatt.h"
#include "nrf_ble_qwr.h"
#include "ble_advdata.h"
#include "ble_advertising.h"
#include "ble_bas.h"
#include "ble_dis.h"
#include "ble_hids.h"
#include "ble_conn_params.h"
#include "peer_manager.h"
#include "peer_manager_handler.h"
#include "app_timer.h"
#include "nrf_power.h"
#include "nrf_delay.h"
#include "nrf_log.h"

#define APP_BLE_CONN_CFG_TAG            1
#define APP_BLE_OBSERVER_PRIO           3

// Connection Parameters
#define MIN_CONN_INTERVAL               MSEC_TO_UNITS(30, UNIT_1_25_MS)
#define MAX_CONN_INTERVAL               MSEC_TO_UNITS(60, UNIT_1_25_MS)
#define SLAVE_LATENCY                   6
#define CONN_SUP_TIMEOUT                MSEC_TO_UNITS(3000, UNIT_10_MS)

// Advertising Parameters
#define APP_ADV_FAST_INTERVAL           160  // 100 ms (160 * 0.625 ms)
#define APP_ADV_SLOW_INTERVAL           400  // 250 ms (400 * 0.625 ms)
#define APP_ADV_FAST_TIMEOUT            1000 // 10 seconds (in 10ms units)

// Peer Manager Security Requirements
#define SEC_PARAM_BOND                  1
#define SEC_PARAM_MITM                  0
#define SEC_PARAM_LESC                  0
#define SEC_PARAM_KEYPRESS              0
#define SEC_PARAM_IO_CAPABILITIES       BLE_GAP_IO_CAPS_NONE
#define SEC_PARAM_OOB                   0
#define SEC_PARAM_MIN_KEY_SIZE          7
#define SEC_PARAM_MAX_KEY_SIZE          16

// Service handles & structures
NRF_BLE_GATT_DEF(m_gatt);
NRF_BLE_QWR_DEF(m_qwr);
BLE_HIDS_DEF(m_hids, NR_OF_EXACT_HANDLES, 1, 1);
BLE_BAS_DEF(m_bas);
BLE_ADVERTISING_DEF(m_advertising);

static uint16_t m_conn_handle = BLE_CONN_HANDLE_INVALID;
static bool     m_is_connected = false;

// Standard 8-byte HID Keyboard Report Descriptor
static uint8_t report_map_data[] = {
    0x05, 0x01, // Usage Page (Generic Desktop Ctrls)
    0x09, 0x06, // Usage (Keyboard)
    0xA1, 0x01, // Collection (Application)
    0x05, 0x07, //   Usage Page (Kbrd/Keypad)
    0x19, 0xE0, //   Usage Minimum (0xE0)
    0x29, 0xE7, //   Usage Maximum (0xE7)
    0x15, 0x00, //   Logical Minimum (0)
    0x25, 0x01, //   Logical Maximum (1)
    0x75, 0x01, //   Report Size (1)
    0x95, 0x08, //   Report Count (8)
    0x81, 0x02, //   Input (Data,Var,Abs,No Wrap,Linear,No Null Position)
    0x95, 0x01, //   Report Count (1)
    0x75, 0x08, //   Report Size (8)
    0x81, 0x01, //   Input (Const,Array,Abs,No Wrap,Linear,No Null Position)
    0x95, 0x05, //   Report Count (5)
    0x75, 0x01, //   Report Size (1)
    0x05, 0x08, //   Usage Page (LEDs)
    0x19, 0x01, //   Usage Minimum (Num Lock)
    0x29, 0x05, //   Usage Maximum (Kana)
    0x91, 0x02, //   Output (Data,Var,Abs,No Wrap,Linear,No Null Position)
    0x95, 0x01, //   Report Count (1)
    0x75, 0x03, //   Report Size (3)
    0x91, 0x01, //   Output (Const,Array,Abs,No Wrap,Linear,No Null Position)
    0x95, 0x06, //   Report Count (6)
    0x75, 0x08, //   Report Size (8)
    0x15, 0x00, //   Logical Minimum (0)
    0x25, 0x65, //   Logical Maximum (101)
    0x05, 0x07, //   Usage Page (Kbrd/Keypad)
    0x19, 0x00, //   Usage Minimum (0)
    0x29, 0x65, //   Usage Maximum (101)
    0x81, 0x00, //   Input (Data,Array,Abs,No Wrap,Linear,No Null Position)
    0xC0        // End Collection
};

static void ble_evt_handler(ble_evt_t const * p_ble_evt, void * p_context)
{
    ret_code_t err_code;

    switch (p_ble_evt->header.evt_id) {
        case BLE_GAP_EVT_CONNECTED:
            NRF_LOG_INFO("BLE Connected");
            m_conn_handle = p_ble_evt->evt.gap_evt.conn_handle;
            m_is_connected = true;
            err_code = nrf_ble_qwr_conn_handle_assign(&m_qwr, m_conn_handle);
            APP_ERROR_CHECK(err_code);
            break;

        case BLE_GAP_EVT_DISCONNECTED:
            NRF_LOG_INFO("BLE Disconnected");
            m_conn_handle = BLE_CONN_HANDLE_INVALID;
            m_is_connected = false;
            break;

        case BLE_GAP_EVT_PHY_UPDATE_REQUEST: {
            ble_gap_phys_t const phys = {
                .tx_phys = BLE_GAP_PHY_AUTO,
                .rx_phys = BLE_GAP_PHY_AUTO,
            };
            err_code = sd_ble_gap_phy_update(p_ble_evt->evt.gap_evt.conn_handle, &phys);
            APP_ERROR_CHECK(err_code);
        } break;

        default:
            break;
    }
}

NRF_SDH_BLE_OBSERVER(m_ble_observer, APP_BLE_OBSERVER_PRIO, ble_evt_handler, NULL);

static void services_init(void)
{
    ret_code_t           err_code;
    ble_dis_init_t       dis_init;
    ble_bas_init_t       bas_init;
    ble_hids_init_t      hids_init;
    ble_hids_inp_rep_init_t input_report;

    // 1. Device Information Service (DIS)
    memset(&dis_init, 0, sizeof(dis_init));
    ble_srv_ascii_to_utf8(&dis_init.manufact_name_str, MANUFACTURER_NAME);
    ble_srv_ascii_to_utf8(&dis_init.model_num_str, MODEL_NUMBER);
    dis_init.dis_char_rd_sec = SEC_JUST_WORKS;
    err_code = ble_dis_init(&dis_init);
    APP_ERROR_CHECK(err_code);

    // 2. Battery Service (BAS)
    memset(&bas_init, 0, sizeof(bas_init));
    bas_init.evt_handler          = NULL;
    bas_init.support_notification = true;
    bas_init.p_report_ref         = NULL;
    bas_init.initial_batt_level   = 100;
    bas_init.bl_rd_sec            = SEC_JUST_WORKS;
    bas_init.bl_cccd_wr_sec       = SEC_JUST_WORKS;
    bas_init.bl_report_rd_sec     = SEC_JUST_WORKS;
    err_code = ble_bas_init(&m_bas, &bas_init);
    APP_ERROR_CHECK(err_code);

    // 3. HID Service (HIDS)
    memset(&hids_init, 0, sizeof(hids_init));
    memset(&input_report, 0, sizeof(input_report));

    input_report.max_len = 8;
    input_report.rep_ref.report_id = 0;
    input_report.rep_ref.report_type = BLE_HIDS_REP_TYPE_INPUT;
    input_report.sec.cccd_wr = SEC_JUST_WORKS;
    input_report.sec.wr      = SEC_JUST_WORKS;
    input_report.sec.rd      = SEC_JUST_WORKS;

    hids_init.evt_handler                    = NULL;
    hids_init.error_handler                  = NULL;
    hids_init.is_kb                          = true;
    hids_init.is_mouse                       = false;
    hids_init.inp_rep_count                  = 1;
    hids_init.p_inp_rep_array                = &input_report;
    hids_init.outp_rep_count                 = 0;
    hids_init.p_outp_rep_array               = NULL;
    hids_init.feature_rep_count              = 0;
    hids_init.p_feature_rep_array            = NULL;
    hids_init.rep_map_data.p_rep_map         = report_map_data;
    hids_init.rep_map_data.data_len          = sizeof(report_map_data);
    hids_init.hid_information.bcd_hid        = 0x0111;
    hids_init.hid_information.b_country_code = 0;
    hids_init.hid_information.flags          = HID_INFO_FLAG_REMOTE_WAKE_MSK | HID_INFO_FLAG_NORMALLY_CONNECTABLE_MSK;
    hids_init.security_mode.protocol_mode_rd_sec = SEC_JUST_WORKS;
    hids_init.security_mode.ctrl_point_wr_sec     = SEC_JUST_WORKS;

    err_code = ble_hids_init(&m_hids, &hids_init);
    APP_ERROR_CHECK(err_code);
}

static void advertising_init(void)
{
    ret_code_t             err_code;
    ble_advertising_init_t init;

    memset(&init, 0, sizeof(init));
    init.advdata.name_type               = BLE_ADVDATA_FULL_NAME;
    init.advdata.include_appearance      = true;
    init.advdata.flags                   = BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE;
    init.advdata.uuids_complete.uuid_cnt = 2;

    static ble_uuid_t adv_uuids[] = {
        {BLE_UUID_HUMAN_INTERFACE_DEVICE_SERVICE, BLE_UUID_TYPE_BLE},
        {BLE_UUID_BATTERY_SERVICE,                BLE_UUID_TYPE_BLE}
    };
    init.advdata.uuids_complete.p_uuids = adv_uuids;

    init.config.ble_adv_fast_enabled  = true;
    init.config.ble_adv_fast_interval = APP_ADV_FAST_INTERVAL;
    init.config.ble_adv_fast_timeout  = APP_ADV_FAST_TIMEOUT;
    init.config.ble_adv_slow_enabled  = true;
    init.config.ble_adv_slow_interval = APP_ADV_SLOW_INTERVAL;
    init.config.ble_adv_slow_timeout  = 0; // Infinite

    init.evt_handler = NULL;
    err_code = ble_advertising_init(&m_advertising, &init);
    APP_ERROR_CHECK(err_code);

    ble_advertising_conn_cfg_tag_set(&m_advertising, APP_BLE_CONN_CFG_TAG);
}

void ble_hid_remote_init(void)
{
    ret_code_t err_code;

    // Enable SoftDevice BLE Stack
    err_code = nrf_sdh_enable_request();
    APP_ERROR_CHECK(err_code);

    uint32_t ram_start = 0;
    err_code = nrf_sdh_ble_default_cfg_set(APP_BLE_CONN_CFG_TAG, &ram_start);
    APP_ERROR_CHECK(err_code);

    err_code = nrf_sdh_ble_enable(&ram_start);
    APP_ERROR_CHECK(err_code);

    // Enable nRF52840 Internal DC/DC Converter Mode (cuts active radio power by ~40%)
    sd_power_dcdc_mode_set(NRF_POWER_DCDC_ENABLE);

    // GAP setup
    ble_gap_conn_params_t   gap_conn_params;
    ble_gap_conn_sec_mode_t sec_mode;
    BLE_GAP_CONN_SEC_MODE_SET_OPEN(&sec_mode);

    err_code = sd_ble_gap_device_name_set(&sec_mode, (const uint8_t *)DEVICE_NAME, strlen(DEVICE_NAME));
    APP_ERROR_CHECK(err_code);

    err_code = sd_ble_gap_appearance_set(BLE_APPEARANCE_HID_KEYBOARD);
    APP_ERROR_CHECK(err_code);

    memset(&gap_conn_params, 0, sizeof(gap_conn_params));
    gap_conn_params.min_conn_interval = MIN_CONN_INTERVAL;
    gap_conn_params.max_conn_interval = MAX_CONN_INTERVAL;
    gap_conn_params.slave_latency     = SLAVE_LATENCY;
    gap_conn_params.conn_sup_timeout  = CONN_SUP_TIMEOUT;

    err_code = sd_ble_gap_ppcp_set(&gap_conn_params);
    APP_ERROR_CHECK(err_code);

    // Initialize GATT
    err_code = nrf_ble_gatt_init(&m_gatt, NULL);
    APP_ERROR_CHECK(err_code);

    // Initialize services & advertising
    services_init();
    advertising_init();
}

void ble_hid_remote_advertising_start(void)
{
    ret_code_t err_code = ble_advertising_start(&m_advertising, BLE_ADV_MODE_FAST);
    APP_ERROR_CHECK(err_code);
}

bool ble_hid_remote_is_connected(void)
{
    return m_is_connected;
}

uint32_t ble_hid_remote_send_key(uint8_t keycode)
{
    if (!m_is_connected || m_conn_handle == BLE_CONN_HANDLE_INVALID) {
        return NRF_ERROR_INVALID_STATE;
    }

    uint8_t report[8] = {0, 0, keycode, 0, 0, 0, 0, 0};
    return ble_hids_inp_rep_send(&m_hids, 0, report, sizeof(report), m_conn_handle);
}

uint32_t ble_hid_remote_send_release(void)
{
    if (!m_is_connected || m_conn_handle == BLE_CONN_HANDLE_INVALID) {
        return NRF_ERROR_INVALID_STATE;
    }

    uint8_t report[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    return ble_hids_inp_rep_send(&m_hids, 0, report, sizeof(report), m_conn_handle);
}

void ble_hid_remote_update_battery(uint8_t soc_percent)
{
    if (m_conn_handle != BLE_CONN_HANDLE_INVALID) {
        ble_bas_battery_level_update(&m_bas, soc_percent, m_conn_handle);
    }
}
