#pragma once

#include <stdio.h>
#include <string.h>
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

typedef struct {
    char ssid[32];
    char pass[64];
} wifi_cfg_t;

// Inicializa NVS
//esp_err_t wifi_nvs_init(void);

// Guarda credenciales
esp_err_t wifi_nvs_save(const wifi_cfg_t *cfg);

// Carga credenciales
esp_err_t wifi_nvs_load(wifi_cfg_t *cfg);
