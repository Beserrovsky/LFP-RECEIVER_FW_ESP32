#include "emulator.h"
#include "config.h"
#include "output.h"

static uint32_t submissionCounter = 0;

static const char* names[] = {"Ana", "Alex", "Maya", "Theo", "Nina", "Rafa"};

void emitFakeSubmission() {
  submissionCounter++;
  int satisfactionIndex = random(0, 5);
  printSubmission(
    /*deviceId*/    1,
    submissionCounter,
    (uint32_t)millis(),
    random(1, 6),
    satisfactionFromIndex(satisfactionIndex),
    random(0, 11),
    fishOptions[random(0, FISH_OPTION_COUNT)],
    colourOptions[random(0, COLOUR_OPTION_COUNT)],
    names[random(0, 6)]
  );
}
