#pragma once
#include <Arduino.h>

const char* satisfactionFromIndex(int index);
void printStatus(const String& message);
void printSubmission(
  uint8_t deviceId, uint32_t counter, uint32_t timestampMs,
  int innovation, const String& satisfaction, int nps,
  const String& fishType, const String& fishColour, const String& name
);
