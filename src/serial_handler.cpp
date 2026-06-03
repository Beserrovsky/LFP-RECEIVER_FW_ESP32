#include "serial_handler.h"
#include "config.h"
#include "json_utils.h"
#include "output.h"
#include "espnow_handler.h"

static String serialInputBuffer = "";

static void parseCoreQuestion(const String& payload, const String& qid, int index) {
  String obj = extractQuestionObject(payload, qid);
  if (obj.length() == 0) return;

  qLabels[index]      = extractStringField(obj, "label",        qLabels[index]);
  qKinds[index]       = extractStringField(obj, "kind",         qKinds[index]);
  qMin[index]         = extractIntField   (obj, "min",          qMin[index]);
  qMax[index]         = extractIntField   (obj, "max",          qMax[index]);
  qOptionCount[index] = extractIntField   (obj, "option_count", qOptionCount[index]);

  String options = extractValueToken(obj, "options");
  if (options.startsWith("[")) {
    int count = 0;
    int pos   = 0;
    while (pos < (int)options.length()) {
      int quoteStart = options.indexOf('"', pos);
      if (quoteStart < 0) break;
      int quoteEnd = options.indexOf('"', quoteStart + 1);
      if (quoteEnd < 0) break;
      count++;
      pos = quoteEnd + 1;
    }
    if (count > 0) qOptionCount[index] = count;
  }
}

static void storeQuestionSet(const String& line) {
  String nextSessionId = extractStringField(line, "session_id", activeSessionId);
  nextSessionId.trim();
  if (nextSessionId.length() > 0) {
    activeSessionId = nextSessionId;
  }

  activeVis    = extractStringField(line, "activeVis",    activeVis);
  optionalName = extractBoolField  (line, "optionalName", optionalName);
  showNames    = extractBoolField  (line, "showNames",    showNames);

  parseCoreQuestion(line, "q1", 0);
  parseCoreQuestion(line, "q2", 1);
  parseCoreQuestion(line, "q3", 2);
  extractOptionsForQuestion(line, "fishVariant", fishOptions,   FISH_OPTION_COUNT);
  extractOptionsForQuestion(line, "fishColour",  colourOptions, COLOUR_OPTION_COUNT);

  printStatus("question_set_stored");
}

static void handleSerialLine(String line) {
  line.trim();
  if (!line.startsWith("{")) return;

  String type = extractStringField(line, "type", "");
  if (type != "QUESTION_SET") {
    printStatus(String("ignored_serial_json_type ") + type);
    return;
  }

  storeQuestionSet(line);

  if (!EMULATOR_MODE) {
    broadcastQuestionSet();
  }
}

void handleIncomingSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      serialInputBuffer.trim();
      if (serialInputBuffer.length() > 0) {
        handleSerialLine(serialInputBuffer);
      }
      serialInputBuffer = "";
    } else {
      serialInputBuffer += c;
      if (serialInputBuffer.length() > 6000) {
        serialInputBuffer = "";
        printStatus("serial_buffer_cleared");
      }
    }
  }
}
