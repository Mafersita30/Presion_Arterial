#include <stdio.h>
#include <string.h>
#include "esp_err.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include "wifi_nvs.h"

static const char *TAG = "WIFI_NVS";
#define WIFI_NAMESPACE "wifi"

/*
esp_err_t wifi_nvs_init(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    return ret;
}*/

esp_err_t wifi_nvs_save(const wifi_cfg_t *cfg) {
    nvs_handle_t handle;
    esp_err_t err = nvs_open(WIFI_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;

    err = nvs_set_blob(handle, "wifi_cfg", cfg, sizeof(wifi_cfg_t));
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Credenciales WiFi guardadas en NVS -> SSID: %s", cfg->ssid);
    }
    return err;
}

esp_err_t wifi_nvs_load(wifi_cfg_t *cfg) {
    nvs_handle_t handle;
    esp_err_t err = nvs_open(WIFI_NAMESPACE, NVS_READONLY, &handle);
    if (err != ESP_OK) return err;

    size_t size = sizeof(wifi_cfg_t);
    err = nvs_get_blob(handle, "wifi_cfg", cfg, &size);
    nvs_close(handle);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Credenciales cargadas de NVS -> SSID: %s", cfg->ssid);
    }
    return err;
}
