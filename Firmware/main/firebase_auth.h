#pragma once

#include "esp_err.h"
#include<stdbool.h>

esp_err_t firebase_auth_sign_in(void);

const char *firebase_auth_get_id_token(void);

bool firebase_auth_is_authenticated(void);