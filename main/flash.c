#include "nvs_flash.h"
#include "nvs.h"
#include <string.h>

void write_string_to_nvs(const char *namespace, const char *key, const char *value) {
    if (strlen(key) > 15) {
        printf("Error: NVS key '%s' exceeds the maximum allowed length of 15 characters.\n", key);
        return;
    }

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    nvs_handle_t handle;
    err = nvs_open(namespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        printf("Error opening NVS handle: %s\n", esp_err_to_name(err));
        return;
    }

    err = nvs_set_str(handle, key, value);
    if (err != ESP_OK) {
        printf("Error writing to NVS: %s\n", esp_err_to_name(err));
    } else {
        printf("Successfully wrote string to NVS: Key=%s, Value=%s\n", key, value);
        nvs_commit(handle);
    }

    nvs_close(handle);
}

char* read_string_from_nvs(const char *namespace, const char *key) {
    esp_err_t err;
    size_t required_size = 0;
    char *value = NULL;


    err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    nvs_handle_t handle;
    err = nvs_open(namespace, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        printf("Error opening NVS handle: %s\n", esp_err_to_name(err));
        return NULL;
    }

    err = nvs_get_str(handle, key, NULL, &required_size);
    if (err != ESP_OK) {
        printf("Error getting string size from NVS: %s\n", esp_err_to_name(err));
        nvs_close(handle);
        return NULL;
    }

    value = malloc(required_size);
    if (value == NULL) {
        printf("Failed to allocate memory for string.\n");
        nvs_close(handle);
        return NULL;
    }

    err = nvs_get_str(handle, key, value, &required_size);
    if (err != ESP_OK) {
        printf("Error reading string from NVS: %s\n", esp_err_to_name(err));
        free(value);
        value = NULL;
    }

    nvs_close(handle);
    return value;
}