#pragma once
#include <Arduino.h>

void printStatus(const String& message);
void printSubmission(
  uint8_t deviceId, uint32_t counter, uint32_t timestampMs,
  const String& name, const String& identifier,
  uint8_t innovation, uint8_t satisfaction, uint8_t nps,
  const String& bestEmployee
);
