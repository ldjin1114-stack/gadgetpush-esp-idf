// A small library, the way many sketches have one. Its short methods end up inside the function that calls them.
#pragma once
#include <stdint.h>

struct Reading {
  int32_t raw[4];
  int32_t celsius;
  uint32_t taken;
};

class Sensor {
 public:
  void begin(Reading *memory) { last = memory; }
  void store(int32_t value) {
    last->celsius = value;   // here: inline
  }
  Reading *last = nullptr;
};
