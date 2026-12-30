#pragma once
struct Reading { int id; float value; int pad[3]; int last; };
class Sensor {
 public:
  void store(int v) { box->last = v; }   // here: inline
  Reading *box = nullptr;
};
