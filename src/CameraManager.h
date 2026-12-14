#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

struct CameraImage {
  uint8_t *data = nullptr;
  size_t len = 0;

  CameraImage() = default;
  ~CameraImage() { reset(); }

  CameraImage(const CameraImage &) = delete;
  CameraImage &operator=(const CameraImage &) = delete;

  CameraImage(CameraImage &&other) noexcept : data(other.data), len(other.len) {
    other.data = nullptr;
    other.len = 0;
  }

  CameraImage &operator=(CameraImage &&other) noexcept {
    if (this != &other) {
      reset();
      data = other.data;
      len = other.len;
      other.data = nullptr;
      other.len = 0;
    }
    return *this;
  }

  void reset() {
    if (data) {
      free(data);
      data = nullptr;
    }
    len = 0;
  }

  bool valid() const { return data != nullptr && len > 0; }
};

namespace CameraManager {
bool begin(bool vflip = false, bool hmirror = false, int rotation = 0);
bool applyOrientation(bool vflip, bool hmirror, int rotation = 0);
bool isSupported();
bool isReady();
bool captureJpeg(CameraImage &out);
int detectFaces(CameraImage *outJpeg = nullptr);
}  // namespace CameraManager
