#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>

#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"

#include "cJSON.h"

#include "firebase_config.h"
#include "firebase_auth.h"

static const char *TAG = "FIREBASE_AUTH";

#define AUTH_RESPONSE_SIZE 3072
#define ID_TOKEN_SIZE      2048

typedef struct {
    char data[AUTH_RESPONSE_SIZE];
    size_t length;
    bool overflow;
} http_response_t;

static char id_token[ID_TOKEN_SIZE] = {0};
static bool authenticated = false;

/* Collect HTTPS response data */
static esp_err_t http_event_handler(
    esp_http_client_event_t *event)
{
    http_response_t *response =
        (http_response_t *)event->user_data;

    if (event->event_id == HTTP_EVENT_ON_DATA &&
        response != NULL) {

        size_t available =
            AUTH_RESPONSE_SIZE - response->length - 1;

        if ((size_t)event->data_len > available) {
            response->overflow = true;
            return ESP_FAIL;
        }

        memcpy(
            response->data + response->length,
            event->data,
            event->data_len
        );

        response->length += event->data_len;
        response->data[response->length] = '\0';
    }

    return ESP_OK;
}

/* Sign in to Firebase using email and password */
esp_err_t firebase_auth_sign_in(void)
{
    authenticated = false;
    memset(id_token, 0, sizeof(id_token));

    ESP_LOGI(TAG, "Starting Firebase authentication...");

    char url[512];

    snprintf(
        url,
        sizeof(url),
        "https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=%s",
        FIREBASE_API_KEY
    );

    /* Create JSON request */
    cJSON *root = cJSON_CreateObject();

    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }

    cJSON_AddStringToObject(root, "email", FIREBASE_EMAIL);
    cJSON_AddStringToObject(root, "password", FIREBASE_PASSWORD);
    cJSON_AddBoolToObject(root, "returnSecureToken", true);

    char *post_data = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    if (post_data == NULL) {
        return ESP_ERR_NO_MEM;
    }

    http_response_t response = {0};

    /* HTTPS configuration */
    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .event_handler = http_event_handler,
        .user_data = &response,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000,
        .buffer_size = 1024
    };

    esp_http_client_handle_t client =
        esp_http_client_init(&config);

    if (client == NULL) {
        free(post_data);
        return ESP_FAIL;
    }

    esp_http_client_set_header(
        client,
        "Content-Type",
        "application/json"
    );

    esp_http_client_set_post_field(
        client,
        post_data,
        strlen(post_data)
    );

    esp_err_t err = esp_http_client_perform(client);

    int status_code =
        esp_http_client_get_status_code(client);

    esp_http_client_cleanup(client);
    free(post_data);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTPS request failed: %s",
                 esp_err_to_name(err));
        return err;
    }

    if (response.overflow) {
        ESP_LOGE(TAG, "Authentication response too large");
        return ESP_ERR_INVALID_SIZE;
    }

    if (status_code != 200) {
        ESP_LOGE(TAG, "Firebase authentication failed. HTTP: %d",
                 status_code);

        cJSON *error_json = cJSON_Parse(response.data);

        if (error_json != NULL) {
            cJSON *error = cJSON_GetObjectItemCaseSensitive(
                error_json, "error");

            cJSON *message = cJSON_GetObjectItemCaseSensitive(
                error, "message");

            if (cJSON_IsString(message)) {
                ESP_LOGE(TAG, "Firebase error: %s",
                         message->valuestring);
            }

            cJSON_Delete(error_json);
        }

        return ESP_FAIL;
    }

    /* Parse successful response */
    cJSON *json = cJSON_Parse(response.data);

    if (json == NULL) {
        ESP_LOGE(TAG, "Invalid Firebase JSON response");
        return ESP_FAIL;
    }

    cJSON *token = cJSON_GetObjectItemCaseSensitive(
        json, "idToken");

    if (!cJSON_IsString(token) ||
        token->valuestring == NULL) {

        ESP_LOGE(TAG, "ID token missing in Firebase response");
        cJSON_Delete(json);
        return ESP_FAIL;
    }

    size_t token_length = strlen(token->valuestring);

    if (token_length >= sizeof(id_token)) {
        ESP_LOGE(TAG, "ID token exceeds buffer size");
        cJSON_Delete(json);
        return ESP_ERR_INVALID_SIZE;
    }

    memcpy(id_token, token->valuestring, token_length + 1);

    cJSON_Delete(json);

    authenticated = true;

    ESP_LOGI(TAG, "Firebase authentication successful!");
    ESP_LOGI(TAG, "ID token received successfully.");

    return ESP_OK;
}

const char *firebase_auth_get_id_token(void)
{
    if (!authenticated) {
        return NULL;
    }

    return id_token;
}

bool firebase_auth_is_authenticated(void)
{
    return authenticated;
}