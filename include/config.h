#pragma once
#include <Arduino.h>

// EMULATOR_MODE is injected via platformio.ini build_flags.
// Fallback for direct Arduino IDE builds.
#ifndef EMULATOR_MODE
  #define EMULATOR_MODE false
#endif

const unsigned long SERIAL_BAUD             = 115200;
const unsigned long EMIT_INTERVAL_MS        = 4000;
const size_t        MAX_KNOWN_DEVICES       = 16;
const size_t        RECENT_SUBMISSION_COUNT = 32;
const bool          ENABLE_RECEIVER_STATUS_JSON = EMULATOR_MODE;

const int FISH_OPTION_COUNT   = 5;
const int COLOUR_OPTION_COUNT = 6;

// Shared mutable state — defined in src/state.cpp
extern String activeSessionId;
extern String activeVis;
extern bool   optionalName;
extern bool   showNames;

extern String qLabels[3];
extern String qKinds[3];
extern int    qMin[3];
extern int    qMax[3];
extern int    qOptionCount[3];

extern String fishOptions[5];
extern String colourOptions[6];

extern unsigned long lastEmitMs;
