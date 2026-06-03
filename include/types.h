#pragma once
#include <stdint.h>

enum PacketType : uint8_t {
  PACKET_QUESTION_SET = 1,
  PACKET_SUBMISSION   = 2,
  PACKET_ACK          = 3
};

typedef struct __attribute__((packed)) SurveyPacket {
  uint8_t  packetType;
  uint8_t  device_id;
  uint32_t counter;
  uint32_t timestamp_ms;
  int      innovation;
  int      satisfactionIndex;
  int      nps;
  char     fishType[16];
  char     fishColour[16];
  char     name[12];
} SurveyPacket;

static_assert(sizeof(SurveyPacket) == 66, "SurveyPacket layout must match sender");

typedef struct __attribute__((packed)) DialQuestionSetPacket {
  uint8_t  packetType;
  char     session_id[16];
  char     activeVis[8];
  bool     optionalName;
  bool     showNames;
  char     qLabels[3][48];
  char     qKinds[3][12];
  int16_t  qMin[3];
  int16_t  qMax[3];
  uint8_t  qOptionCount[3];
  char     fishOptions[5][16];
  char     colourOptions[6][16];
  uint32_t sentAtMs;
} DialQuestionSetPacket;

typedef struct __attribute__((packed)) DialAckPacket {
  uint8_t  packetType;
  char     session_id[16];
  uint8_t  device_id;
  uint32_t counter;
  bool     accepted;
} DialAckPacket;

static_assert(sizeof(DialAckPacket) == 23, "ACK packet mismatch");

typedef struct RecentSubmission {
  char     session_id[16];
  uint8_t  device_id;
  uint32_t counter;
} RecentSubmission;
