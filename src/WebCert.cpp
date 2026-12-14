#include "WebCert.h"
#include "DebugLog.h"

#include <LittleFS.h>
#include <esp_system.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/ecp.h>
#include <mbedtls/entropy.h>
#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>
#include <new>
#include <string.h>

namespace {
struct CertificateFileHeader {
  uint16_t certLength;
  uint16_t keyLength;
};
}  // namespace

void WebCertBundle::reset() {
  delete[] certPem;
  certPem = nullptr;
  certLen = 0;
  delete[] keyPem;
  keyPem = nullptr;
  keyLen = 0;
}

bool WebCertBundle::loadFrom(const char *path) {
  if (!LittleFS.exists(path)) return false;
  File file = LittleFS.open(path, "r");
  if (!file) {
    debugLog("HTTPS", "Zertifikatdatei %s konnte nicht geoeffnet werden.", path);
    return false;
  }

  CertificateFileHeader header{};
  if (file.read(reinterpret_cast<uint8_t *>(&header), sizeof(header)) != sizeof(header) ||
      header.certLength < 2 || header.keyLength < 2 ||
      header.certLength > 4096 || header.keyLength > 4096 ||
      file.size() != sizeof(header) + header.certLength + header.keyLength) {
    file.close();
    debugLog("HTTPS", "Zertifikatdatei %s ist ungueltig.", path);
    return false;
  }

  uint8_t *certData = new (std::nothrow) uint8_t[header.certLength];
  uint8_t *keyData = new (std::nothrow) uint8_t[header.keyLength];
  if (!certData || !keyData) {
    delete[] certData;
    delete[] keyData;
    file.close();
    return false;
  }
  bool readOk = file.read(certData, header.certLength) == header.certLength &&
      file.read(keyData, header.keyLength) == header.keyLength;
  file.close();
  if (!readOk || certData[header.certLength - 1] != '\0' || keyData[header.keyLength - 1] != '\0') {
    delete[] certData;
    delete[] keyData;
    debugLog("HTTPS", "Zertifikatdatei %s konnte nicht vollstaendig gelesen werden.", path);
    return false;
  }

  reset();
  certPem = certData;
  certLen = header.certLength;
  keyPem = keyData;
  keyLen = header.keyLength;
  return true;
}

bool WebCertBundle::saveToDisk() const {
  const char *targetPath = "/https.pem";
  const char *tempPath = "/https.pem.tmp";
  const char *backupPath = "/https.pem.bak";
  if (LittleFS.exists(tempPath)) LittleFS.remove(tempPath);
  File file = LittleFS.open(tempPath, "w");
  if (!file) return false;

  CertificateFileHeader header{static_cast<uint16_t>(certLen), static_cast<uint16_t>(keyLen)};
  bool writeOk = certPem && keyPem && certLen > 1 && keyLen > 1 &&
      file.write(reinterpret_cast<const uint8_t *>(&header), sizeof(header)) == sizeof(header) &&
      file.write(certPem, certLen) == certLen &&
      file.write(keyPem, keyLen) == keyLen;
  file.flush();
  file.close();
  if (!writeOk) {
    LittleFS.remove(tempPath);
    return false;
  }

  bool hadPrevious = LittleFS.exists(targetPath);
  if (hadPrevious) {
    if (LittleFS.exists(backupPath)) LittleFS.remove(backupPath);
    if (!LittleFS.rename(targetPath, backupPath)) {
      LittleFS.remove(tempPath);
      return false;
    }
  }
  if (LittleFS.rename(tempPath, targetPath)) {
    if (LittleFS.exists(backupPath)) LittleFS.remove(backupPath);
    return true;
  }
  if (hadPrevious) LittleFS.rename(backupPath, targetPath);
  LittleFS.remove(tempPath);
  return false;
}

