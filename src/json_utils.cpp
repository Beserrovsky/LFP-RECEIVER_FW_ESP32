#include "json_utils.h"

String jsonEscape(const String& value) {
  String escaped;
  escaped.reserve(value.length() + 4);
  for (size_t i = 0; i < value.length(); i++) {
    char c = value.charAt(i);
    if      (c == '\\') escaped += "\\\\";
    else if (c == '"')  escaped += "\\\"";
    else if (c == '\n') escaped += "\\n";
    else if (c == '\r') escaped += "\\r";
    else if (c == '\t') escaped += "\\t";
    else                escaped += c;
  }
  return escaped;
}

String quote(const String& value) {
  return "\"" + jsonEscape(value) + "\"";
}

String boundedString(const char* value, size_t maxLength) {
  String result;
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

int findMatchingBrace(const String& text, int start) {
  int depth    = 0;
  bool inString = false;
  bool escaped  = false;

  for (int i = start; i < (int)text.length(); i++) {
    char c = text.charAt(i);
    if (escaped)       { escaped = false; continue; }
    if (c == '\\')     { escaped = true;  continue; }
    if (c == '"')      { inString = !inString; continue; }
    if (inString)        continue;
    if (c == '{' || c == '[') depth++;
    else if (c == '}' || c == ']') {
      if (--depth == 0) return i;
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
  while (start < (int)json.length() &&
         (json.charAt(start) == ' ' || json.charAt(start) == '\t' ||
          json.charAt(start) == '\n' || json.charAt(start) == '\r')) {
    start++;
  }
  if (start >= (int)json.length()) return "";

  char first = json.charAt(start);
  if (first == '"') {
    int end = start + 1;
    bool esc = false;
    while (end < (int)json.length()) {
      char c = json.charAt(end);
      if (esc)        esc = false;
      else if (c == '\\') esc = true;
      else if (c == '"')  break;
      end++;
    }
    return json.substring(start, end + 1);
  }

  if (first == '{' || first == '[') {
    int end = findMatchingBrace(json, start);
    return end >= 0 ? json.substring(start, end + 1) : "";
  }

  int end = start;
  while (end < (int)json.length()) {
    char c = json.charAt(end);
    if (c == ',' || c == '}' || c == ']') break;
    end++;
  }
  return json.substring(start, end);
}

String unquoteJsonString(String token) {
  token.trim();
  if (!token.startsWith("\"")) return token;

  String out;
  bool escaped = false;
  for (int i = 1; i < (int)token.length(); i++) {
    char c = token.charAt(i);
    if (!escaped && c == '"') break;
    if (escaped) {
      if      (c == 'n') out += '\n';
      else if (c == 'r') out += '\r';
      else if (c == 't') out += '\t';
      else               out += c;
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
  if (token == "true")  return true;
  if (token == "false") return false;
  return fallback;
}

String extractQuestionObject(const String& payload, const String& qid) {
  String target = "\"id\":\"" + qid + "\"";
  int idIndex = payload.indexOf(target);
  if (idIndex < 0) {
    target  = "\"id\": \"" + qid + "\"";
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
  String options  = extractValueToken(question, "options");
  if (!options.startsWith("[")) return;

  int count = 0;
  int pos   = 0;
  while (count < maxCount) {
    int quoteStart = options.indexOf('"', pos);
    if (quoteStart < 0) break;

    int quoteEnd = quoteStart + 1;
    bool esc = false;
    while (quoteEnd < (int)options.length()) {
      char c = options.charAt(quoteEnd);
      if (esc)            esc = false;
      else if (c == '\\') esc = true;
      else if (c == '"')  break;
      quoteEnd++;
    }
    if (quoteEnd >= (int)options.length()) break;

    dest[count] = unquoteJsonString(options.substring(quoteStart, quoteEnd + 1));
    count++;
    pos = quoteEnd + 1;
  }
}
