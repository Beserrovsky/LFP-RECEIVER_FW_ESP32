#include <Arduino.h>
#include <esp_system.h>
#include "config.h"
#include "output.h"
#include "serial_handler.h"
#include "espnow_handler.h"
#include "emulator.h"

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(200);

  if (EMULATOR_MODE) {
    randomSeed((uint32_t)esp_random());
    lastEmitMs = millis();
    printStatus("ready emulator_mode");
    return;
  }

  initEspNow();
}

void loop() {
  handleIncomingSerial();

  if (EMULATOR_MODE) {
    unsigned long now = millis();
    if (now - lastEmitMs >= EMIT_INTERVAL_MS) {
      lastEmitMs = now;
      emitFakeSubmission();
    }
  }
}
