/*
  5E3 J&J Survey Visualiser
  ESP32 receiver dongle for Web Serial and ESP-NOW dial modules.

  Serial output is JSON lines only. Keep EMULATOR_MODE true for prototype
  testing without sender modules, or false to receive compact ESP-NOW packets.
*/

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#if __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif

#define EMULATOR_MODE false

const unsigned long SERIAL_BAUD = 115200;
const unsigned long EMIT_INTERVAL_MS = 4000;
const size_t MAX_KNOWN_DEVICES = 16;
const size_t RECENT_SUBMISSION_COUNT = 32;
const bool ENABLE_RECEIVER_STATUS_JSON = EMULATOR_MODE;

String activeSessionId = "test001";
String activeVis = "vis1";
bool optionalName = true;
bool showNames = false;
String serialInputBuffer = "";
uint32_t submissionCounter = 0;
unsigned long lastEmitMs = 0;

String qLabels[3] = {
  "Rate J&J on innovation",
  "Satisfaction with J&J interactions",
  "Recommend J&J to a colleague?"
};
String qKinds[3] = {"scale", "likert", "nps"};
int qMin[3] = {1, 1, 0};
int qMax[3] = {5, 5, 10};
int qOptionCount[3] = {5, 5, 11};

String fishOptions[5] = {"Tetra", "Betta", "Gourami", "Shark", "Crab"};
String colourOptions[6] = {"Red", "Blue", "Green", "Yellow", "Purple", "White"};
const int FISH_OPTION_COUNT = 5;
const int COLOUR_OPTION_COUNT = 6;

const char* satisfactionOptions[] = {
  "Very low",
  "Low",
  "Neutral",
  "High",
  "Very high"
};

const char* names[] = {
  "Ana",
  "Alex",
  "Maya",
  "Theo",
  "Nina",
  "Rafa"
};

enum PacketType : uint8_t {
  PACKET_QUESTION_SET = 1,
  PACKET_SUBMISSION = 2,
  PACKET_ACK = 3
};

typedef struct __attribute__((packed)) SurveyPacket {
  uint8_t packetType;

  uint8_t device_id;
  uint32_t counter;
  uint32_t timestamp_ms;
  int innovation;
  int satisfactionIndex;
  int nps;
  char fishType[16];
  char fishColour[16];
  char name[12];
} SurveyPacket;

static_assert(sizeof(SurveyPacket) == 66, "SurveyPacket layout must match sender");

typedef struct __attribute__((packed)) DialQuestionSetPacket {
  uint8_t packetType;
  char session_id[16];
  char activeVis[8];
  bool optionalName;
  bool showNames;
  char qLabels[3][48];
  char qKinds[3][12];
  int16_t qMin[3];
  int16_t qMax[3];
  uint8_t qOptionCount[3];
  char fishOptions[5][16];
  char colourOptions[6][16];
  uint32_t sentAtMs;
} DialQuestionSetPacket;

typedef struct __attribute__((packed)) DialAckPacket {
    uint8_t packetType;
    char session_id[16];
    uint8_t device_id;
    uint32_t counter;
    bool accepted;
} DialAckPacket;

static_assert(sizeof(DialAckPacket) == 23, "ACK packet mismatch");

uint8_t knownMacs[MAX_KNOWN_DEVICES][6];
uint8_t knownDeviceIds[MAX_KNOWN_DEVICES];
size_t knownDeviceCount = 0;
const uint8_t ESPNOW_BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

typedef struct RecentSubmission {
  char session_id[16];
  uint8_t device_id;
  uint32_t counter;
} RecentSubmission;

RecentSubmission recentSubmissions[RECENT_SUBMISSION_COUNT];
size_t recentSubmissionWriteIndex = 0;
size_t recentSubmissionStoredCount = 0;

void broadcastQuestionSet();

String jsonEscape(const String& value) {
  String escaped = "";
  escaped.reserve(value.length() + 4);

  for (size_t i = 0; i < value.length(); i++) {
    char c = value.charAt(i);

    if (c == '\\') escaped += "\\\\";
    else if (c == '"') escaped += "\\\"";
    else if (c == '\n') escaped += "\\n";
    else if (c == '\r') escaped += "\\r";
    else if (c == '\t') escaped += "\\t";
    else escaped += c;
  }

  return escaped;
}

