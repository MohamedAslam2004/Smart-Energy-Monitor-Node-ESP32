
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>

#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_err.h"

#include "cJSON.h"

#include "firebase_config.h"
#include "firebase_auth.h"

static const char *TAG = "FIREBASE_AUTH";

#define AUTH_RESPONSE_SIZE 3072
#define ID_TOKEN_SIZE      2048
#define REFRESH_TOKEN_SIZE 2048

typedef struct {
    char data[AUTH_RESPONSE_SIZE];
    size_t length;
    bool overflow;
} http_response_t;

static char id_token[ID_TOKEN_SIZE] = {0};
static char refresh_token[REFRESH_TOKEN_SIZE] = {0};

static bool authenticated = false;


/*-----------------HTTP RESPONSE HANDLER----------------------*/
static esp_err_t http_event_handler(
    esp_http_client_event_t *event)
{
    http_response_t *response =
        (http_response_t *)event->user_data;

    if (event->event_id == HTTP_EVENT_ON_DATA &&
        response != NULL) {

        if (event->data_len < 0 ||
            response->length >= AUTH_RESPONSE_SIZE) {

            response->overflow = true;
            return ESP_FAIL;
        }

        size_t available =
            AUTH_RESPONSE_SIZE - response->length - 1;

        if ((size_t)event->data_len > available) {
            response->overflow = true;
            return ESP_FAIL;
        }

        memcpy(
            response->data + response->length,
            event->data,
            (size_t)event->data_len
        );

        response->length += (size_t)event->data_len;

        response->data[response->length] = '\0';
    }

    return ESP_OK;
}

/*-----------------------URL ENCODING-----------------------*/
static esp_err_t url_encode(
    const char *source,
    char *destination,
    size_t destination_size)
{
    static const char hex[] = "0123456789ABCDEF";

    if (source == NULL ||
        destination == NULL ||
        destination_size == 0) {

        return ESP_ERR_INVALID_ARG;
    }

    size_t output = 0;

    for (size_t i = 0; source[i] != '\0'; i++) {

        unsigned char c = (unsigned char)source[i];

        bool safe =
            (c >= 'A' && c <= 'Z') ||
            (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' ||
            c == '.' || c == '~';

        size_t needed = safe ? 1 : 3;

        if (output + needed >= destination_size) {
            return ESP_ERR_INVALID_SIZE;
        }

        if (safe) {
            destination[output++] = (char)c;
        } else {
            destination[output++] = '%';
            destination[output++] = hex[c >> 4];
            destination[output++] = hex[c & 0x0F];
        }
    }

    destination[output] = '\0';

    return ESP_OK;
}


/*----------------------FIREBASE SIGN IN-----------------------*/
esp_err_t firebase_auth_sign_in(void)
{
    authenticated = false;

    memset(id_token, 0, sizeof(id_token));
    memset(refresh_token, 0, sizeof(refresh_token));

    ESP_LOGI(TAG, "Starting Firebase authentication...");

    char url[512];

    int url_length = snprintf(
        url,
        sizeof(url),
        "https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=%s",
        FIREBASE_API_KEY
    );

    if (url_length < 0 ||
        (size_t)url_length >= sizeof(url)) {

        return ESP_ERR_INVALID_SIZE;
    }

    cJSON *root = cJSON_CreateObject();

    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }

    if (cJSON_AddStringToObject(
            root, "email", FIREBASE_EMAIL) == NULL ||
        cJSON_AddStringToObject(
            root, "password", FIREBASE_PASSWORD) == NULL ||
        cJSON_AddBoolToObject(
            root, "returnSecureToken", true) == NULL) {

        cJSON_Delete(root);
        return ESP_ERR_NO_MEM;
    }

    char *post_data = cJSON_PrintUnformatted(root);

    cJSON_Delete(root);

    if (post_data == NULL) {
        return ESP_ERR_NO_MEM;
    }

    http_response_t response = {0};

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

    esp_err_t err = esp_http_client_set_header(
        client,
        "Content-Type",
        "application/json"
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set HTTP header");
        esp_http_client_cleanup(client);
        free(post_data);
        return err;
    }

    err = esp_http_client_set_post_field(
        client,
        post_data,
        strlen(post_data)
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set HTTP POST data");
        esp_http_client_cleanup(client);
        free(post_data);
        return err;
    }

    err = esp_http_client_perform(client);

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

            cJSON *error =
                cJSON_GetObjectItemCaseSensitive(
                    error_json, "error"
                );

            cJSON *message =
                cJSON_GetObjectItemCaseSensitive(
                    error, "message"
                );

            if (cJSON_IsString(message)) {
                ESP_LOGE(TAG, "Firebase error: %s",
                         message->valuestring);
            }

            cJSON_Delete(error_json);
        }

        return ESP_FAIL;
    }

    cJSON *json = cJSON_Parse(response.data);

    if (json == NULL) {

        ESP_LOGE(TAG, "Invalid Firebase JSON response");

        return ESP_FAIL;
    }

    cJSON *token =
        cJSON_GetObjectItemCaseSensitive(json, "idToken");

    cJSON *refresh =
        cJSON_GetObjectItemCaseSensitive(json, "refreshToken");

    if (!cJSON_IsString(token) ||
        token->valuestring == NULL ||
        !cJSON_IsString(refresh) ||
        refresh->valuestring == NULL) {

        ESP_LOGE(TAG, "Firebase response missing tokens");

        cJSON_Delete(json);

        return ESP_FAIL;
    }

    size_t token_length = strlen(token->valuestring);
    size_t refresh_length = strlen(refresh->valuestring);

    if (token_length >= sizeof(id_token) ||
        refresh_length >= sizeof(refresh_token)) {

        ESP_LOGE(TAG, "Firebase token exceeds buffer size");

        cJSON_Delete(json);

        return ESP_ERR_INVALID_SIZE;
    }

    memcpy(
        id_token,
        token->valuestring,
        token_length + 1
    );

    memcpy(
        refresh_token,
        refresh->valuestring,
        refresh_length + 1
    );

    cJSON_Delete(json);

    authenticated = true;

    ESP_LOGI(TAG, "Firebase authentication successful");
    ESP_LOGI(TAG, "ID token and refresh token received");

    return ESP_OK;
}


