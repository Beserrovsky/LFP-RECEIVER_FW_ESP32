#include "espnow_handler.h"
#include "config.h"
#include "types.h"
#include "json_utils.h"
#include "output.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#if __has_include(<esp_arduino_version.h>)
  #include <esp_arduino_version.h>
#endif

static uint8_t knownMacs[MAX_KNOWN_DEVICES][6];
static uint8_t knownDeviceIds[MAX_KNOWN_DEVICES];
static size_t  knownDeviceCount = 0;

static const uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

static RecentSubmission recentSubmissions[RECENT_SUBMISSION_COUNT];
static size_t recentSubmissionWriteIndex  = 0;
static size_t recentSubmissionStoredCount = 0;

static bool isDuplicateSubmission(uint8_t deviceId, uint32_t counter) {
  for (size_t i = 0; i < recentSubmissionStoredCount; i++) {
    const RecentSubmission& item = recentSubmissions[i];
    if (item.device_id == deviceId &&
        item.counter   == counter  &&
        strncmp(item.session_id, activeSessionId.c_str(), sizeof(item.session_id)) == 0) {
      return true;
    }
  }
  return false;
}

static void rememberSubmission(uint8_t deviceId, uint32_t counter) {
  RecentSubmission& item = recentSubmissions[recentSubmissionWriteIndex];
  copyString(item.session_id, sizeof(item.session_id), activeSessionId);
  item.device_id = deviceId;
  item.counter   = counter;
  recentSubmissionWriteIndex = (recentSubmissionWriteIndex + 1) % RECENT_SUBMISSION_COUNT;
  if (recentSubmissionStoredCount < RECENT_SUBMISSION_COUNT) {
    recentSubmissionStoredCount++;
  }
}

static bool ensurePeer(const uint8_t* mac) {
  if (esp_now_is_peer_exist(mac)) return true;
  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, mac, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  return esp_now_add_peer(&peerInfo) == ESP_OK;
}

static int findKnownDeviceByMac(const uint8_t* mac) {
  for (size_t i = 0; i < knownDeviceCount; i++) {
    if (memcmp(knownMacs[i], mac, 6) == 0) return (int)i;
  }
  return -1;
}

static void fillQuestionSetPacket(DialQuestionSetPacket& packet) {
  memset(&packet, 0, sizeof(packet));
  packet.packetType   = PACKET_QUESTION_SET;
  packet.optionalName = optionalName;
  packet.showNames    = showNames;
  packet.sentAtMs     = millis();
  copyString(packet.session_id, sizeof(packet.session_id), activeSessionId);
  copyString(packet.activeVis,  sizeof(packet.activeVis),  activeVis);

  for (int i = 0; i < 3; i++) {
    copyString(packet.qLabels[i], sizeof(packet.qLabels[i]), qLabels[i]);
    copyString(packet.qKinds[i],  sizeof(packet.qKinds[i]),  qKinds[i]);
    packet.qMin[i]         = qMin[i];
    packet.qMax[i]         = qMax[i];
    packet.qOptionCount[i] = qOptionCount[i];
  }
  for (int i = 0; i < FISH_OPTION_COUNT; i++) {
    copyString(packet.fishOptions[i], sizeof(packet.fishOptions[i]), fishOptions[i]);
  }
  for (int i = 0; i < COLOUR_OPTION_COUNT; i++) {
    copyString(packet.colourOptions[i], sizeof(packet.colourOptions[i]), colourOptions[i]);
  }
}

static bool sendQuestionSetToMac(const uint8_t* mac) {
  if (!ensurePeer(mac)) return false;
  DialQuestionSetPacket packet;
  fillQuestionSetPacket(packet);
  return esp_now_send(mac, (uint8_t*)&packet, sizeof(packet)) == ESP_OK;
}

static void trackKnownDevice(const uint8_t* mac, uint8_t deviceId) {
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

static void sendAck(const uint8_t* mac, const SurveyPacket& submission, bool accepted) {
  if (!ensurePeer(mac)) return;
  DialAckPacket ack = {};
  ack.packetType = PACKET_ACK;
  ack.device_id  = submission.device_id;
  ack.counter    = submission.counter;
  ack.accepted   = accepted;
  copyString(ack.session_id, sizeof(ack.session_id), activeSessionId);
  esp_now_send(mac, (uint8_t*)&ack, sizeof(ack));
}

static bool isValidSubmission(const SurveyPacket& packet) {
  return packet.device_id > 0 &&
         packet.counter > 0 &&
         packet.innovation >= 1 && packet.innovation <= 5 &&
         packet.satisfactionIndex >= 0 && packet.satisfactionIndex <= 4 &&
         packet.nps >= 0 && packet.nps <= 10;
}

static void handleEspNowData(const uint8_t* mac, const uint8_t* incomingData, int len) {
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
    printStatus(String("duplicate_ignored ") + activeSessionId + "-" +
                String(packet.device_id) + "-" + String(packet.counter));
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
    boundedString(packet.fishType,   sizeof(packet.fishType)),
    boundedString(packet.fishColour, sizeof(packet.fishColour)),
    boundedString(packet.name,       sizeof(packet.name))
  );
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
static void onEspNowData(const esp_now_recv_info_t* info, const uint8_t* incomingData, int len) {
  handleEspNowData(info->src_addr, incomingData, len);
}
#else
static void onEspNowData(const uint8_t* mac, const uint8_t* incomingData, int len) {
  handleEspNowData(mac, incomingData, len);
}
#endif

void broadcastQuestionSet() {
  size_t sent = 0;
  if (sendQuestionSetToMac(BROADCAST_MAC)) sent++;
  for (size_t i = 0; i < knownDeviceCount; i++) {
    if (sendQuestionSetToMac(knownMacs[i])) sent++;
  }
  printStatus(String("question_set_broadcast sent=") + String(sent));
}

void printReceiverMac() {
  uint8_t mac[6];
  esp_wifi_get_mac(WIFI_IF_STA, mac);
  char macText[18];
  snprintf(macText, sizeof(macText),
           "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  printStatus(String("ready mac=") + macText);
}

void initEspNow() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  if (esp_now_init() != ESP_OK) {
    printStatus("esp_now_init_failed");
    return;
  }

  esp_now_register_recv_cb(onEspNowData);
  printReceiverMac();
}
