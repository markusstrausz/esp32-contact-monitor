#pragma once

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

/** Holds and persists the server's self-signed ECDSA P-256 certificate and private key in LittleFS. */
struct WebCertBundle {
  uint8_t *certPem = nullptr;
  size_t certLen = 0;
  uint8_t *keyPem = nullptr;
  size_t keyLen = 0;

  void reset();
  bool ensureLoadedOrCreate(const String &hostname);

 private:
  bool loadFrom(const char *path);
  bool saveToDisk() const;
  bool generateEcdsa(const String &hostname);
};
