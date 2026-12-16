#pragma once
// Small JSON reader (enough for the GitHub REST API).
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cstdint>

struct JVal {
  enum T { NUL, BOOL, NUM, STR, ARR, OBJ } t = NUL;
  bool b = false; double n = 0; std::string s;
  std::vector<JVal> a; std::map<std::string, JVal> o;
  const JVal& operator[](const char* k) const { static JVal none; if (t != OBJ) return none; auto it = o.find(k); return it == o.end() ? none : it->second; }
  const JVal& operator[](size_t i) const { static JVal none; return (t == ARR && i < a.size()) ? a[i] : none; }
  size_t size() const { return t == ARR ? a.size() : t == OBJ ? o.size() : 0; }
  std::string str(const char* def = "") const { return t == STR ? s : def; }
  long long num(long long def = 0) const { return t == NUM ? (long long)n : def; }
  bool isNull() const { return t == NUL; }
};

struct JParser {
  const char* p; const char* e; bool ok = true;
  JParser(const std::string& s) : p(s.data()), e(s.data() + s.size()) {}
  void ws() { while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
  static void put(std::string& o, uint32_t c) {
    if (c < 0x80) o += (char)c;
    else if (c < 0x800) { o += (char)(0xC0 | (c >> 6)); o += (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { o += (char)(0xE0 | (c >> 12)); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
    else { o += (char)(0xF0 | (c >> 18)); o += (char)(0x80 | ((c >> 12) & 63)); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
  }
  uint32_t hex4() { if (e - p < 4) { ok = false; return 0; } uint32_t v = 0; for (int i = 0; i < 4; i++) { char c = *p++; v <<= 4; if (c >= '0' && c <= '9') v |= c - '0'; else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10; else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10; else ok = false; } return v; }
  bool str(std::string& o) {
    if (p >= e || *p != '"') return ok = false; p++;
    while (p < e && *p != '"') {
      if (*p == '\\') {
        p++; if (p >= e) return ok = false; char c = *p++;
        switch (c) {
          case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': o += '\b'; break; case 'f': o += '\f'; break;
          case 'u': { uint32_t u = hex4(); if (u >= 0xD800 && u < 0xDC00 && e - p >= 6 && p[0] == '\\' && p[1] == 'u') { p += 2; uint32_t l = hex4(); u = 0x10000 + ((u - 0xD800) << 10) + (l - 0xDC00); } put(o, u); break; }
          default: o += c;
        }
      } else o += *p++;
    }
    if (p >= e) return ok = false; p++; return true;
  }
  bool val(JVal& v, int depth = 0) {
    if (depth > 64) return ok = false;
    ws(); if (p >= e) return ok = false;
    char c = *p;
    if (c == '{') {
      v.t = JVal::OBJ; p++; ws(); if (p < e && *p == '}') { p++; return true; }
      for (;;) { ws(); std::string k; if (!str(k)) return false; ws(); if (p >= e || *p != ':') return ok = false; p++; if (!val(v.o[k], depth + 1)) return false; ws(); if (p < e && *p == ',') { p++; continue; } if (p < e && *p == '}') { p++; return true; } return ok = false; }
    }
    if (c == '[') {
      v.t = JVal::ARR; p++; ws(); if (p < e && *p == ']') { p++; return true; }
      for (;;) { v.a.emplace_back(); if (!val(v.a.back(), depth + 1)) return false; ws(); if (p < e && *p == ',') { p++; continue; } if (p < e && *p == ']') { p++; return true; } return ok = false; }
    }
    if (c == '"') { v.t = JVal::STR; return str(v.s); }
    if (e - p >= 4 && !strncmp(p, "true", 4)) { v.t = JVal::BOOL; v.b = true; p += 4; return true; }
    if (e - p >= 5 && !strncmp(p, "false", 5)) { v.t = JVal::BOOL; p += 5; return true; }
    if (e - p >= 4 && !strncmp(p, "null", 4)) { v.t = JVal::NUL; p += 4; return true; }
    std::string num; while (p < e && (isdigit((unsigned char)*p) || *p == '-' || *p == '+' || *p == '.' || *p == 'e' || *p == 'E')) num += *p++;
    if (num.empty()) return ok = false;
    v.t = JVal::NUM; v.n = strtod(num.c_str(), nullptr); return true;
  }
};
static inline bool parseJson(const std::string& s, JVal& out) { JParser jp(s); return jp.val(out) && jp.ok; }
