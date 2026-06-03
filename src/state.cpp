#include "config.h"

String activeSessionId = "test001";
String activeVis       = "vis1";
bool   optionalName    = true;
bool   showNames       = false;

String qLabels[3] = {
  "Rate J&J on innovation",
  "Satisfaction with J&J interactions",
  "Recommend J&J to a colleague?"
};
String qKinds[3]       = {"scale", "likert", "nps"};
int    qMin[3]         = {1, 1, 0};
int    qMax[3]         = {5, 5, 10};
int    qOptionCount[3] = {5, 5, 11};

unsigned long lastEmitMs = 0;
