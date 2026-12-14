#pragma once

#include <mbedtls/sha1.h>

inline int esp_sha(int, const unsigned char *input, size_t length, unsigned char *output) {
  return mbedtls_sha1_ret(input, length, output);
}