/*---------------------FIREBASE TOKEN REFRESH-----------------------------*/
esp_err_t firebase_auth_refresh(void)
{
    esp_err_t err = ESP_FAIL;

    esp_http_client_handle_t client = NULL;
    cJSON *json = NULL;

    char *encoded_refresh_token = NULL;
    char *post_data = NULL;

    http_response_t response = {0};

    if (refresh_token[0] == '\0') {

        ESP_LOGE(TAG, "No refresh token available");

        authenticated = false;

        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(TAG, "Refreshing Firebase ID token...");

    char url[512];

    int url_length = snprintf(
        url,
        sizeof(url),
        "https://securetoken.googleapis.com/v1/token?key=%s",
        FIREBASE_API_KEY
    );

    if (url_length < 0 ||
        (size_t)url_length >= sizeof(url)) {

        return ESP_ERR_INVALID_SIZE;
    }

    encoded_refresh_token =
        malloc(REFRESH_TOKEN_SIZE * 3);

    if (encoded_refresh_token == NULL) {

        err = ESP_ERR_NO_MEM;

        goto cleanup;
    }

    post_data =
        malloc(REFRESH_TOKEN_SIZE * 3 + 64);

    if (post_data == NULL) {

        err = ESP_ERR_NO_MEM;

        goto cleanup;
    }

    err = url_encode(
        refresh_token,
        encoded_refresh_token,
        REFRESH_TOKEN_SIZE * 3
    );

    if (err != ESP_OK) {

        ESP_LOGE(TAG, "Refresh token encoding failed");

        goto cleanup;
    }

    int body_length = snprintf(
        post_data,
        REFRESH_TOKEN_SIZE * 3 + 64,
        "grant_type=refresh_token&refresh_token=%s",
        encoded_refresh_token
    );

    if (body_length < 0 ||
        (size_t)body_length >= REFRESH_TOKEN_SIZE * 3 + 64) {

        ESP_LOGE(TAG, "Refresh request is too large");

        err = ESP_ERR_INVALID_SIZE;

        goto cleanup;
    }

    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .event_handler = http_event_handler,
        .user_data = &response,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 15000,
        .buffer_size = 1024
    };

    client = esp_http_client_init(&config);

    if (client == NULL) {

        ESP_LOGE(TAG, "HTTP client initialization failed");

        err = ESP_FAIL;

        goto cleanup;
    }

    err = esp_http_client_set_header(
        client,
        "Content-Type",
        "application/x-www-form-urlencoded"
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set refresh HTTP header");
        goto cleanup;
    }

    err = esp_http_client_set_post_field(
        client,
        post_data,
        body_length
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set refresh POST data");
        goto cleanup;
    }

    err = esp_http_client_perform(client);

    if (err != ESP_OK) {

        ESP_LOGE(TAG, "Refresh request failed: %s",
                 esp_err_to_name(err));

        goto cleanup;
    }

    int status_code =
        esp_http_client_get_status_code(client);

    if (response.overflow) {

        ESP_LOGE(TAG, "Refresh response too large");

        err = ESP_ERR_INVALID_SIZE;

        goto cleanup;
    }

    if (status_code != 200) {

        ESP_LOGE(TAG, "Token refresh failed. HTTP: %d",
                 status_code);

        json = cJSON_Parse(response.data);

        if (json != NULL) {

            cJSON *error =
                cJSON_GetObjectItemCaseSensitive(
                    json, "error"
                );

            cJSON *message =
                cJSON_GetObjectItemCaseSensitive(
                    error, "message"
                );

            if (cJSON_IsString(message)) {

                ESP_LOGE(TAG, "Firebase error: %s",
                         message->valuestring);
            }
        }

        err = ESP_FAIL;

        goto cleanup;
    }

    json = cJSON_Parse(response.data);

    if (json == NULL) {

        ESP_LOGE(TAG, "Invalid refresh response JSON");

        err = ESP_FAIL;

        goto cleanup;
    }

    cJSON *new_id_token =
        cJSON_GetObjectItemCaseSensitive(
            json, "id_token"
        );

    cJSON *new_refresh_token =
        cJSON_GetObjectItemCaseSensitive(
            json, "refresh_token"
        );

    if (!cJSON_IsString(new_id_token) ||
        new_id_token->valuestring == NULL ||
        !cJSON_IsString(new_refresh_token) ||
        new_refresh_token->valuestring == NULL) {

        ESP_LOGE(TAG, "Refresh response missing tokens");

        err = ESP_FAIL;

        goto cleanup;
    }

    size_t id_length =
        strlen(new_id_token->valuestring);

    size_t refresh_length =
        strlen(new_refresh_token->valuestring);

    if (id_length >= sizeof(id_token) ||
        refresh_length >= sizeof(refresh_token)) {

        ESP_LOGE(TAG, "Refreshed token exceeds buffer size");

        err = ESP_ERR_INVALID_SIZE;

        goto cleanup;
    }

    memcpy(
        id_token,
        new_id_token->valuestring,
        id_length + 1
    );

    memcpy(
        refresh_token,
        new_refresh_token->valuestring,
        refresh_length + 1
    );

    authenticated = true;

    ESP_LOGI(TAG, "Firebase token refreshed successfully");

    err = ESP_OK;

cleanup:

    if (json != NULL) {
        cJSON_Delete(json);
    }

    if (client != NULL) {
        esp_http_client_cleanup(client);
    }

    free(encoded_refresh_token);
    free(post_data);

    return err;
}


/*--------------------------TOKEN ID FETCHING-----------------------*/
const char *firebase_auth_get_id_token(void)
{
    if (!authenticated) {
        return NULL;
    }

    return id_token;
}


/*-------------------------------AUTHENTICATION------------------------*/
bool firebase_auth_is_authenticated(void)
{
    return authenticated;
}
