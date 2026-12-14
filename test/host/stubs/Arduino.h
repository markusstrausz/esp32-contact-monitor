#pragma once

#include <cstddef>
#include <string>

using String = std::string;

struct MockSerial {
  int printf(const char *format, ...);
};
extern MockSerial Serial;

constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr int INPUT_PULLUP = 2;
constexpr int INPUT_PULLDOWN = 3;
constexpr int OUTPUT = 4;

unsigned long millis();
int digitalRead(int pin);
void digitalWrite(int pin, int value);
void pinMode(int pin, int mode);
