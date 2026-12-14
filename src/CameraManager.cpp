#include "CameraManager.h"
#include "DebugLog.h"
#include "EventLog.h"

#include <Arduino.h>
#include <atomic>
#include <string.h>

#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include <esp_camera.h>
#include <esp_heap_caps.h>
#include <esp_jpg_decode.h>
#include <img_converters.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "human_face_detect_msr01.hpp"
#include "human_face_detect_mnp01.hpp"

// Goouu Tech ESP32-S3-N16R8-CAM (ESP32-S3-EYE kompatible Belegung)
static constexpr int kCamPinPwdn  = -1;
static constexpr int kCamPinReset = -1;
static constexpr int kCamPinXclk  = 15;
static constexpr int kCamPinSiod  = 4;
static constexpr int kCamPinSioc  = 5;
static constexpr int kCamPinD7    = 16;
static constexpr int kCamPinD6    = 17;
static constexpr int kCamPinD5    = 18;
static constexpr int kCamPinD4    = 12;
static constexpr int kCamPinD3    = 10;
static constexpr int kCamPinD2    = 8;
static constexpr int kCamPinD1    = 9;
static constexpr int kCamPinD0    = 11;
static constexpr int kCamPinVsync = 6;
static constexpr int kCamPinHref  = 7;
static constexpr int kCamPinPclk  = 13;

static SemaphoreHandle_t cameraMutex = nullptr;
static std::atomic<bool> cameraReady{false};
static std::atomic<int> cameraRotation{0};
static uint32_t lastCaptureMs = 0;