String quote(const String& value) {
  return "\"" + jsonEscape(value) + "\"";
}

String boundedString(const char* value, size_t maxLength) {
  String result = "";
  result.reserve(maxLength);

  for (size_t i = 0; i < maxLength && value[i] != '\0'; i++) {
    result += value[i];
  }

  return result;
}

void copyString(char* dest, size_t destSize, const String& value) {
  if (destSize == 0) return;
  value.toCharArray(dest, destSize);
  dest[destSize - 1] = '\0';
}

bool isDuplicateSubmission(uint8_t deviceId, uint32_t counter) {
  for (size_t i = 0; i < recentSubmissionStoredCount; i++) {
    const RecentSubmission& item = recentSubmissions[i];

    if (
      item.device_id == deviceId &&
      item.counter == counter &&
      strncmp(item.session_id, activeSessionId.c_str(), sizeof(item.session_id)) == 0
    ) {
      return true;
    }
  }

  return false;
}

void rememberSubmission(uint8_t deviceId, uint32_t counter) {
  RecentSubmission& item = recentSubmissions[recentSubmissionWriteIndex];
  copyString(item.session_id, sizeof(item.session_id), activeSessionId);
  item.device_id = deviceId;
  item.counter = counter;

  recentSubmissionWriteIndex = (recentSubmissionWriteIndex + 1) % RECENT_SUBMISSION_COUNT;

  if (recentSubmissionStoredCount < RECENT_SUBMISSION_COUNT) {
    recentSubmissionStoredCount++;
  }
}

const char* satisfactionFromIndex(int index) {
  if (index < 0 || index > 4) return "Neutral";
  return satisfactionOptions[index];
}

void printStatus(const String& message) {
  if (!ENABLE_RECEIVER_STATUS_JSON) return;

  Serial.print("{\"type\":\"receiver_status\",\"message\":");
  Serial.print(quote(message));
  Serial.println("}");
}

void printSubmission(
  uint8_t deviceId,
  uint32_t counter,
  uint32_t timestampMs,
  int innovation,
  const String& satisfaction,
  int nps,
  const String& fishType,
  const String& fishColour,
  const String& name
) {
  String submissionId = activeSessionId + "-" + String(deviceId) + "-" + String(counter);

  Serial.print("{\"type\":\"submission\",");
  Serial.print("\"session_id\":");
  Serial.print(quote(activeSessionId));
  Serial.print(",\"device_id\":");
  Serial.print(deviceId);
  Serial.print(",\"submission_id\":");
  Serial.print(quote(submissionId));
  Serial.print(",\"timestamp_ms\":");
  Serial.print(timestampMs);
  Serial.print(",\"answers\":{");
  Serial.print("\"innovation\":");
  Serial.print(innovation);
  Serial.print(",\"satisfaction\":");
  Serial.print(quote(satisfaction));
  Serial.print(",\"nps\":");
  Serial.print(nps);
  Serial.print(",\"fishStyle\":");
  String typeLower = quote(fishType);
  typeLower.toLowerCase();
  Serial.print(typeLower);
  Serial.print(",\"fishSize\":");
  Serial.print(quote("medium"));
  Serial.print(",\"fishColour\":");
  String colourLower = quote(fishColour);
  colourLower.toLowerCase();
  Serial.print(colourLower);
  Serial.print(",\"name\":");
  Serial.print(quote(name));
  Serial.println("}}");
}

int findMatchingBrace(const String& text, int start) {
  int depth = 0;
  bool inString = false;
  bool escaped = false;

  for (int i = start; i < text.length(); i++) {
    char c = text.charAt(i);

    if (escaped) {
      escaped = false;
      continue;
    }

    if (c == '\\') {
      escaped = true;
      continue;
    }

    if (c == '"') {
      inString = !inString;
      continue;
    }

    if (inString) continue;

    if (c == '{' || c == '[') depth++;
    else if (c == '}' || c == ']') {
      depth--;
      if (depth == 0) return i;
    }
  }

  return -1;
}

