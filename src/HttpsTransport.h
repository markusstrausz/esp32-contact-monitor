#pragma once

#include <WiFiClientSecure.h>
#include <mbedtls/ssl.h>

namespace HttpsTransport {
bool begin();
bool lock();
void unlock();
void setCaBundle(WiFiClientSecure &client);
bool attachCaBundle(mbedtls_ssl_config *conf);
}
