#include "output.h"
#include "json_utils.h"
#include "config.h"

static const char* satisfactionOptions[] = {
  "Very low", "Low", "Neutral", "High", "Very high"
};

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
  uint8_t deviceId, uint32_t counter, uint32_t timestampMs,
  int innovation, const String& satisfaction, int nps,
  const String& fishType, const String& fishColour, const String& name
) {
  String submissionId = activeSessionId + "-" + String(deviceId) + "-" + String(counter);

  Serial.print("{\"type\":\"submission\",");
  Serial.print("\"session_id\":");    Serial.print(quote(activeSessionId));
  Serial.print(",\"device_id\":");    Serial.print(deviceId);
  Serial.print(",\"submission_id\":"); Serial.print(quote(submissionId));
  Serial.print(",\"timestamp_ms\":"); Serial.print(timestampMs);
  Serial.print(",\"answers\":{");
  Serial.print("\"innovation\":");    Serial.print(innovation);
  Serial.print(",\"satisfaction\":"); Serial.print(quote(satisfaction));
  Serial.print(",\"nps\":");          Serial.print(nps);
  String typeLower = quote(fishType); typeLower.toLowerCase();
  Serial.print(",\"fishStyle\":");    Serial.print(typeLower);
  Serial.print(",\"fishSize\":");     Serial.print(quote("medium"));
  String colourLower = quote(fishColour); colourLower.toLowerCase();
  Serial.print(",\"fishColour\":");   Serial.print(colourLower);
  Serial.print(",\"name\":");         Serial.print(quote(name));
  Serial.println("}}");
}
