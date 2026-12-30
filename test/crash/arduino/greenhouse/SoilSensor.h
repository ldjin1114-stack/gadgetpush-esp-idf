#pragma once
// How wet the soil is, from 0 to 100.
class SoilSensor {
 public:
  explicit SoilSensor(int pin) : pin(pin) {}
  int moisture() const {
    return (dry - reading) * 100 / (dry - wet);
  }
  int pin;
  int dry = 3200, wet = 1400;
  int reading = 2000;
};
