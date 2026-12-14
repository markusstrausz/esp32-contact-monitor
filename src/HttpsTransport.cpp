#include "HttpsTransport.h"
#include <esp_crt_bundle.h>

extern const uint8_t rootca_crt_bundle_start[] asm("_binary_certs_x509_crt_bundle_bin_start");
static SemaphoreHandle_t transportMutex = nullptr;

bool HttpsTransport::begin() {
  if (!transportMutex) transportMutex = xSemaphoreCreateMutex();
  return transportMutex != nullptr;
}

bool HttpsTransport::lock() {
  return transportMutex && xSemaphoreTake(transportMutex, portMAX_DELAY) == pdTRUE;
}

void HttpsTransport::unlock() {
  xSemaphoreGive(transportMutex);
}

void HttpsTransport::setCaBundle(WiFiClientSecure &client) {
  client.setCACertBundle(rootca_crt_bundle_start);
}

bool HttpsTransport::attachCaBundle(mbedtls_ssl_config *conf) {
  arduino_esp_crt_bundle_set(rootca_crt_bundle_start);
  return arduino_esp_crt_bundle_attach(conf) == ESP_OK;
}