String extractValueToken(const String& json, const String& key) {
  String token = "\"" + key + "\"";
  int keyIndex = json.indexOf(token);
  if (keyIndex < 0) return "";

  int colonIndex = json.indexOf(':', keyIndex + token.length());
  if (colonIndex < 0) return "";

  int start = colonIndex + 1;
  while (
    start < json.length() &&
    (json.charAt(start) == ' ' || json.charAt(start) == '\t' || json.charAt(start) == '\n' || json.charAt(start) == '\r')
  ) {
    start++;
  }
  if (start >= json.length()) return "";

  char first = json.charAt(start);

  if (first == '"') {
    int end = start + 1;
    bool escaped = false;

    while (end < json.length()) {
      char c = json.charAt(end);
      if (escaped) escaped = false;
      else if (c == '\\') escaped = true;
      else if (c == '"') break;
      end++;
    }

    return json.substring(start, end + 1);
  }

  if (first == '{' || first == '[') {
    int end = findMatchingBrace(json, start);
    return end >= 0 ? json.substring(start, end + 1) : "";
  }

  int end = start;
  while (end < json.length()) {
    char c = json.charAt(end);
    if (c == ',' || c == '}' || c == ']') break;
    end++;
  }

  return json.substring(start, end);
}

String unquoteJsonString(String token) {
  token.trim();
  if (!token.startsWith("\"")) return token;

  String out = "";
  bool escaped = false;

  for (int i = 1; i < token.length(); i++) {
    char c = token.charAt(i);
    if (!escaped && c == '"') break;

    if (escaped) {
      if (c == 'n') out += '\n';
      else if (c == 'r') out += '\r';
      else if (c == 't') out += '\t';
      else out += c;
      escaped = false;
    } else if (c == '\\') {
      escaped = true;
    } else {
      out += c;
    }
  }

  return out;
}

String extractStringField(const String& json, const String& key, const String& fallback) {
  String token = extractValueToken(json, key);
  if (token.length() == 0) return fallback;
  return unquoteJsonString(token);
}

int extractIntField(const String& json, const String& key, int fallback) {
  String token = extractValueToken(json, key);
  token.trim();
  return token.length() ? token.toInt() : fallback;
}

bool extractBoolField(const String& json, const String& key, bool fallback) {
  String token = extractValueToken(json, key);
  token.trim();
  if (token == "true") return true;
  if (token == "false") return false;
  return fallback;
}

String extractQuestionObject(const String& payload, const String& qid) {
  String target = "\"id\":\"" + qid + "\"";
  int idIndex = payload.indexOf(target);

  if (idIndex < 0) {
    target = "\"id\": \"" + qid + "\"";
    idIndex = payload.indexOf(target);
  }

  if (idIndex < 0) return "";

  int start = idIndex;
  while (start >= 0 && payload.charAt(start) != '{') start--;
  if (start < 0) return "";

  int end = findMatchingBrace(payload, start);
  return end >= 0 ? payload.substring(start, end + 1) : "";
}

void extractOptionsForQuestion(const String& payload, const String& qid, String* dest, int maxCount) {
  String question = extractQuestionObject(payload, qid);
  String options = extractValueToken(question, "options");
  if (!options.startsWith("[")) return;

  int count = 0;
  int pos = 0;

  while (count < maxCount) {
    int quoteStart = options.indexOf('"', pos);
    if (quoteStart < 0) break;

    int quoteEnd = quoteStart + 1;
    bool escaped = false;

    while (quoteEnd < options.length()) {
      char c = options.charAt(quoteEnd);
      if (escaped) escaped = false;
      else if (c == '\\') escaped = true;
      else if (c == '"') break;
      quoteEnd++;
    }

    if (quoteEnd >= options.length()) break;

    dest[count] = unquoteJsonString(options.substring(quoteStart, quoteEnd + 1));
    count++;
    pos = quoteEnd + 1;
  }
}

