#pragma once
#include <stdint.h>

enum PacketType : uint8_t {
  PACKET_QUESTION_SET = 1,
  PACKET_SUBMISSION   = 2,
  PACKET_ACK          = 3
};

typedef struct __attribute__((packed)) SurveyPacket {
  // Transport header
  uint8_t  packetType;
  uint8_t  device_id;
  uint32_t counter;
  uint32_t timestamp_ms;
  // Respondent identity (from NFC tag)
  char     name[16];
  char     identifier[16];
  // Survey answers
  uint8_t  innovation;       // Q1: 1–5
  uint8_t  satisfaction;     // Q2: 1 = Yes, 0 = No
  uint8_t  nps;              // Q3: 0–10
  char     bestEmployee[12]; // Q4: "Junior" | "Vitoria" | "Sergio"
} SurveyPacket;

static_assert(sizeof(SurveyPacket) == 57, "SurveyPacket layout must match sender");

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
