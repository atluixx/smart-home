#pragma once
#include <Arduino.h>

inline String urlDecode(const String& s) {
  String out;
  out.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '+') out += ' ';
    else if (c == '%' && i + 2 < s.length()) {
      auto hex = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
        return 0;
      };
      char d = (char)((hex(s[i + 1]) << 4) | hex(s[i + 2]));
      out += d;
      i += 2;
    } else out += c;
  }
  return out;
}

inline String two(int v) {
  return (v < 10 ? "0" : "") + String(v);
}

// uptime seconds -> HH:MM:SS (rolls over after many hours; good enough)
inline String fmtUptime(uint32_t seconds) {
  uint32_t h = seconds / 3600;
  seconds %= 3600;
  uint32_t m = seconds / 60;
  uint32_t s = seconds % 60;
  return two((int)h) + ":" + two((int)m) + ":" + two((int)s);
}
