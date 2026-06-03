#pragma once
#include <Arduino.h>

String jsonEscape(const String& value);
String quote(const String& value);
String boundedString(const char* value, size_t maxLength);
void   copyString(char* dest, size_t destSize, const String& value);

int    findMatchingBrace(const String& text, int start);
String extractValueToken(const String& json, const String& key);
String unquoteJsonString(String token);
String extractStringField(const String& json, const String& key, const String& fallback);
int    extractIntField(const String& json, const String& key, int fallback);
bool   extractBoolField(const String& json, const String& key, bool fallback);
String extractQuestionObject(const String& payload, const String& qid);
void   extractOptionsForQuestion(const String& payload, const String& qid, String* dest, int maxCount);