static uint8_t *allocCameraBuffer(size_t bytes, bool aligned16 = false) {
  uint8_t *buf = nullptr;
  if (psramFound()) {
    buf = static_cast<uint8_t *>(
        aligned16 ? heap_caps_aligned_alloc(16, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
                  : heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  }
  if (!buf) {
    buf = static_cast<uint8_t *>(
        aligned16 ? heap_caps_aligned_alloc(16, bytes, MALLOC_CAP_8BIT)
                  : malloc(bytes));
  }
  return buf;
}

static bool isValidJpegFrame(const camera_fb_t *fb) {
  return fb && fb->buf && fb->len >= 4 && fb->format == PIXFORMAT_JPEG &&
         fb->buf[0] == 0xFF && fb->buf[1] == 0xD8 &&
         fb->buf[fb->len - 2] == 0xFF && fb->buf[fb->len - 1] == 0xD9;
}

static camera_fb_t *grabFreshFrameLocked() {
  uint32_t now = static_cast<uint32_t>(millis());
  if (lastCaptureMs == 0 || static_cast<uint32_t>(now - lastCaptureMs) > 1000) {
    camera_fb_t *stale = esp_camera_fb_get();
    if (stale) esp_camera_fb_return(stale);
  }
  lastCaptureMs = static_cast<uint32_t>(millis());
  camera_fb_t *fb = esp_camera_fb_get();
  if (fb && !isValidJpegFrame(fb)) {
    esp_camera_fb_return(fb);
    fb = esp_camera_fb_get();
    if (fb && !isValidJpegFrame(fb)) {
      esp_camera_fb_return(fb);
      fb = nullptr;
    }
  }
  if (!fb) {
    debugLog("KAMERA", "FEHLER: Framebuffer konnte nicht gelesen werden.");
  }
  return fb;
}

bool CameraManager::isSupported() {
  return true;
}

bool CameraManager::isReady() {
  return cameraReady.load();
}

static int normalizeRotation(int rotation) {
  return (rotation == 90 || rotation == 180 || rotation == 270) ? rotation : 0;
}

static bool setSensorOrientationLocked(sensor_t *sensor, bool vflip, bool hmirror, int rotation) {
  int rot = normalizeRotation(rotation);
  if (!sensor || !sensor->set_vflip || !sensor->set_hmirror) {
    debugLog("KAMERA", "FEHLER: Kameraausrichtung nicht verfuegbar.");
    return false;
  }
  bool effVflip = vflip ^ (rot == 180);
  bool effHmirror = hmirror ^ (rot == 180);
  int oldVflip = sensor->status.vflip;
  int oldHmirror = sensor->status.hmirror;
  if (sensor->set_vflip(sensor, effVflip ? 1 : 0) != 0 ||
      sensor->set_hmirror(sensor, effHmirror ? 1 : 0) != 0) {
    int restoreVflip = sensor->set_vflip(sensor, oldVflip);
    int restoreHmirror = sensor->set_hmirror(sensor, oldHmirror);
    debugLog("KAMERA", "FEHLER: Kameraausrichtung konnte nicht gesetzt werden.");
    if (restoreVflip != 0 || restoreHmirror != 0) {
      cameraReady.store(false);
      debugLog("KAMERA", "FEHLER: Kameraausrichtung konnte nicht wiederhergestellt werden; Neustart erforderlich.");
    }
    return false;
  }
  cameraRotation.store(rot);
  return true;
}

static void flushCameraFramesLocked(int count) {
  for (int i = 0; i < count; ++i) {
    camera_fb_t *stale = esp_camera_fb_get();
    if (stale) esp_camera_fb_return(stale);
  }
  lastCaptureMs = static_cast<uint32_t>(millis());
}

bool CameraManager::applyOrientation(bool vflip, bool hmirror, int rotation) {
  int rot = normalizeRotation(rotation);
  if (!cameraReady.load() || !cameraMutex) {
    debugLog("KAMERA", "FEHLER: Kameraausrichtung nicht anwendbar; Kamera nicht bereit.");
    return false;
  }
  if (xSemaphoreTake(cameraMutex, pdMS_TO_TICKS(3000)) != pdTRUE) {
    debugLog("KAMERA", "FEHLER: Kameraausrichtung nicht anwendbar; Kamera belegt.");
    return false;
  }
  bool applied = cameraReady.load() &&
      setSensorOrientationLocked(esp_camera_sensor_get(), vflip, hmirror, rot);
  if (applied) flushCameraFramesLocked(2);
  xSemaphoreGive(cameraMutex);
  return applied;
}

bool CameraManager::begin(bool vflip, bool hmirror, int rotation) {
  if (!cameraMutex) {
    cameraMutex = xSemaphoreCreateMutex();
    if (!cameraMutex) {
      debugLog("KAMERA", "FEHLER: Kamera-Mutex konnte nicht erstellt werden.");
      return false;
    }
  }

  bool hasPsram = psramFound();
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = kCamPinD0;
  config.pin_d1 = kCamPinD1;
  config.pin_d2 = kCamPinD2;
  config.pin_d3 = kCamPinD3;
  config.pin_d4 = kCamPinD4;
  config.pin_d5 = kCamPinD5;
  config.pin_d6 = kCamPinD6;
  config.pin_d7 = kCamPinD7;
  config.pin_xclk = kCamPinXclk;
  config.pin_pclk = kCamPinPclk;
  config.pin_vsync = kCamPinVsync;
  config.pin_href = kCamPinHref;
  config.pin_sccb_sda = kCamPinSiod;
  config.pin_sccb_scl = kCamPinSioc;
  config.pin_pwdn = kCamPinPwdn;
  config.pin_reset = kCamPinReset;
  config.xclk_freq_hz = 12000000;
  config.pixel_format = PIXFORMAT_JPEG;
  if (hasPsram) {
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  } else {
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 15;
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_DRAM;
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    cameraReady.store(false);
    debugLog("KAMERA", "FEHLER: Kamera-Initialisierung fehlgeschlagen (0x%x).", static_cast<unsigned>(err));
    EventLog::add(EventLog::Error, "Kamera", "Initialisierung fehlgeschlagen (0x%x)", static_cast<unsigned>(err));
    return false;
  }

  sensor_t *sensor = esp_camera_sensor_get();
  if (!setSensorOrientationLocked(sensor, vflip, hmirror, rotation)) {
    esp_camera_deinit();
    EventLog::add(EventLog::Error, "Kamera", "Kameraausrichtung konnte nicht initialisiert werden");
    return false;
  }
  uint16_t pid = sensor ? sensor->id.PID : 0;
  cameraReady.store(true);
  debugLog("KAMERA", "Initialisiert (Sensor PID=0x%04x, PSRAM=%s, Groesse=%s, Drehung=%d).",
           static_cast<unsigned>(pid), hasPsram ? "ja" : "nein", hasPsram ? "SVGA" : "QVGA",
           cameraRotation.load());
  EventLog::add(EventLog::Success, "Kamera", "Kamera bereit (Sensor 0x%04x)", static_cast<unsigned>(pid));
  return true;
}

struct JpgDecodeCtx {
  const uint8_t *src;
  size_t srcLen;
  uint8_t *dst;
  size_t dstCap;
  int dstW;
  int dstH;
  bool overflow;
};

static size_t jpgReadCb(void *arg, size_t index, uint8_t *buf, size_t len) {
  JpgDecodeCtx *ctx = static_cast<JpgDecodeCtx *>(arg);
  if (!ctx || index >= ctx->srcLen) return 0;
  size_t avail = ctx->srcLen - index;
  size_t toRead = (len < avail) ? len : avail;
  if (buf && toRead > 0) {
    memcpy(buf, ctx->src + index, toRead);
  }
  return toRead;
}

static bool jpgWriteCb(void *arg, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *data) {
  JpgDecodeCtx *ctx = static_cast<JpgDecodeCtx *>(arg);
  if (!ctx) return false;
  if (!data) {
    if (w > 0 && h > 0) {
      ctx->dstW = w;
      ctx->dstH = h;
    }
    return true;
  }
  size_t needed = static_cast<size_t>(ctx->dstW) * static_cast<size_t>(ctx->dstH) * 3;
  if (!ctx->dst || needed == 0 || needed > ctx->dstCap ||
      x + w > static_cast<uint16_t>(ctx->dstW) || y + h > static_cast<uint16_t>(ctx->dstH)) {
    ctx->overflow = true;
    return false;
  }
  for (uint16_t row = 0; row < h; ++row) {
    const uint8_t *srcRow = data + static_cast<size_t>(row) * static_cast<size_t>(w) * 3;
    uint8_t *dstRow = ctx->dst + (static_cast<size_t>(y + row) * static_cast<size_t>(ctx->dstW) + x) * 3;
    for (uint16_t col = 0; col < w; ++col) {
      // esp_jpg_decode liefert RGB888; ESP-DL erwartet wie fmt2rgb888() BGR888.
      dstRow[col * 3 + 0] = srcRow[col * 3 + 2];
      dstRow[col * 3 + 1] = srcRow[col * 3 + 1];
      dstRow[col * 3 + 2] = srcRow[col * 3 + 0];
    }
  }
  return true;
}

static void rotateBgr888(const uint8_t *src, int w, int h, int rot, uint8_t *dst, int &outW, int &outH) {
  outW = h;
  outH = w;
  if (rot == 90) {
    for (int y = 0; y < h; ++y) {
      const uint8_t *srcRow = src + static_cast<size_t>(y) * static_cast<size_t>(w) * 3;
      const int nx = h - 1 - y;
      for (int x = 0; x < w; ++x) {
        size_t sOff = static_cast<size_t>(x) * 3;
        size_t dOff = (static_cast<size_t>(x) * static_cast<size_t>(h) + static_cast<size_t>(nx)) * 3;
        dst[dOff + 0] = srcRow[sOff + 0];
        dst[dOff + 1] = srcRow[sOff + 1];
        dst[dOff + 2] = srcRow[sOff + 2];
      }
    }
  } else {
    for (int y = 0; y < h; ++y) {
      const uint8_t *srcRow = src + static_cast<size_t>(y) * static_cast<size_t>(w) * 3;
      const int nx = y;
      for (int x = 0; x < w; ++x) {
        size_t sOff = static_cast<size_t>(x) * 3;
        const int ny = w - 1 - x;
        size_t dOff = (static_cast<size_t>(ny) * static_cast<size_t>(h) + static_cast<size_t>(nx)) * 3;
        dst[dOff + 0] = srcRow[sOff + 0];
        dst[dOff + 1] = srcRow[sOff + 1];
        dst[dOff + 2] = srcRow[sOff + 2];
      }
    }
  }
}

static bool rotateJpegBuffer(const uint8_t *srcJpeg, size_t srcLen, int srcW, int srcH, int rot,
                             uint8_t *&outJpeg, size_t &outLen) {
  outJpeg = nullptr;
  outLen = 0;
  if ((rot != 90 && rot != 270) || !psramFound() || !srcJpeg || srcLen == 0 || srcW <= 0 || srcH <= 0) {
    return false;
  }
  size_t rgbBytes = static_cast<size_t>(srcW) * static_cast<size_t>(srcH) * 3;
  uint8_t *srcRgb = allocCameraBuffer(rgbBytes, true);
  uint8_t *rotRgb = allocCameraBuffer(rgbBytes, true);
  if (!srcRgb || !rotRgb) {
    if (srcRgb) heap_caps_free(srcRgb);
    if (rotRgb) heap_caps_free(rotRgb);
    return false;
  }
  JpgDecodeCtx ctx{srcJpeg, srcLen, srcRgb, rgbBytes, srcW, srcH, false};
  esp_err_t decErr = esp_jpg_decode(srcLen, JPG_SCALE_NONE, jpgReadCb, jpgWriteCb, &ctx);
  bool ok = false;
  if (decErr == ESP_OK && !ctx.overflow && ctx.dstW > 0 && ctx.dstH > 0) {
    int outW = 0, outH = 0;
    rotateBgr888(srcRgb, ctx.dstW, ctx.dstH, rot, rotRgb, outW, outH);
    heap_caps_free(srcRgb);
    srcRgb = nullptr;
    ok = fmt2jpg(rotRgb, static_cast<size_t>(outW) * static_cast<size_t>(outH) * 3,
                 static_cast<uint16_t>(outW), static_cast<uint16_t>(outH),
                 PIXFORMAT_RGB888, 82, &outJpeg, &outLen);
  }
  if (srcRgb) heap_caps_free(srcRgb);
  if (rotRgb) heap_caps_free(rotRgb);
  if (!ok && outJpeg) {
    free(outJpeg);
    outJpeg = nullptr;
    outLen = 0;
  }
  return ok;
}

bool CameraManager::captureJpeg(CameraImage &out) {
  out.reset();
  if (!cameraReady.load() || !cameraMutex) return false;
  if (xSemaphoreTake(cameraMutex, pdMS_TO_TICKS(3000)) != pdTRUE) return false;

  camera_fb_t *fb = grabFreshFrameLocked();
  if (!fb) {
    xSemaphoreGive(cameraMutex);
    return false;
  }

  int srcW = static_cast<int>(fb->width);
  int srcH = static_cast<int>(fb->height);
  int rot = cameraRotation.load();
  size_t rawLen = fb->len;
  uint8_t *copy = nullptr;
  if (fb->buf && rawLen > 0 && fb->format == PIXFORMAT_JPEG) {
    copy = allocCameraBuffer(rawLen);
    if (copy) {
      memcpy(copy, fb->buf, rawLen);
    }
  }
  esp_camera_fb_return(fb);
  xSemaphoreGive(cameraMutex);

  if (!copy) return false;
  if (rot == 90 || rot == 270) {
    uint8_t *rotJpeg = nullptr;
    size_t rotLen = 0;
    if (rotateJpegBuffer(copy, rawLen, srcW, srcH, rot, rotJpeg, rotLen)) {
      free(copy);
      out.data = rotJpeg;
      out.len = rotLen;
      return true;
    }
    free(copy);
    debugLog("KAMERA", "FEHLER: JPEG-Drehung fehlgeschlagen.");
    return false;
  }
  out.data = copy;
  out.len = rawLen;
  return true;
}

int CameraManager::detectFaces(CameraImage *outJpeg) {
  if (outJpeg) outJpeg->reset();
  if (!cameraReady.load() || !cameraMutex) return -1;
  if (xSemaphoreTake(cameraMutex, pdMS_TO_TICKS(1500)) != pdTRUE) return -1;

  camera_fb_t *fb = grabFreshFrameLocked();
  if (!fb) {
    xSemaphoreGive(cameraMutex);
    return -1;
  }

  int srcW = static_cast<int>(fb->width);
  int srcH = static_cast<int>(fb->height);
  int rot = cameraRotation.load();
  size_t jpegLen = fb->len;
  uint8_t *jpegCopy = nullptr;
  if (fb->buf && jpegLen > 0 && fb->format == PIXFORMAT_JPEG) {
    jpegCopy = allocCameraBuffer(jpegLen);
    if (jpegCopy) {
      memcpy(jpegCopy, fb->buf, jpegLen);
    }
  }
  esp_camera_fb_return(fb);
  xSemaphoreGive(cameraMutex);

  if (!jpegCopy || srcW <= 0 || srcH <= 0) {
    if (jpegCopy) free(jpegCopy);
    return -1;
  }

  jpg_scale_t scale = (srcW >= 640) ? JPG_SCALE_2X : JPG_SCALE_NONE;
  int div = (scale == JPG_SCALE_2X) ? 2 : 1;
  int expectedW = srcW / div;
  int expectedH = srcH / div;
  size_t rgbBytes = static_cast<size_t>(expectedW) * static_cast<size_t>(expectedH) * 3;

  static uint8_t *rgbBuf = nullptr;
  static size_t rgbBufCap = 0;
  if (rgbBytes > rgbBufCap) {
    uint8_t *grown = allocCameraBuffer(rgbBytes, true);
    if (!grown) {
      free(jpegCopy);
      return -1;
    }
    if (rgbBuf) heap_caps_free(rgbBuf);
    rgbBuf = grown;
    rgbBufCap = rgbBytes;
  }

  JpgDecodeCtx ctx{jpegCopy, jpegLen, rgbBuf, rgbBufCap, expectedW, expectedH, false};
  esp_err_t decErr = esp_jpg_decode(jpegLen, scale, jpgReadCb, jpgWriteCb, &ctx);
  if (decErr != ESP_OK || ctx.overflow || ctx.dstW <= 0 || ctx.dstH <= 0) {
    free(jpegCopy);
    return -1;
  }

  static bool firstRunLogged = false;
  uint8_t *detBuf = rgbBuf;
  int detW = ctx.dstW;
  int detH = ctx.dstH;
  if (rot == 90 || rot == 270) {
    static uint8_t *rotDetBuf = nullptr;
    static size_t rotDetCap = 0;
    size_t rotDetBytes = static_cast<size_t>(ctx.dstW) * static_cast<size_t>(ctx.dstH) * 3;
    if (rotDetBytes > rotDetCap) {
      uint8_t *grown = allocCameraBuffer(rotDetBytes, true);
      if (grown) {
        if (rotDetBuf) heap_caps_free(rotDetBuf);
        rotDetBuf = grown;
        rotDetCap = rotDetBytes;
      }
    }
    if (rotDetBuf && rotDetCap >= rotDetBytes) {
      rotateBgr888(rgbBuf, ctx.dstW, ctx.dstH, rot, rotDetBuf, detW, detH);
      detBuf = rotDetBuf;
    } else {
      free(jpegCopy);
      debugLog("KAMERA", "FEHLER: Nicht genug Speicher fuer die gedrehte Personenerkennung.");
      return -1;
    }
  }

  uint32_t t0 = static_cast<uint32_t>(millis());
  static HumanFaceDetectMSR01 s1(0.1F, 0.5F, 10, 0.2F);
  static HumanFaceDetectMNP01 s2(0.35F, 0.3F, 5);
  std::list<dl::detect::result_t> &candidates = s1.infer(detBuf, {detH, detW, 3});
  std::list<dl::detect::result_t> &results = s2.infer(detBuf, {detH, detW, 3}, candidates);
  int count = static_cast<int>(results.size());
  if (!firstRunLogged) {
    firstRunLogged = true;
    debugLog("KAMERA", "Erkennung initialisiert (%dx%d, %lu ms, freier Heap=%lu Bytes).",
             detW, detH, static_cast<unsigned long>(millis() - t0),
             static_cast<unsigned long>(ESP.getFreeHeap()));
  }

  if (count > 0 && outJpeg) {
    if (rot == 90 || rot == 270) {
      uint8_t *rotJpeg = nullptr;
      size_t rotLen = 0;
      if (rotateJpegBuffer(jpegCopy, jpegLen, srcW, srcH, rot, rotJpeg, rotLen)) {
        free(jpegCopy);
        outJpeg->data = rotJpeg;
        outJpeg->len = rotLen;
        return count;
      }
      free(jpegCopy);
      debugLog("KAMERA", "FEHLER: Drehung des Erkennungsbildes fehlgeschlagen; Benachrichtigung ohne dieses Bild.");
      return count;
    }
    outJpeg->data = jpegCopy;
    outJpeg->len = jpegLen;
  } else {
    free(jpegCopy);
  }
  return count;
}
#else
bool CameraManager::isSupported() {
  return false;
}

bool CameraManager::isReady() {
  return false;
}

bool CameraManager::begin(bool, bool, int) {
  return false;
}

bool CameraManager::applyOrientation(bool, bool, int) {
  return false;
}

bool CameraManager::captureJpeg(CameraImage &out) {
  out.reset();
  return false;
}

int CameraManager::detectFaces(CameraImage *outJpeg) {
  if (outJpeg) outJpeg->reset();
  return -1;
}
#endif
