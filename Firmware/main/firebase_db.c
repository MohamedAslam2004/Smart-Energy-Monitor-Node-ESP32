
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"

#include "cJSON.h"

#include "firebase_db.h"
#include "firebase_auth.h"
#include "firebase_config.h"

static const char *TAG = "FIREBASE_DB";

#define FIREBASE_LIVE_PATH "/energy_monitor/live.json"

/* Perform one Firebase database PUT request */
static esp_err_t firebase_db_send(
    const char *url,
    const char *json_data,
    const char *token,
    int *http_status
)
{
    if (url == NULL || json_data == NULL ||
        token == NULL || http_status == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    *http_status = 0;

    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_PUT,
        .timeout_ms = 10000,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);

    if (client == NULL) {
        return ESP_FAIL;
    }

    char authorization[1200];

    int auth_length = snprintf(
        authorization,
        sizeof(authorization),
        "Bearer %s",
        token
    );

    esp_err_t err = ESP_OK;

    if (auth_length < 0 || auth_length >= sizeof(authorization)) {
        err = ESP_ERR_INVALID_SIZE;
        goto cleanup;
    }

    err = esp_http_client_set_header(
        client,
        "Authorization",
        authorization
    );

    if (err != ESP_OK) {
        goto cleanup;
    }

    err = esp_http_client_set_header(
        client,
        "Content-Type",
        "application/json"
    );

    if (err != ESP_OK) {
        goto cleanup;
    }

    err = esp_http_client_set_post_field(
        client,
        json_data,
        strlen(json_data)
    );

    if (err != ESP_OK) {
        goto cleanup;
    }

    err = esp_http_client_perform(client);

    if (err == ESP_OK) {
        *http_status = esp_http_client_get_status_code(client);
    }

cleanup:
    esp_http_client_cleanup(client);

    return err;
}

esp_err_t firebase_db_init(void)
{
    ESP_LOGI(TAG, "Firebase database module initialized");
    return ESP_OK;
}

esp_err_t firebase_db_write_live(const firebase_live_data_t *data)
{
    if (data == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!firebase_auth_is_authenticated()) {
        ESP_LOGW(TAG, "Firebase authentication unavailable");
        return ESP_ERR_INVALID_STATE;
    }

    /* Build JSON payload */
    cJSON *root = cJSON_CreateObject();

    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }

    cJSON_AddNumberToObject(root, "voltage", data->voltage);
    cJSON_AddNumberToObject(root, "current", data->current);
    cJSON_AddNumberToObject(root, "real_power", data->real_power);
    cJSON_AddNumberToObject(root, "apparent_power", data->apparent_power);
    cJSON_AddNumberToObject(root, "power_factor", data->power_factor);
    cJSON_AddNumberToObject(root, "frequency", data->frequency);
    cJSON_AddNumberToObject(root, "energy_kwh", data->energy_kwh);
    cJSON_AddBoolToObject(root, "load_on", data->load_on);
    cJSON_AddBoolToObject(root, "relay_state", data->relay_state);
    cJSON_AddBoolToObject(root, "overcurrent_trip", data->overcurrent_trip);
    cJSON_AddNumberToObject(root, "trip_current", data->trip_current);
    cJSON_AddNumberToObject(root, "overcurrent_limit", data->overcurrent_limit);
    cJSON_AddNumberToObject(root, "uptime_ms", data->uptime_ms);

    char *json_data = cJSON_PrintUnformatted(root);

    cJSON_Delete(root);

    if (json_data == NULL) {
        return ESP_ERR_NO_MEM;
    }

    /* Build Firebase REST URL */
    char url[256];

    int url_length = snprintf(
        url,
        sizeof(url),
        "%s%s",
        FIREBASE_DATABASE_URL,
        FIREBASE_LIVE_PATH
    );

    if (url_length < 0 || url_length >= sizeof(url)) {
        free(json_data);
        return ESP_ERR_INVALID_SIZE;
    }

    esp_err_t err;
    int http_status = 0;

    /* First database request */
    const char *token = firebase_auth_get_id_token();

    if (token == NULL || token[0] == '\0') {
        free(json_data);
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(TAG, "Uploading live measurements...");

    err = firebase_db_send(
        url,
        json_data,
        token,
        &http_status
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Firebase HTTPS request failed: %s",
                 esp_err_to_name(err));
        free(json_data);
        return err;
    }

    /* Handle expired ID token */
    if (http_status == 401) {
        ESP_LOGW(TAG, "Firebase ID token expired. Refreshing token...");

        err = firebase_auth_refresh();

        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Firebase token refresh failed: %s",
                     esp_err_to_name(err));
            free(json_data);
            return err;
        }

        /* Obtain the refreshed ID token */
        token = firebase_auth_get_id_token();

        if (token == NULL || token[0] == '\0') {
            ESP_LOGE(TAG, "Refreshed ID token unavailable");
            free(json_data);
            return ESP_ERR_INVALID_STATE;
        }

        ESP_LOGI(TAG, "Token refreshed. Retrying database upload...");

        /* Retry the database request once */
        err = firebase_db_send(
            url,
            json_data,
            token,
            &http_status
        );

        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Firebase retry failed: %s",
                     esp_err_to_name(err));
            free(json_data);
            return err;
        }
    }

    free(json_data);

    if (http_status == 200 || http_status == 204) {
        ESP_LOGI(TAG, "Firebase upload successful (HTTP %d)",
                 http_status);
        return ESP_OK;
    }

    ESP_LOGE(TAG, "Firebase HTTP error: %d", http_status);

    return ESP_FAIL;
}
