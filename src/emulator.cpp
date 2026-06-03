#include "emulator.h"
#include "config.h"
#include "output.h"

static uint32_t submissionCounter = 0;

static const char* fakeNames[]     = {"Ana", "Alex", "Maya", "Theo", "Nina", "Rafa"};
static const char* fakeEmployees[] = {"Junior", "Vitoria", "Sergio"};

void emitFakeSubmission() {
  submissionCounter++;
  printSubmission(
    /*deviceId*/    3,
    submissionCounter,
    (uint32_t)millis(),
    /*name*/        fakeNames[random(0, 6)],
    /*identifier*/  "",
    /*innovation*/  (uint8_t)random(1, 6),
    /*satisfaction*/(uint8_t)random(0, 2),
    /*nps*/         (uint8_t)random(0, 11),
    /*bestEmployee*/fakeEmployees[random(0, 3)]
  );
}