bool WebCertBundle::generateEcdsa(const String &hostname) {
  mbedtls_entropy_context entropy;
  mbedtls_ctr_drbg_context ctrDrbg;
  mbedtls_pk_context key;
  mbedtls_x509write_cert crt;

  mbedtls_entropy_init(&entropy);
  mbedtls_ctr_drbg_init(&ctrDrbg);
  mbedtls_pk_init(&key);
  mbedtls_x509write_crt_init(&crt);

  bool ok = false;
  uint8_t *certBuf = new (std::nothrow) uint8_t[2048];
  uint8_t *keyBuf = new (std::nothrow) uint8_t[1024];

  if (certBuf && keyBuf &&
      mbedtls_ctr_drbg_seed(&ctrDrbg, mbedtls_entropy_func, &entropy, nullptr, 0) == 0 &&
      mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) == 0 &&
      mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key),
                          mbedtls_ctr_drbg_random, &ctrDrbg) == 0) {
    String dn = "CN=" + hostname + ",O=esp32-contact-monitor,C=DE";
    mbedtls_mpi serial;
    mbedtls_mpi_init(&serial);
    uint8_t serialBytes[8];
    for (size_t i = 0; i < sizeof(serialBytes); ++i) {
      serialBytes[i] = static_cast<uint8_t>(esp_random() & 0xFF);
    }
    serialBytes[0] &= 0x7F;
    if (serialBytes[0] == 0) serialBytes[0] = 1;

    mbedtls_x509write_crt_set_subject_key(&crt, &key);
    mbedtls_x509write_crt_set_issuer_key(&crt, &key);
    mbedtls_x509write_crt_set_version(&crt, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&crt, MBEDTLS_MD_SHA256);

    if (mbedtls_mpi_read_binary(&serial, serialBytes, sizeof(serialBytes)) == 0 &&
        mbedtls_x509write_crt_set_serial(&crt, &serial) == 0 &&
        mbedtls_x509write_crt_set_subject_name(&crt, dn.c_str()) == 0 &&
        mbedtls_x509write_crt_set_issuer_name(&crt, dn.c_str()) == 0 &&
        mbedtls_x509write_crt_set_validity(&crt, "20250101000000", "20350101000000") == 0 &&
        mbedtls_x509write_crt_set_basic_constraints(&crt, 0, -1) == 0 &&
        mbedtls_x509write_crt_pem(&crt, certBuf, 2048, mbedtls_ctr_drbg_random, &ctrDrbg) == 0 &&
        mbedtls_pk_write_key_pem(&key, keyBuf, 1024) == 0) {
      size_t newCertLen = strlen(reinterpret_cast<const char *>(certBuf)) + 1;
      size_t newKeyLen = strlen(reinterpret_cast<const char *>(keyBuf)) + 1;
      uint8_t *newCert = new (std::nothrow) uint8_t[newCertLen];
      uint8_t *newKey = new (std::nothrow) uint8_t[newKeyLen];
      if (newCert && newKey) {
        memcpy(newCert, certBuf, newCertLen);
        memcpy(newKey, keyBuf, newKeyLen);
        reset();
        certPem = newCert;
        certLen = newCertLen;
        keyPem = newKey;
        keyLen = newKeyLen;
        ok = true;
      } else {
        delete[] newCert;
        delete[] newKey;
      }
    }
    mbedtls_mpi_free(&serial);
  }

  delete[] certBuf;
  delete[] keyBuf;
  mbedtls_x509write_crt_free(&crt);
  mbedtls_pk_free(&key);
  mbedtls_ctr_drbg_free(&ctrDrbg);
  mbedtls_entropy_free(&entropy);
  return ok;
}

bool WebCertBundle::ensureLoadedOrCreate(const String &hostname) {
  bool loaded = loadFrom("/https.pem");
  if (!loaded) {
    loaded = loadFrom("/https.pem.bak");
    if (loaded) debugLog("HTTPS", "Zertifikat aus Sicherung geladen.");
  }
  if (loaded) {
    Serial.println("HTTPS: Gespeichertes ECDSA-Zertifikat geladen.");
    return true;
  }
  Serial.println("HTTPS: Erzeuge selbstsigniertes ECDSA-Zertifikat...");
  if (!generateEcdsa(hostname)) {
    Serial.println("HTTPS-Zertifikat fehlgeschlagen.");
    reset();
    return false;
  }
  if (!saveToDisk()) {
    Serial.println("HTTPS: Zertifikat kann nicht gespeichert werden; Browserwarnungen bleiben nach Neustarts moeglich.");
  } else {
    debugLog("HTTPS", "Neues ECDSA-Zertifikat gespeichert.");
  }
  return true;
}
