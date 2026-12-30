// Twenty-one ways to crash, one for each number. The line that is to blame carries the word "here" and the name.
#pragma once
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "sensor.h"

#define KEEP __attribute__((noinline))

Sensor thermometer;                    // nobody ever calls its begin()
Reading *history;                      // nobody ever sets it
void (*onButton)(int);                 // nor this one
SemaphoreHandle_t lock;                // nor this one
volatile int zero = 0;

KEEP static void saveReading(int value) {
  history->taken = value;   // here: null_write
  printf("saved %d\n", value);
}
KEEP static void readSensor(int pin) {
  saveReading(pin * 2);   // from: null_write
  printf("read %d\n", pin);
}

KEEP static int lastReading() {
  return history->raw[2] + 1;   // here: null_read
}

KEEP static void pressButton() {
  onButton(4);   // from: null_call
  printf("pressed\n");
}

KEEP static void updateDisplay(int value) {
  thermometer.store(value);   // from: inline
  printf("shown\n");
}

KEEP static void checkBattery() {
  if (zero == 0) abort();   // from: abort
  printf("battery fine\n");
}

KEEP static void mountCard() {
  ESP_ERROR_CHECK(zero == 0 ? ESP_ERR_NOT_FOUND : ESP_OK);   // from: error_check
  printf("mounted\n");
}

KEEP static void setBrightness(int percent) {
  assert(percent <= 100);   // from: assert
  printf("brightness %d\n", percent);
}

KEEP static int countDown(int n) {
  volatile char text[200];
  if (n == zero) return 0;
  text[n % 200] = (char)n;
  return countDown(n + 1) + text[(n + 7) % 200];   // from: stack
}

KEEP static int average(int sum) {
  return sum / zero;   // here: divide
}

KEEP static void illegal() {
  printf("next: an instruction that does not exist\n");
  if (zero == 0) __builtin_trap();   // here: illegal
  printf("never\n");
}

KEEP static void copyName() {
  char *name = (char *)malloc(16);
  memset(name, 'x', 16 + zero + 24);
  printf("copied %c\n", name[3]);
  free(name);   // from: heap
}

KEEP static void takeTurn() {
  xSemaphoreTake(lock, portMAX_DELAY);   // from: semaphore
  printf("my turn\n");
}

KEEP static void waitWithoutInterrupts() {
  portDISABLE_INTERRUPTS();
  while (zero == 0) {}   // here: interrupts
  portENABLE_INTERRUPTS();
}

KEEP static void waitForever() {
  while (zero == 0) {}   // here: busy
  printf("done waiting\n");
}

KEEP static void writeAnywhere() {
  int *somewhere = (int *)0x12345678;
  *somewhere = 7 + zero;   // here: wild
  printf("written\n");
}

KEEP static void pickReading() {
  std::vector<int> list(3, 1);
  printf("%d\n", list.at(5 + zero));   // from: vector
}

struct Label { char name[8]; int *count; };
Label label = {"", nullptr};

KEEP static void printInCritical() {
  static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  portENTER_CRITICAL(&mux);
  printf("counted %d\n", zero);   // here: isr
  portEXIT_CRITICAL(&mux);
}

static void logger(void *) {
  volatile char line[900];
  for (int i = 0; i < 40; i++) line[i] = (char)i;   // only the far end of it is written
  line[899] = 0;
  while (true) vTaskDelay(1);   // from: small_task
}

KEEP static void startLogger() {
  xTaskCreate(logger, "logger", 768, NULL, 2, NULL);
  vTaskDelay(20);
}

KEEP static void nameIt(const char *text) {
  strcpy(label.name, text);   // one letter too many, and more
}
KEEP static void countIt() {
  *label.count = 1;   // here: text
  printf("counted\n");
}

KEEP static int brightness(int percent) {
  if (percent == 1234567) return 1;
  printf("brightness %d\n", percent);
}   // no return here

#ifdef ARDUINO
#include <WiFi.h>
KEEP static void tooEarly() {
  WiFiClient client;
  client.connect(IPAddress(10, 0, 2, 2), 80, 500);   // from: early
}
#else
KEEP static void tooEarly() {}
#endif

KEEP static void crash(int kind) {
  switch (kind) {
    case 1: readSensor(17); break;
    case 2: printf("%d\n", lastReading()); break;
    case 3: pressButton(); break;
    case 4: updateDisplay(21); break;
    case 5: checkBattery(); break;
    case 6: mountCard(); break;
    case 7: setBrightness(140); break;
    case 8: printf("%d\n", countDown(1)); break;
    case 9: printf("%d\n", average(120)); break;
    case 10: illegal(); break;
    case 11: copyName(); break;
    case 12: takeTurn(); break;
    case 13: waitWithoutInterrupts(); break;
    case 14: waitForever(); break;
    case 15: writeAnywhere(); break;
    case 16: pickReading(); break;
    case 17: printInCritical(); break;
    case 18: startLogger(); break;
    case 19: nameIt("living room"); countIt(); break;
    case 20: printf("%d\n", brightness(50)); break;
    case 21: tooEarly(); break;
  }
  printf("still alive\n");
}
