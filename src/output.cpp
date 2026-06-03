#include "output.h"
#include "json_utils.h"
#include "config.h"

void printStatus(const String& message) {
  if (!ENABLE_RECEIVER_STATUS_JSON) return;
  Serial.print("{\"type\":\"receiver_status\",\"message\":");
  Serial.print(quote(message));
  Serial.println("}");
}

void printSubmission(
  uint8_t deviceId, uint32_t counter, uint32_t timestampMs,
  const String& name, const String& identifier,
  uint8_t innovation, uint8_t satisfaction, uint8_t nps,
  const String& bestEmployee
) {
  String submissionId = activeSessionId + "-" + String(deviceId) + "-" + String(counter);

  Serial.print("{\"type\":\"submission\",");
  Serial.print("\"session_id\":");     Serial.print(quote(activeSessionId));
  Serial.print(",\"device_id\":");     Serial.print(deviceId);
  Serial.print(",\"submission_id\":"); Serial.print(quote(submissionId));
  Serial.print(",\"timestamp_ms\":");  Serial.print(timestampMs);
  Serial.print(",\"name\":");          Serial.print(quote(name));
  Serial.print(",\"identifier\":");    Serial.print(quote(identifier));
  Serial.print(",\"answers\":{");
  Serial.print("\"innovation\":");     Serial.print(innovation);
  Serial.print(",\"satisfaction\":");  Serial.print(quote(satisfaction ? "yes" : "no"));
  Serial.print(",\"nps\":");           Serial.print(nps);
  Serial.print(",\"bestEmployee\":"); Serial.print(quote(bestEmployee));
  Serial.println("}}");
}
