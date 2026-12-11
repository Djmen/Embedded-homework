#include "ldr.h"

#include <stddef.h>
#include <esp_adc/adc_cali.h>
#include <esp_adc/adc_cali_scheme.h>
#include <esp_adc/adc_oneshot.h>
#include <esp_log.h>

#include "app_config.h"

static const char *TAG = "ldr";

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t         s_cali;   // NULL, якщо калібрування немає

// Калібрування за коефіцієнтами з eFuse: на ESP32-S3 це curve fitting
static adc_cali_handle_t create_calibration(void)
{
    adc_cali_handle_t handle = NULL;
    esp_err_t err = ESP_ERR_NOT_SUPPORTED;

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    const adc_cali_curve_fitting_config_t cfg = {
        .unit_id  = LDR_ADC_UNIT,
        .chan     = LDR_ADC_CHANNEL,
        .atten    = LDR_ADC_ATTEN,
        .bitwidth = LDR_ADC_BITWIDTH,
    };
    err = adc_cali_create_scheme_curve_fitting(&cfg, &handle);
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    const adc_cali_line_fitting_config_t cfg = {
        .unit_id  = LDR_ADC_UNIT,
        .atten    = LDR_ADC_ATTEN,
        .bitwidth = LDR_ADC_BITWIDTH,
    };
    err = adc_cali_create_scheme_line_fitting(&cfg, &handle);
#endif

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "калібрування АЦП недоступне (%s), напруга рахується наближено", esp_err_to_name(err));
        return NULL;
    }
    return handle;
}

esp_err_t ldr_init(void)
{
    const adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = LDR_ADC_UNIT,
    };
    esp_err_t err = adc_oneshot_new_unit(&unit_cfg, &s_adc);
    if (err != ESP_OK) {
        return err;
    }

    const adc_oneshot_chan_cfg_t chan_cfg = {
        .atten    = LDR_ADC_ATTEN,
        .bitwidth = LDR_ADC_BITWIDTH,
    };
    err = adc_oneshot_config_channel(s_adc, LDR_ADC_CHANNEL, &chan_cfg);
    if (err != ESP_OK) {
        return err;
    }

    s_cali = create_calibration();
    return ESP_OK;
}

esp_err_t ldr_read_mv(int *out_mv)
{
    if (s_cali != NULL) {
        return adc_oneshot_get_calibrated_result(s_adc, s_cali, LDR_ADC_CHANNEL, out_mv);
    }

    int raw;
    esp_err_t err = adc_oneshot_read(s_adc, LDR_ADC_CHANNEL, &raw);
    if (err == ESP_OK) {
        *out_mv = raw * LDR_FULL_SCALE_MV / ((1 << LDR_ADC_BITWIDTH) - 1);
    }
    return err;
}