void parseCoreQuestion(const String& payload, const String& qid, int index) {
  String obj = extractQuestionObject(payload, qid);
  if (obj.length() == 0) return;

  qLabels[index] = extractStringField(obj, "label", qLabels[index]);
  qKinds[index] = extractStringField(obj, "kind", qKinds[index]);
  qMin[index] = extractIntField(obj, "min", qMin[index]);
  qMax[index] = extractIntField(obj, "max", qMax[index]);
  qOptionCount[index] = extractIntField(obj, "option_count", qOptionCount[index]);

  String options = extractValueToken(obj, "options");
  if (options.startsWith("[")) {
    int count = 0;
    int pos = 0;
    while (pos < options.length()) {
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

void storeQuestionSet(const String& line) {
  String nextSessionId = extractStringField(line, "session_id", activeSessionId);
  nextSessionId.trim();
  if (nextSessionId.length() > 0) {
    activeSessionId = nextSessionId;
  }

  activeVis = extractStringField(line, "activeVis", activeVis);
  optionalName = extractBoolField(line, "optionalName", optionalName);
  showNames = extractBoolField(line, "showNames", showNames);

  parseCoreQuestion(line, "q1", 0);
  parseCoreQuestion(line, "q2", 1);
  parseCoreQuestion(line, "q3", 2);
  extractOptionsForQuestion(line, "fishVariant", fishOptions, FISH_OPTION_COUNT);
  extractOptionsForQuestion(line, "fishColour", colourOptions, COLOUR_OPTION_COUNT);

  printStatus("question_set_stored");
}

void handleSerialLine(String line) {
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

void emitFakeSubmission() {
  submissionCounter++;

  uint8_t deviceId = 1;
  int satisfactionIndex = random(0, 5);

  printSubmission(
    deviceId,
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

void fillQuestionSetPacket(DialQuestionSetPacket& packet) {
  memset(&packet, 0, sizeof(packet));
  packet.packetType = PACKET_QUESTION_SET;
  copyString(packet.session_id, sizeof(packet.session_id), activeSessionId);
  copyString(packet.activeVis, sizeof(packet.activeVis), activeVis);
  packet.optionalName = optionalName;
  packet.showNames = showNames;
  packet.sentAtMs = millis();

  for (int i = 0; i < 3; i++) {
    copyString(packet.qLabels[i], sizeof(packet.qLabels[i]), qLabels[i]);
    copyString(packet.qKinds[i], sizeof(packet.qKinds[i]), qKinds[i]);
    packet.qMin[i] = qMin[i];
    packet.qMax[i] = qMax[i];
    packet.qOptionCount[i] = qOptionCount[i];
  }

  for (int i = 0; i < FISH_OPTION_COUNT; i++) {
    copyString(packet.fishOptions[i], sizeof(packet.fishOptions[i]), fishOptions[i]);
  }

  for (int i = 0; i < COLOUR_OPTION_COUNT; i++) {
    copyString(packet.colourOptions[i], sizeof(packet.colourOptions[i]), colourOptions[i]);
  }
}

bool ensurePeer(const uint8_t* mac) {
  if (esp_now_is_peer_exist(mac)) return true;

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, mac, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  return esp_now_add_peer(&peerInfo) == ESP_OK;
}

int findKnownDeviceByMac(const uint8_t* mac) {
  for (size_t i = 0; i < knownDeviceCount; i++) {
    if (memcmp(knownMacs[i], mac, 6) == 0) return (int)i;
  }

  return -1;
}

bool sendQuestionSetToMac(const uint8_t* mac) {
  if (!ensurePeer(mac)) return false;

  DialQuestionSetPacket packet;
  fillQuestionSetPacket(packet);

  return esp_now_send(mac, (uint8_t*)&packet, sizeof(packet)) == ESP_OK;
}

void trackKnownDevice(const uint8_t* mac, uint8_t deviceId) {
  int index = findKnownDeviceByMac(mac);

  if (index >= 0) {
    knownDeviceIds[index] = deviceId;
    return;
  }

  if (knownDeviceCount >= MAX_KNOWN_DEVICES) {
    printStatus("known_device_table_full");
    return;
  }

  memcpy(knownMacs[knownDeviceCount], mac, 6);
  knownDeviceIds[knownDeviceCount] = deviceId;
  knownDeviceCount++;
  ensurePeer(mac);
  sendQuestionSetToMac(mac);
  printStatus(String("known_device_count ") + String(knownDeviceCount));
}

void broadcastQuestionSet() {
  size_t sent = 0;

  if (sendQuestionSetToMac(ESPNOW_BROADCAST_MAC)) {
    sent++;
  }

  for (size_t i = 0; i < knownDeviceCount; i++) {
    if (sendQuestionSetToMac(knownMacs[i])) {
      sent++;
    }
  }

  printStatus(String("question_set_broadcast sent=") + String(sent));
}

void sendAck(const uint8_t* mac, const SurveyPacket& submission, bool accepted) {
  if (!ensurePeer(mac)) return;

  DialAckPacket ack = {};
  ack.packetType = PACKET_ACK;
  copyString(ack.session_id, sizeof(ack.session_id), activeSessionId);
  ack.device_id = submission.device_id;
  ack.counter = submission.counter;
  ack.accepted = accepted;

  esp_now_send(mac, (uint8_t*)&ack, sizeof(ack));
}

bool isValidSubmission(const SurveyPacket& packet) {
  return packet.device_id > 0 &&
    packet.counter > 0 &&
    packet.innovation >= 1 &&
    packet.innovation <= 5 &&
    packet.satisfactionIndex >= 0 &&
    packet.satisfactionIndex <= 4 &&
    packet.nps >= 0 &&
    packet.nps <= 10;
}

void handleEspNowData(const uint8_t* mac, const uint8_t* incomingData, int len) {
  Serial.printf("RX len=%d\n", len);
  if (len != sizeof(SurveyPacket)) {
    printStatus(String("ignored_invalid_packet_size ") + String(len));
    return;
  }

  SurveyPacket packet;
  memcpy(&packet, incomingData, sizeof(packet));
  Serial.printf("packetType=%d\n", packet.packetType);

  if (packet.packetType != PACKET_SUBMISSION) {
    printStatus("ignored_non_submission_packet");
    return;
  }

  bool accepted = isValidSubmission(packet);

  if (!accepted) {
    sendAck(mac, packet, false);
    printStatus("ignored_invalid_submission");
    return;
  }

  sendAck(mac, packet, true);
  trackKnownDevice(mac, packet.device_id);

  if (isDuplicateSubmission(packet.device_id, packet.counter)) {
    printStatus(String("duplicate_ignored ") + activeSessionId + "-" + String(packet.device_id) + "-" + String(packet.counter));
    return;
  }

  rememberSubmission(packet.device_id, packet.counter);

  printSubmission(
    packet.device_id,
    packet.counter,
    packet.timestamp_ms,
    packet.innovation,
    satisfactionFromIndex(packet.satisfactionIndex),
    packet.nps,
    boundedString(packet.fishType, sizeof(packet.fishType)),
    boundedString(packet.fishColour, sizeof(packet.fishColour)),
    boundedString(packet.name, sizeof(packet.name))
  );
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
void onEspNowData(const esp_now_recv_info_t* info, const uint8_t* incomingData, int len) {
  handleEspNowData(info->src_addr, incomingData, len);
}
#else
void onEspNowData(const uint8_t* mac, const uint8_t* incomingData, int len) {
  handleEspNowData(mac, incomingData, len);
}
#endif

void printReceiverMac() {
  uint8_t mac[6];
  esp_wifi_get_mac(WIFI_IF_STA, mac);

  char macText[18];
  snprintf(
    macText,
    sizeof(macText),
    "%02X:%02X:%02X:%02X:%02X:%02X",
    mac[0],
    mac[1],
    mac[2],
    mac[3],
    mac[4],
    mac[5]
  );

  printStatus(String("ready mac=") + macText);
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(200);

  if (EMULATOR_MODE) {
    randomSeed((uint32_t)esp_random());
    lastEmitMs = millis();
    printStatus("ready emulator_mode");
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  if (esp_now_init() != ESP_OK) {
    printStatus("esp_now_init_failed");
    return;
  }

  esp_now_register_recv_cb(onEspNowData);
  printReceiverMac();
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
