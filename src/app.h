#pragma once
// RepoView: GitHub client for PS4. Platform-independent: input in, requests out, pixels drawn.
#include <string>
#include <vector>
#include <deque>
#include <cstdio>
#include <cmath>
#include "gfx.h"
#include "json.h"

enum Btn : uint32_t { B_UP = 1, B_DOWN = 2, B_LEFT = 4, B_RIGHT = 8, B_CROSS = 16, B_CIRCLE = 32, B_TRI = 64, B_SQUARE = 128, B_L1 = 256, B_R1 = 512, B_OPTIONS = 1024, B_L2 = 2048, B_R2 = 4096 };

// raw: ask GitHub for raw file text. auth: "Bearer ..." or empty. Requests to github.com/login are JSON in/out.
struct Req { int id; std::string method, url, body; bool raw; std::string auth; };
struct Resp { int id; int status; std::string body; std::string err; };

#define VERSION_STR "2.1"
#ifndef RV_CLIENT_ID
#define RV_CLIENT_ID ""
#endif
#ifndef RV_BUILD
#define RV_BUILD 0
#endif

// ---------- small helpers ----------
static std::string urlEnc(const std::string& s, bool keepSlash = false) {
  static const char* hx = "0123456789ABCDEF"; std::string o;
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || (keepSlash && c == '/')) o += (char)c;
    else { o += '%'; o += hx[c >> 4]; o += hx[c & 15]; }
  }
  return o;
}
static std::string jstr(const std::string& s) { // JSON string literal
  std::string o = "\"";
  for (unsigned char c : s) {
    if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t";
    else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; } else o += (char)c;
  }
  return o + "\"";
}
static std::string b64(const std::string& in) {
  static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string o; size_t i = 0;
  for (; i + 2 < in.size(); i += 3) { uint32_t v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8) | (unsigned char)in[i + 2]; o += T[v >> 18]; o += T[(v >> 12) & 63]; o += T[(v >> 6) & 63]; o += T[v & 63]; }
  if (i + 1 == in.size()) { uint32_t v = (unsigned char)in[i] << 16; o += T[v >> 18]; o += T[(v >> 12) & 63]; o += "=="; }
  else if (i + 2 == in.size()) { uint32_t v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8); o += T[v >> 18]; o += T[(v >> 12) & 63]; o += T[(v >> 6) & 63]; o += '='; }
  return o;
}
static std::string kfmt(long long n) {
  char b[32];
  if (n >= 1000000) snprintf(b, sizeof b, "%.1fm", n / 1e6);
  else if (n >= 10000) snprintf(b, sizeof b, "%lldk", n / 1000);
  else if (n >= 1000) snprintf(b, sizeof b, "%.1fk", n / 1e3);
  else snprintf(b, sizeof b, "%lld", n);
  return b;
}
static std::string sizefmt(long long n) { char b[32]; if (n >= (1LL << 30)) snprintf(b, sizeof b, "%.0f GB", n / 1073741824.0); else if (n >= 1 << 20) snprintf(b, sizeof b, "%.1f MB", n / 1048576.0); else if (n >= 1024) snprintf(b, sizeof b, "%.1f KB", n / 1024.0); else snprintf(b, sizeof b, "%lld B", n); return b; }
static std::string trimS(const std::string& s) { size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n"); return a == std::string::npos ? "" : s.substr(a, b - a + 1); }
static std::string datefmt(const std::string& iso) { return iso.size() >= 16 ? iso.substr(0, 10) + " " + iso.substr(11, 5) : iso; }
static long long isoSecs(const std::string& t) { // "2026-12-11T12:03:09Z" -> seconds since epoch (UTC)
  int Y, M, D, h, m, sec; if (t.size() < 19 || sscanf(t.c_str(), "%d-%d-%dT%d:%d:%d", &Y, &M, &D, &h, &m, &sec) != 6) return 0;
  int y = Y - (M <= 2); long long era = (y >= 0 ? y : y - 399) / 400; long long yoe = y - era * 400, doy = (153 * (M + (M > 2 ? -3 : 9)) + 2) / 5 + D - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (era * 146097 + doe - 719468) * 86400 + h * 3600 + m * 60 + sec; }
static std::string durfmt(long long sec) { if (sec < 0) sec = 0; char b[32]; if (sec >= 3600) snprintf(b, sizeof b, "%lldh %lldm", sec / 3600, sec / 60 % 60); else if (sec >= 60) snprintf(b, sizeof b, "%lldm %llds", sec / 60, sec % 60); else snprintf(b, sizeof b, "%llds", sec); return b; }
static std::string itos(long long v) { char b[32]; snprintf(b, sizeof b, "%lld", v); return b; }
static uint32_t langColor(const std::string& l) {
  struct LC { const char* n; uint32_t c; };
  static const LC T[] = { {"C++", RGB(243, 75, 125)}, {"C", RGB(85, 85, 85)}, {"JavaScript", RGB(241, 224, 90)}, {"TypeScript", RGB(49, 120, 198)}, {"Python", RGB(53, 114, 165)},
    {"Java", RGB(176, 114, 25)}, {"Kotlin", RGB(169, 123, 255)}, {"Swift", RGB(240, 81, 56)}, {"Go", RGB(0, 173, 216)}, {"Rust", RGB(222, 165, 132)}, {"C#", RGB(23, 134, 0)},
    {"GDScript", RGB(53, 85, 112)}, {"HTML", RGB(227, 76, 38)}, {"CSS", RGB(86, 61, 124)}, {"Shell", RGB(137, 224, 81)}, {"PHP", RGB(79, 93, 149)}, {"Ruby", RGB(112, 21, 22)}, {"Lua", RGB(0, 0, 128)}, {"Dart", RGB(0, 180, 171)} };
  for (auto& e : T) if (l == e.n) return e.c;
  uint32_t h = 2166136261u; for (char c : l) h = (h ^ (unsigned char)c) * 16777619u;
  return RGB(80 + h % 150, 80 + (h >> 8) % 150, 80 + (h >> 16) % 150);
}
static std::vector<std::string> splitLines(const std::string& body) {
  std::vector<std::string> v; size_t a = 0;
  while (a <= body.size()) { size_t b = body.find('\n', a); if (b == std::string::npos) b = body.size(); std::string l = body.substr(a, b - a); if (!l.empty() && l.back() == '\r') l.pop_back(); v.push_back(l); a = b + 1; }
  return v;
}

// ---------- screens ----------
enum Kind { S_HOME, S_LIST, S_DIR, S_FILE, S_ISSUES, S_RUNS, S_LOGIN, S_BR, S_CM, S_SC, S_SET };
enum FMode { F_FILE, F_README, F_ISSUE, F_RUN };
enum Icon { I_NONE, I_REPO, I_DIR, I_FILE, I_USER, I_SEARCH, I_STAR, I_EDIT, I_BOOK, I_CLOCK, I_LINK, I_ISSUE, I_PLAY, I_PLUS, I_KEY, I_EXIT };
struct Item { std::string title, sub, right, key, lang, sha, repo; int icon = I_NONE; long long size = -1, num = 0; uint32_t color = 0; };
enum LStyle { L_TEXT, L_H1, L_H2, L_H3, L_CODE, L_BULLET, L_RULE, L_QUOTE, L_JOB, L_STAT, L_ART, L_TITLE };
struct Line { int style; std::string s; int no; bool first; };

struct Screen {
  int uid = 0; Kind k = S_HOME; std::string title, crumb;
  std::vector<Item> items; int sel = 0, top = 0;
  int pending = 0; std::string err;
  std::string repo, path, sha;     // S_DIR / S_FILE
  std::string info1, info2, info3; long long openIssues = -1;
  long long nStar = 0, nFork = 0, nWatch = 0; bool priv = false; std::string lc1, lc2, raw3;  // GitHub-style repo header + latest commit + run artifacts
  std::vector<Line> lines; int scroll = 0; bool md = false; int mode = F_FILE; std::string fileMeta;
  // editing (F_FILE)
  bool editing = false, modified = false, trailingNl = true; std::vector<std::string> src; int cur = 0, escroll = 0; float quitArm = 0;
  // issue / run detail
  long long num = 0; std::string state, raw1, raw2; bool closedFilter = false, prs = false, starred = false, watching = false; std::string ref, defBranch; long long zipKB = 0; std::string zipName;
  // login
  std::string deviceCode, userCode, verifyUri; float pollT = 0; int interval = 5;
  float autoT = 0; bool live = false;
  struct Again { std::string method, url, body; int purpose; bool raw; }; std::vector<Again> reqs; // for retry
};

enum KbTarget { K_QUERY, K_LINE, K_COMMIT, K_COMMENT, K_ISSUE_TITLE, K_ISSUE_BODY, K_TOKEN, K_NEWREPO, K_CSEARCH, K_PROFILE };

struct App {
  static const int W = 1920, H = 1080, MX = 110, TOP = 210, BOT = 965;
  Canvas cv; bool dirty = true; float t = 0; bool insecure = false; // set by the platform layer when TLS verification had to be skipped
  std::vector<Screen> st; int uidSeq = 1, reqSeq = 1;
  std::deque<Req> out; struct Pend { int id, uid, purpose; }; std::vector<Pend> pend;
  std::string query = "torvalds", dataDir, token, login, clientId, toast; float toastT = 0;
  std::vector<std::string> history;
  // keyboard
  bool kb = false; int kbLayout = 0, kr = 1, kc = 0, kbTarget = K_QUERY, kbCur = 0, kbScreen = 0; std::string kbText, kbTitle, kbHold; bool kbMulti = false;
  // input repeat
  uint32_t prevHeld = 0; float repT[16] = {0};

  void init(const std::string& dir) {
    cv.init(W, H); dataDir = dir; loadState();
    Screen h; h.k = S_HOME; h.uid = uidSeq++; h.title = "الرئيسية"; st.push_back(h); buildHome();
    if (!token.empty()) request(st[0], "GET", "https://api.github.com/user", "", P_ME);
    if (RV_BUILD > 0) request(st[0], "GET", "https://api.github.com/repos/20091211mn/ps4-github/releases/tags/latest", "", P_UPDATE);
  }
  // ---------- persistence ----------
  std::string readFile(const std::string& p) { std::string s; FILE* f = fopen(p.c_str(), "rb"); if (!f) return s; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); return s; }
  void writeFile(const std::string& p, const std::string& s) { FILE* f = fopen(p.c_str(), "wb"); if (f) { fwrite(s.data(), 1, s.size(), f); fclose(f); } }
  void loadState() {
    token = trimS(readFile(dataDir + "/token.txt"));
    login = trimS(readFile(dataDir + "/login.txt"));
    clientId = trimS(readFile(dataDir + "/client_id.txt")); if (clientId.empty()) clientId = RV_CLIENT_ID;
    std::string h = readFile(dataDir + "/history.txt");
    for (auto& l0 : splitLines(h)) { std::string l = trimS(l0); if (!l.empty() && history.size() < 8) history.push_back(l); }
    std::string q = trimS(readFile(dataDir + "/query.txt")); if (!q.empty()) query = q;
  }
  void saveState() {
    std::string h; for (auto& x : history) h += x + "\n"; writeFile(dataDir + "/history.txt", h);
    writeFile(dataDir + "/query.txt", query);
  }
  void remember(const std::string& key) {
    for (size_t i = 0; i < history.size(); i++) if (history[i] == key) { history.erase(history.begin() + i); break; }
    history.insert(history.begin(), key); if (history.size() > 8) history.resize(8); saveState();
  }
  bool loggedIn() const { return !token.empty(); }
  void logout() { token.clear(); login.clear(); remove((dataDir + "/token.txt").c_str()); remove((dataDir + "/login.txt").c_str()); buildHome(); showToast("تم تسجيل الخروج."); }

  // ---------- networking ----------
  enum Purpose { P_USER, P_SEARCH, P_REPO, P_CONTENTS, P_README, P_FILE, P_ME, P_MYREPOS, P_DEVCODE, P_POLL, P_ISSUES, P_ISSUE, P_COMMENTS,
                 P_NEWISSUE, P_COMMENT, P_ISSUESTATE, P_RUNS, P_JOBS, P_RUN, P_RERUN, P_SAVE, P_LASTC, P_ARTS, P_SETLIST, P_INFO1, P_INFO2, P_PROFSAVE, P_MARKREAD, P_BRANCHES, P_COMMITS, P_COMMIT, P_CSEARCH, P_ZIP, P_ISSTAR, P_ISWATCH, P_STARSET, P_WATCHSET, P_FORK, P_NEWREPO, P_PULLS, P_STARRED, P_ASSIGNED, P_NOTIFS, P_UPDATE };
  static bool isWrite(int p) { return p == P_NEWISSUE || p == P_COMMENT || p == P_ISSUESTATE || p == P_RERUN || p == P_SAVE || p == P_ZIP || p == P_PROFSAVE || p == P_MARKREAD || p == P_STARSET || p == P_WATCHSET || p == P_FORK || p == P_NEWREPO; }
  void request(Screen& s, const std::string& method, const std::string& url, const std::string& body, int purpose, bool raw = false) {
    int id = reqSeq++;
    bool api = url.rfind("https://api.github.com/", 0) == 0;
    out.push_back({id, method, url, body, raw, (api && !token.empty()) ? "Bearer " + token : ""});
    if (method == "GET" && purpose != P_ZIP) { bool known = false; for (auto& q : s.reqs) if (q.url == url) known = true; if (!known) s.reqs.push_back({method, url, body, purpose, raw}); }
    pend.push_back({id, s.uid, purpose}); s.pending++; if (!isWrite(purpose) && purpose != P_POLL) s.err.clear(); dirty = true;
  }
  void get(Screen& s, const std::string& url, int purpose, bool raw = false) { request(s, "GET", url, "", purpose, raw); }
  Screen* byUid(int uid) { for (auto& s : st) if (s.uid == uid) return &s; return nullptr; }
  std::string httpErr(const Resp& r, int purpose) {
    if (!r.err.empty()) return "تعذّر الاتصال بالإنترنت (" + r.err + ")";
    if (r.status == 401) return "انتهت صلاحية تسجيل الدخول. سجّل من جديد.";
    if (isWrite(purpose) && (r.status == 403 || r.status == 404)) return "ما عندكش صلاحية تعدّل في هذا المستودع.";
    if (r.status == 404) return loggedIn() ? "غير موجود. تأكد من الاسم." : "غير موجود (لو المستودع خاص، سجّل الدخول).";
    if (r.status == 403 || r.status == 429) return loggedIn() ? "GitHub رفض الطلب أو وصلت للحد. جرّب بعد شوية." : "وصلت للحد: 60 طلب في الساعة. سجّل الدخول باش يولّي 5000.";
    if (r.status == 409) return "الملف تغيّر من مكان ثاني. حدّث الصفحة وعاود.";
    if (r.status == 422) return "الطلب مرفوض (422).";
    return "خطأ من الخادم (HTTP " + itos(r.status) + ")";
  }
  std::string httpErrD(const Resp& r, int purpose) { // + GitHub's own message and the status code, to make problems diagnosable
    std::string e = httpErr(r, purpose);
    if (r.err.empty()) { std::string m; JVal j; if (parseJson(r.body, j)) m = j["message"].str(); if (m.size() > 70) m.resize(70); e += " [" + itos(r.status) + (m.empty() ? "" : ": " + m) + "]"; }
    return e;
  }
  void onResponse(const Resp& r) {
    dirty = true; int purpose = -1, uid = 0;
    for (size_t i = 0; i < pend.size(); i++) if (pend[i].id == r.id) { purpose = pend[i].purpose; uid = pend[i].uid; pend.erase(pend.begin() + i); break; }
    Screen* s = byUid(uid); if (!s || purpose < 0) return; // screen already closed
    s->pending = std::max(0, s->pending - 1);
    bool ok = r.err.empty() && r.status >= 200 && r.status < 300;
    if (!ok) {
      if (purpose == P_ME && r.status == 401) { logout(); showToast("انتهت صلاحية تسجيل الدخول."); return; }
      if (purpose == P_ME) return;
      if (purpose == P_ISSTAR) { s->starred = false; refreshActions(*s); return; }
      if (purpose == P_ISWATCH) { s->watching = false; refreshActions(*s); return; }
      if (purpose == P_STARSET) { s->starred = !s->starred; s->nStar += s->starred ? 1 : -1; refreshActions(*s); showToast(httpErrD(r, purpose)); return; }
      if (purpose == P_WATCHSET) { s->watching = !s->watching; refreshActions(*s); showToast(httpErrD(r, purpose)); return; }
      if (purpose == P_LASTC || purpose == P_ARTS || purpose == P_UPDATE) return;
      if (purpose == P_README && s->k == S_DIR) return;
      if (purpose == P_RUN || (purpose == P_REPO && s->k == S_RUNS)) return;
      if (isWrite(purpose)) { showToast(httpErrD(r, purpose)); return; }
      s->err = httpErrD(r, purpose); return;
    }
    if (purpose == P_FILE || purpose == P_README) { if (s->k == S_FILE) { s->src = splitLines(r.body); s->trailingNl = !r.body.empty() && r.body.back() == '\n'; if (s->trailingNl) s->src.pop_back(); setFile(*s, r.body); } return; }
    if (purpose == P_ZIP) { if (r.body.size() >= 39u * 1024 * 1024) { showToast("الـ ZIP أكبر من 40 ميغا، ما نقدرش نحمله."); return; } std::string fn = dataDir + "/" + s->zipName; writeFile(fn, r.body); showToast("تم الحفظ: " + fn + " (" + sizefmt((long long)r.body.size()) + ")"); return; }
    if (purpose == P_MARKREAD) { showToast("تم تعليم كل الإشعارات كمقروءة."); return; }
    if (purpose == P_ISSTAR) { s->starred = true; refreshActions(*s); return; }
    if (purpose == P_ISWATCH) { JVal w; s->watching = parseJson(r.body, w) ? w["subscribed"].b : true; refreshActions(*s); return; }
    if (purpose == P_STARSET) { showToast(s->starred ? "تم عمل Star." : "تم إلغاء الـ Star."); return; }
    if (purpose == P_WATCHSET) { showToast(s->watching ? "تم تفعيل المتابعة (Watch)." : "تم إلغاء المتابعة."); return; }
    JVal j; if (!parseJson(r.body, j)) { s->err = "رد غير مفهوم من الخادم."; return; }
    switch (purpose) {
      case P_BRANCHES: {
        s->items.clear();
        for (size_t i = 0; i < j.size(); i++) { Item it; it.icon = I_REPO; it.title = j[i]["name"].str(); it.key = "#br"; bool def = it.title == s->defBranch; bool cur = s->ref.empty() ? def : it.title == s->ref; it.sub = j[i]["commit"]["sha"].str().substr(0, 7); it.right = (cur ? "\xE2\x9C\x93 " : "") + std::string(def ? "default" : j[i]["protected"].b ? "protected" : ""); it.color = cur ? Col::GREEN : 0; s->items.push_back(it); }
        if (s->items.empty()) s->err = "ما فيش فروع."; break; }
      case P_COMMITS: {
        s->items.clear();
        for (size_t i = 0; i < j.size(); i++) { const JVal& e = j[i]; Item it; it.icon = I_EDIT; std::string m = e["commit"]["message"].str(); size_t nl = m.find('\n'); if (nl != std::string::npos) m.resize(nl); it.title = m; it.key = e["sha"].str(); std::string who = e["author"]["login"].str(); if (who.empty()) who = e["commit"]["author"]["name"].str(); it.sub = "@" + who + "  \xC2\xB7  " + datefmt(e["commit"]["author"]["date"].str()); it.right = it.key.substr(0, 7); it.color = Col::YELLOW; s->items.push_back(it); }
        if (s->items.empty()) s->err = "ما فيش commits."; break; }
      case P_COMMIT: {
        std::string t = j["commit"]["message"].str() + "\n\n"; std::string who = j["author"]["login"].str(); if (who.empty()) who = j["commit"]["author"]["name"].str();
        t += "commit " + j["sha"].str() + "\nAuthor: " + who + "\nDate:   " + datefmt(j["commit"]["author"]["date"].str()) + "\n\n";
        t += itos(j["files"].size()) + " files changed, +" + itos(j["stats"]["additions"].num()) + " -" + itos(j["stats"]["deletions"].num()) + "\n\n";
        for (size_t i = 0; i < j["files"].size() && t.size() < 150000; i++) { const JVal& f = j["files"][i]; t += "=== " + f["filename"].str() + "  (" + f["status"].str() + "  +" + itos(f["additions"].num()) + " -" + itos(f["deletions"].num()) + ")\n" + f["patch"].str() + "\n\n"; }
        s->src = splitLines(t); setFile(*s, t); break; }
      case P_CSEARCH: {
        s->items.clear(); const JVal& a = j["items"];
        for (size_t i = 0; i < a.size(); i++) { Item it; it.icon = I_FILE; it.title = a[i]["name"].str(); it.key = a[i]["path"].str(); it.sha = a[i]["sha"].str(); it.sub = a[i]["path"].str(); it.size = 0; it.right = ""; s->items.push_back(it); }
        if (s->items.empty()) s->err = "ما لقينا نتائج."; break; }
      case P_PROFSAVE: { meRaw = r.body; meName = j["name"].str(); showToast("تم حفظ البروفايل."); for (auto& x : st) if (x.k == S_SET && x.state == "profile") buildProfile(x); buildHome(); break; }
      case P_SETLIST: {
        s->items.clear();
        for (size_t i = 0; i < j.size(); i++) { const JVal& e = j[i]; Item it; it.icon = I_USER; it.title = e["login"].str(); it.key = "u:" + it.title; it.sub = e["description"].str(); if (it.sub.empty()) it.sub = e["type"].str(); s->items.push_back(it); }
        if (s->items.empty()) s->err = "ما فيش شيء هنا."; break; }
      case P_INFO1: s->raw1 = r.body; buildInfo(*s); break;
      case P_INFO2: s->raw2 = r.body; buildInfo(*s); break;
      case P_FORK: showToast("تم عمل Fork: " + j["full_name"].str() + " (يجهز خلال ثواني)"); remember("r:" + j["full_name"].str()); break;
      case P_NEWREPO: { std::string fn = j["full_name"].str(); showToast("تم إنشاء " + fn); if (!fn.empty()) openRepo(fn); break; }
      case P_USER: case P_MYREPOS: fillRepos(*s, j); break;
      case P_SEARCH: fillRepos(*s, j["items"]); break;
      case P_REPO: {
        std::string d = j["description"].str(); s->info1 = d.empty() ? "بدون وصف" : d;
        s->nStar = j["stargazers_count"].num(); s->nFork = j["forks_count"].num(); s->nWatch = j["subscribers_count"].num(j["watchers_count"].num()); s->priv = j["private"].b;
        s->openIssues = j["open_issues_count"].num();
        s->info2 = "\xE2\x98\x85 " + kfmt(j["stargazers_count"].num()) + "    forks " + kfmt(j["forks_count"].num()) + "    issues " + kfmt(s->openIssues);
        std::string lang = j["language"].str(); s->info3 = (lang.empty() ? std::string("") : lang + "    ") + "branch: " + (s->ref.empty() ? j["default_branch"].str("main") : s->ref); s->defBranch = j["default_branch"].str("main"); s->zipKB = j["size"].num(0);
        if (j["private"].b) s->info3 += "    خاص";
        if (!j["license"].isNull()) s->info3 += "    " + j["license"]["spdx_id"].str();
        break;
      }
      case P_CONTENTS: fillDir(*s, j); break;
      case P_LASTC: if (j.size()) { std::string a = j[(size_t)0]["author"]["login"].str(); if (a.empty()) a = j[(size_t)0]["commit"]["author"]["name"].str(); std::string m = j[(size_t)0]["commit"]["message"].str(); size_t nl = m.find('\n'); if (nl != std::string::npos) m.resize(nl); s->lc1 = a; s->lc2 = m + "\x01" + datefmt(j[(size_t)0]["commit"]["author"]["date"].str()); } break;
      case P_ARTS: s->raw3 = r.body; buildRun(*s); break;
      case P_STARRED: fillRepos(*s, j); break;
      case P_ASSIGNED: case P_NOTIFS: fillGlobalIssues(*s, j, purpose == P_NOTIFS); break;
      case P_UPDATE: { std::string nm = j["name"].str(); size_t b = nm.find("build "); int n = b == std::string::npos ? 0 : atoi(nm.c_str() + b + 6); if (n > RV_BUILD && RV_BUILD > 0) { updBuild = n; updNotes = j["body"].str(); buildHome(); } break; }
      case P_ME: meRaw = r.body; login = j["login"].str(); meName = j["name"].str(); mePub = j["public_repos"].num(-1) + j["total_private_repos"].num(0); meFol = j["followers"].num(-1); meFing = j["following"].num(-1); writeFile(dataDir + "/login.txt", login); buildHome(); break;
      case P_DEVCODE:
        s->deviceCode = j["device_code"].str(); s->userCode = j["user_code"].str(); s->verifyUri = j["verification_uri"].str("https://github.com/login/device");
        s->interval = (int)std::max(5LL, j["interval"].num(5)); s->pollT = (float)s->interval;
        if (s->deviceCode.empty()) s->err = "GitHub رفض الطلب: " + j["error_description"].str(j["error"].str("?").c_str()) + "";
        break;
      case P_POLL: {
        std::string tok = j["access_token"].str(), e = j["error"].str();
        if (!tok.empty()) {
          token = tok; writeFile(dataDir + "/token.txt", token);
          while (st.size() > 1) st.pop_back(); buildHome(); get(st[0], "https://api.github.com/user", P_ME); showToast("تم تسجيل الدخول."); return;
        }
        if (e == "authorization_pending") s->pollT = (float)s->interval;
        else if (e == "slow_down") { s->interval += 5; s->pollT = (float)s->interval; }
        else if (e == "expired_token") s->err = "انتهى وقت الكود. ارجع وعاود من جديد.";
        else if (e == "access_denied") s->err = "تم رفض تسجيل الدخول.";
        else s->err = "خطأ في تسجيل الدخول: " + e;
        break;
      }
      case P_ISSUES: case P_PULLS: fillIssues(*s, j); break;
      case P_ISSUE: s->raw1 = r.body; s->state = j["state"].str(); buildIssue(*s); break;
      case P_COMMENTS: s->raw2 = r.body; buildIssue(*s); break;
      case P_NEWISSUE: { long long n = j["number"].num(); std::string repo = s->repo; showToast("تم فتح Issue #" + itos(n)); retry(*s); openIssue(repo, n); break; }
      case P_COMMENT: showToast("تم إرسال الرد."); s->raw2.clear(); s->lines.clear(); get(*s, s->reqs.size() > 1 ? s->reqs[1].url : issueUrl(*s) + "/comments?per_page=100", P_COMMENTS); break;
      case P_ISSUESTATE: s->state = j["state"].str(); s->raw1 = r.body; buildIssue(*s); showToast(s->state == "closed" ? "تم قفل الـ Issue." : "تم فتح الـ Issue من جديد."); markIssuesStale(); break;
      case P_RUNS: fillRuns(*s, j); break;
      case P_RUN: s->raw1 = r.body; buildRun(*s); break;
      case P_JOBS: s->raw2 = r.body; buildRun(*s); break;
      case P_RERUN: break;
      case P_SAVE: {
        s->sha = j["content"]["sha"].str(); s->modified = false; s->editing = false;
        std::string body; for (size_t i = 0; i < s->src.size(); i++) { body += s->src[i]; if (i + 1 < s->src.size() || s->trailingNl) body += "\n"; }
        setFile(*s, body); showToast("تم الحفظ (commit)."); markDirStale(s->repo); break;
      }
    }
  }
  void markIssuesStale() { for (auto& x : st) if (x.k == S_ISSUES) x.live = true; }
  void markDirStale(const std::string& repo) { for (auto& x : st) if (x.k == S_DIR && x.repo == repo) x.live = true; }
  void fillRepos(Screen& s, const JVal& arr) {
    s.items.clear();
    for (size_t i = 0; i < arr.size(); i++) {
      const JVal& r = arr[i]; Item it; it.icon = I_REPO; it.key = r["full_name"].str();
      it.title = s.crumb.rfind("@", 0) == 0 ? r["name"].str() : it.key;
      it.sub = r["description"].str(); it.lang = r["language"].str();
      it.right = "\xE2\x98\x85 " + kfmt(r["stargazers_count"].num());
      if (r["private"].b) it.sub = "خاص" + std::string(it.sub.empty() ? "" : "  \xC2\xB7  ") + it.sub;
      if (r["fork"].b) it.sub = "fork" + std::string(it.sub.empty() ? "" : "  \xC2\xB7  ") + it.sub;
      s.items.push_back(it);
    }
    if (s.items.empty()) s.err = "ما فيش مستودعات.";
  }
  void refreshActions(Screen& s) {
    for (auto& it : s.items) {
      if (it.key == "#star") { it.title = s.starred ? "Unstar" : "Star"; it.sub = s.starred ? "You starred this repository" : "Star this repository"; it.color = s.starred ? Col::YELLOW : 0; }
      else if (it.key == "#watch") { it.title = s.watching ? "Unwatch" : "Watch"; it.sub = s.watching ? "You are getting notifications" : "Get notifications about this repository"; }
      else if (it.key == "#fork") { it.title = "Fork"; it.sub = "Create a copy under your account"; }
    }
  }
  void fillDir(Screen& s, const JVal& arr) {
    s.items.clear();
    if (s.path.empty()) {
      Item rd; rd.icon = I_BOOK; rd.title = "README"; rd.key = "#readme"; rd.sub = "اقرأ وصف المشروع (مثل README في GitHub)"; s.items.push_back(rd);
      { Item b; b.icon = I_REPO; b.key = "#branch"; b.title = "Branch"; b.sub = (s.ref.empty() ? s.defBranch : s.ref) + "   (X لتغيير الفرع)"; s.items.push_back(b); Item c; c.icon = I_CLOCK; c.key = "#commits"; c.title = "Commits"; c.sub = "Commit history"; s.items.push_back(c); }
      if (loggedIn()) { const char* ks[3] = {"#star", "#watch", "#fork"}; int ic[3] = {I_STAR, I_USER, I_REPO}; for (int k = 0; k < 3; k++) { Item a; a.icon = ic[k]; a.key = ks[k]; s.items.push_back(a); } refreshActions(s); }
    } else { Item up; up.icon = I_DIR; up.title = ".."; up.key = "#up"; s.items.push_back(up); }
    std::vector<Item> dirs, files;
    for (size_t i = 0; i < arr.size(); i++) {
      const JVal& e = arr[i]; Item it; it.title = e["name"].str(); it.key = e["path"].str(); it.sha = e["sha"].str(); std::string ty = e["type"].str();
      if (ty == "dir") { it.icon = I_DIR; dirs.push_back(it); }
      else if (ty == "submodule" || ty == "symlink") { it.icon = I_LINK; it.right = ty; files.push_back(it); }
      else { it.icon = I_FILE; it.size = e["size"].num(); it.right = sizefmt(it.size); it.sub = e["download_url"].str(); files.push_back(it); }
    }
    auto byName = [](const Item& a, const Item& b) { std::string x = a.title, y = b.title; for (auto& c : x) c = tolower(c); for (auto& c : y) c = tolower(c); return x < y; };
    std::sort(dirs.begin(), dirs.end(), byName); std::sort(files.begin(), files.end(), byName);
    for (auto& d : dirs) s.items.push_back(d); for (auto& f : files) s.items.push_back(f);
    if (s.path.empty()) { Item a; a.icon = I_SEARCH; a.key = "#csearch"; a.title = "Search code"; a.sub = "Search inside this repository"; s.items.push_back(a); Item z; z.icon = I_FILE; z.key = "#zip"; z.title = "Download ZIP"; z.sub = "Save to /data/repoview/ on the PS4"; s.items.push_back(z); }
    s.sel = std::min(s.sel, (int)s.items.size() - 1);
  }
  void fillIssues(Screen& s, const JVal& arr) {
    s.items.clear();
    if (loggedIn() && !s.prs) { Item n; n.icon = I_PLUS; n.title = "Issue جديد"; n.key = "#new"; n.sub = "اكتب عنوان ووصف"; n.color = Col::GREEN; s.items.push_back(n); }
    for (size_t i = 0; i < arr.size(); i++) {
      const JVal& e = arr[i]; if (!s.prs && !e["pull_request"].isNull()) continue;
      Item it; it.icon = I_ISSUE; it.num = e["number"].num(); it.title = "#" + itos(it.num) + "  " + e["title"].str(); it.key = "#issue";
      it.sub = "@" + e["user"]["login"].str() + "  \xC2\xB7  " + datefmt(e["created_at"].str()) + "  \xC2\xB7  " + itos(e["comments"].num()) + " رد";
      bool open = e["state"].str() == "open"; it.right = open ? "مفتوح" : "مقفول"; it.color = open ? Col::GREEN : Col::PURPLE;
      if (s.prs) {
        bool merged = !e["merged_at"].isNull() && !e["merged_at"].str().empty(), draft = e["draft"].b;
        it.sub = "@" + e["user"]["login"].str() + "  \xC2\xB7  " + e["head"]["ref"].str() + " \xE2\x86\x92 " + e["base"]["ref"].str() + "  \xC2\xB7  " + datefmt(e["created_at"].str());
        it.right = merged ? "Merged" : draft ? "Draft" : open ? "Open" : "Closed"; it.color = merged ? Col::PURPLE : draft ? Col::MUTED : open ? Col::GREEN : RGB(248, 81, 73);
      }
      s.items.push_back(it);
    }
    if (s.items.size() <= (loggedIn() && !s.prs ? 1u : 0u)) s.err = s.prs ? (s.closedFilter ? "ما فيش Pull requests مقفولة." : "ما فيش Pull requests مفتوحة.") : s.closedFilter ? "ما فيش Issues مقفولة." : "ما فيش Issues مفتوحة.";
    s.sel = std::min(s.sel, std::max(0, (int)s.items.size() - 1));
  }
  void fillGlobalIssues(Screen& s, const JVal& arr, bool notifs) {
    s.items.clear();
    for (size_t i = 0; i < arr.size(); i++) {
      const JVal& e = arr[i]; Item it; it.icon = I_ISSUE;
      if (notifs) {
        std::string ty = e["subject"]["type"].str(), u = e["subject"]["url"].str(); size_t sl = u.rfind('/'); it.num = sl == std::string::npos ? 0 : atoll(u.c_str() + sl + 1);
        it.repo = e["repository"]["full_name"].str(); it.title = e["subject"]["title"].str(); it.key = (ty == "Issue" || ty == "PullRequest") && it.num ? "#issue" : "#none";
        it.sub = it.repo + "  \xC2\xB7  " + ty + "  \xC2\xB7  " + datefmt(e["updated_at"].str()); if (e["unread"].b) { it.right = "\xE2\x97\x8F"; it.color = Col::ACCENT; }
      } else {
        it.num = e["number"].num(); it.repo = e["repository"]["full_name"].str(); it.title = e["title"].str(); it.key = "#issue";
        bool pr = !e["pull_request"].isNull(); it.sub = it.repo + "  \xC2\xB7  #" + itos(it.num) + "  \xC2\xB7  " + datefmt(e["created_at"].str()); it.right = pr ? "PR" : "Open"; it.color = pr ? Col::PURPLE : Col::GREEN;
      }
      s.items.push_back(it);
    }
    if (s.items.empty()) s.err = notifs ? "No notifications." : "Nothing assigned to you.";
  }
  static void runStatus(const JVal& e, std::string& txt, uint32_t& col, bool& live) {
    std::string stt = e["status"].str(), c = e["conclusion"].str(); live = false;
    if (stt != "completed") { live = true; txt = stt == "queued" || stt == "waiting" || stt == "pending" ? "في الانتظار" : "يشتغل..."; col = Col::YELLOW; return; }
    if (c == "success") { txt = "\xE2\x9C\x93 نجح"; col = Col::GREEN; }
    else if (c == "failure" || c == "timed_out" || c == "startup_failure") { txt = "\xE2\x9C\x97 فشل"; col = Col::RED; }
    else if (c == "cancelled") { txt = "ملغي"; col = Col::MUTED; }
    else if (c == "skipped") { txt = "متخطّى"; col = Col::MUTED; }
    else { txt = c; col = Col::MUTED; }
  }
  void fillRuns(Screen& s, const JVal& j) {
    const JVal& arr = j["workflow_runs"]; s.items.clear(); s.live = false;
    for (size_t i = 0; i < arr.size(); i++) {
      const JVal& e = arr[i]; Item it; it.icon = I_PLAY; it.num = e["id"].num(); it.key = "#run";
      it.title = e["display_title"].str(e["name"].str().c_str());
      it.sub = e["name"].str() + "  \xC2\xB7  " + e["head_branch"].str() + "  \xC2\xB7  " + e["event"].str() + "  \xC2\xB7  " + datefmt(e["created_at"].str()) + "  \xC2\xB7  #" + itos(e["run_number"].num());
      bool lv; runStatus(e, it.right, it.color, lv); if (lv) s.live = true;
      it.lang = e["conclusion"].str(); // reused: tells rerun which endpoint
      s.items.push_back(it);
    }
    if (s.items.empty()) s.err = "ما فيش Actions في هذا المستودع.";
    s.autoT = 12; s.sel = std::min(s.sel, std::max(0, (int)s.items.size() - 1));
  }
  std::string issueUrl(const Screen& s) { return "https://api.github.com/repos/" + s.repo + "/issues/" + itos(s.num); }
  void buildIssue(Screen& s) {
    if (s.raw1.empty()) return;
    JVal j; parseJson(s.raw1, j);
    std::string md = "# " + j["title"].str() + "\n> " + std::string(j["state"].str() == "open" ? "الحالة: مفتوح" : "الحالة: مقفول") + "\n> @" + j["user"]["login"].str() + "  \xC2\xB7  " + datefmt(j["created_at"].str()) + "\n\n";
    std::string body = j["body"].str(); md += body.empty() ? "(بدون وصف)\n" : body + "\n";
    if (!s.raw2.empty()) {
      JVal c; parseJson(s.raw2, c);
      for (size_t i = 0; i < c.size(); i++) md += "\n---\n## @" + c[i]["user"]["login"].str() + "  \xC2\xB7  " + datefmt(c[i]["created_at"].str()) + "\n" + c[i]["body"].str() + "\n";
      if (!c.size()) md += "\n---\n> ما فيش ردود.\n";
    }
    int keep = s.scroll; setFile(s, md); s.scroll = std::min(keep, std::max(0, (int)s.lines.size() - fileRows()));
    s.title = "Issue #" + itos(s.num);
  }
  static int stateOf(const JVal& e) { // 0 ok, 1 fail, 2 running, 3 skipped/cancelled/unknown
    std::string stt = e["status"].str(), c = e["conclusion"].str();
    if (stt != "completed") return 2; if (c == "success") return 0; if (c == "failure" || c == "timed_out" || c == "startup_failure") return 1; return 3;
  }
  void buildRun(Screen& s) {
    if (s.raw1.empty() || s.raw2.empty()) return;
    JVal r, jj, ar; parseJson(s.raw1, r); parseJson(s.raw2, jj); bool haveArt = !s.raw3.empty() && parseJson(s.raw3, ar);
    std::string t0; uint32_t c0; bool lv; runStatus(r, t0, c0, lv); s.live = lv; s.state = r["conclusion"].str();
    int rs = stateOf(r); std::vector<Line>& L = s.lines; L.clear();
    auto add = [&](int style, const std::string& txt, int no) { L.push_back({style, txt, no, true}); };
    add(L_TITLE, r["display_title"].str(r["name"].str().c_str()) + "\x01#" + itos(r["run_number"].num()), rs);
    add(L_TEXT, "", 0);
    std::string who = r["actor"]["login"].str(r["triggering_actor"]["login"].str().c_str()), sha = r["head_sha"].str(); if (sha.size() > 7) sha.resize(7);
    add(L_STAT, "Triggered\x01" + (who.empty() ? "" : "@" + who + "  ") + r["event"].str() + "  \xC2\xB7  " + sha + "  \xC2\xB7  " + r["head_branch"].str() + "  \xC2\xB7  " + datefmt(r["created_at"].str()), 0);
    static const char* NAMES[] = {"Success", "Failure", "In progress", ""}; std::string stName = rs == 3 ? (s.state.empty() ? "-" : s.state) : NAMES[rs]; if (rs == 3) { if (!stName.empty()) stName[0] = toupper(stName[0]); }
    add(L_STAT, "Status\x01" + stName, rs == 0 ? 1 : rs == 1 ? 2 : rs == 2 ? 3 : 4);
    long long d0 = isoSecs(r["run_started_at"].str(r["created_at"].str().c_str())), d1 = isoSecs(r["updated_at"].str()); if (d0 && d1) add(L_STAT, "Total duration\x01" + durfmt(d1 - d0), 0);
    if (haveArt) add(L_STAT, "Artifacts\x01" + itos(ar["total_count"].num((long long)ar["artifacts"].size())), 0);
    add(L_RULE, "", 0);
    const JVal& jobs = jj["jobs"]; add(L_H2, "Jobs", 0);
    for (size_t i = 0; i < jobs.size(); i++) {
      int js = stateOf(jobs[i]); long long a0 = isoSecs(jobs[i]["started_at"].str()), a1 = isoSecs(jobs[i]["completed_at"].str());
      add(L_JOB, jobs[i]["name"].str() + "\x01" + (a0 && a1 ? durfmt(a1 - a0) : js == 2 ? "..." : ""), js);
      if (js != 0) { const JVal& steps = jobs[i]["steps"]; for (size_t k = 0; k < steps.size(); k++) { int ss = stateOf(steps[k]); if (ss == 0) continue; add(L_BULLET, steps[k]["name"].str() + (ss == 1 ? "   \xE2\x9C\x97" : ss == 2 ? "   ..." : "   (skipped)"), ss); } }
    }
    if (!jobs.size()) add(L_QUOTE, "No jobs.", 0);
    if (haveArt && ar["artifacts"].size()) {
      add(L_TEXT, "", 0); add(L_H2, "Artifacts", 0);
      for (size_t i = 0; i < ar["artifacts"].size(); i++) { const JVal& a = ar["artifacts"][i]; add(L_ART, a["name"].str() + "\x01" + sizefmt(a["size_in_bytes"].num()) + (a["expired"].b ? "  (expired)" : ""), 0); }
    }
    int keep = s.scroll; s.scroll = std::min(keep, std::max(0, (int)s.lines.size() - fileRows()));
    s.autoT = 10;
  }
  // text -> display lines (markdown-lite for .md, numbered code otherwise)
  void setFile(Screen& s, const std::string& body) {
    s.lines.clear(); s.scroll = 0;
    size_t probe = std::min<size_t>(body.size(), 8000);
    if (memchr(body.data(), 0, probe)) { s.err = "هذا ملف ثنائي (صورة أو برنامج) وما ينعرضش كنص."; return; }
    const int textW = W - 2 * MX - 60, codeW = W - 2 * MX - 150;
    bool inCode = false; int no = 0; size_t a = 0;
    size_t endAt = body.size(); if (endAt && body[endAt - 1] == '\n') endAt--;
    while (a <= endAt) {
      size_t b = body.find('\n', a); if (b == std::string::npos || b > endAt) b = endAt;
      std::string l = body.substr(a, b - a); if (!l.empty() && l.back() == '\r') l.pop_back();
      std::string ex; for (char c : l) { if (c == '\t') ex += "    "; else ex += c; } l = ex; no++;
      if (!s.md) {
        bool first = true; for (auto& piece : wrapLine(FONT_C, l, codeW)) { s.lines.push_back({L_CODE, piece, no, first}); first = false; }
      } else {
        std::string tl = trimS(l);
        if (tl.rfind("```", 0) == 0) { inCode = !inCode; a = b + 1; if (b >= endAt) break; continue; }
        int style = L_TEXT; std::string txt = l; const FFont* f = &FONT_S;
        if (inCode) { style = L_CODE; f = &FONT_C; }
        else if (tl.rfind("### ", 0) == 0 || tl.rfind("#### ", 0) == 0) { style = L_H3; txt = trimS(tl.substr(tl.find(' '))); f = &FONT_M; }
        else if (tl.rfind("## ", 0) == 0) { style = L_H2; txt = trimS(tl.substr(3)); f = &FONT_M; }
        else if (tl.rfind("# ", 0) == 0) { style = L_H1; txt = trimS(tl.substr(2)); f = &FONT_L; }
        else if (tl == "---" || tl == "***" || tl == "___") style = L_RULE;
        else if (tl.rfind("- ", 0) == 0 || tl.rfind("* ", 0) == 0) { style = L_BULLET; txt = trimS(tl.substr(2)); }
        else if (tl.rfind("> ", 0) == 0) { style = L_QUOTE; txt = trimS(tl.substr(2)); }
        else txt = tl;
        if (style != L_CODE) txt = stripMd(txt);
        if (style == L_RULE || txt.empty()) s.lines.push_back({style == L_RULE ? L_RULE : L_TEXT, "", no, true});
        else { bool first = true; for (auto& piece : wrapLine(*f, txt, style == L_CODE ? codeW : textW - (style == L_BULLET || style == L_QUOTE ? 50 : 0))) { s.lines.push_back({style, piece, no, first}); first = false; } }
      }
      a = b + 1; if (b >= endAt) break;
    }
    while (!s.lines.empty() && s.lines.back().s.empty() && s.lines.back().style == L_TEXT) s.lines.pop_back();
    s.fileMeta = sizefmt((long long)body.size());
  }
  static std::string stripMd(const std::string& in) {
    std::string o; for (size_t i = 0; i < in.size(); i++) {
      char c = in[i];
      if (c == '*' || c == '`') continue;
      if (c == '!' && i + 1 < in.size() && in[i + 1] == '[') continue;
      if (c == '[') { size_t e = in.find("](", i); size_t z = e == std::string::npos ? e : in.find(')', e); if (z != std::string::npos) { o += in.substr(i + 1, e - i - 1); i = z; continue; } }
      if (c == '|') { o += "  "; continue; }
      if (c == '<') { size_t z = in.find('>', i); if (z != std::string::npos && z - i < 80) { i = z; continue; } }
      o += c;
    }
    return o;
  }

  // ---------- navigation ----------
  void buildHome() {
    Screen& h = st[0]; h.items.clear();
    auto add = [&](int icon, const std::string& t, const std::string& sub, const std::string& key, const std::string& right = "") { Item it; it.icon = icon; it.title = t; it.sub = sub; it.key = key; it.right = right; h.items.push_back(it); };
    auto hdr = [&](const std::string& t) { add(I_NONE, t, "", "#hdr"); };
    add(I_SEARCH, query.empty() ? "" : query, "", "#edit");
    if (updBuild > RV_BUILD) { add(I_PLUS, "Update available: build " + itos(updBuild), "You have build " + itos(RV_BUILD) + "  \xC2\xB7  press X for details", "#update"); h.items.back().color = Col::GREEN; }
    if (loggedIn()) {
      hdr("MY WORK");
      add(I_ISSUE, "Issues", "Assigned to you", "#issues");
      add(I_REPO, "Repositories", login.empty() ? "All your repositories, including private" : "@" + login, "#mine", mePub >= 0 ? kfmt(mePub) : "");
      add(I_PLUS, "New repository", "Create an empty repository", "#newrepo"); h.items.back().color = Col::GREEN;
      add(I_STAR, "Starred", "Repositories you starred", "#starred");
      add(I_CLOCK, "Notifications", "Your inbox", "#notifs");
    } else {
      hdr("SIGN IN");
      add(I_KEY, "Sign in with GitHub", "Device code: enter a code on your phone", "#login"); h.items.back().color = Col::GREEN;
      add(I_KEY, "Sign in with a token", "Paste a personal access token (ghp_...)", "#token");
    }
    hdr("EXPLORE");
    add(I_SEARCH, "Search repositories", "Search all of GitHub", "#search");
    add(I_STAR, "Most starred", "Popular projects", "#popular");
    add(I_USER, "Open a user", "Show all of an account's repositories", "#user");
    add(I_REPO, "Open a repository", "Type it like user/repo", "#repo");
    if (!history.empty()) hdr("RECENT");
    for (auto& k : history) { Item it; it.icon = k.rfind("u:", 0) == 0 ? I_USER : I_REPO; it.title = k.substr(2); it.key = k; it.sub = k.rfind("u:", 0) == 0 ? "User" : "Repository"; h.items.push_back(it); }
    hdr("ACCOUNT"); add(I_EDIT, "Settings", "Profile, account, notifications, keys and more", "#settings");
    if (loggedIn()) add(I_EXIT, "Sign out", login.empty() ? "" : "@" + login, "#logout");
    if (h.items[h.sel < (int)h.items.size() ? h.sel : 0].key == "#hdr") h.sel = 0;
    h.sel = std::min(h.sel, (int)h.items.size() - 1);
  }
  int homeFixed = 1 << 20;
  std::string meRaw, meName; long long mePub = -1, meFol = -1, meFing = -1; int updBuild = 0; std::string updNotes;
  Screen& push(Kind k, const std::string& title, const std::string& crumb) { Screen s; s.k = k; s.uid = uidSeq++; s.title = title; s.crumb = crumb; st.push_back(s); dirty = true; return st.back(); }
  void openUser(std::string u) { remember("u:" + u); Screen& s = push(S_LIST, "مستودعات " + u, "@" + u); get(s, "https://api.github.com/users/" + urlEnc(u) + "/repos?sort=updated&per_page=100", P_USER); }
  void openMine() { Screen& s = push(S_LIST, "مستودعاتي", "@" + login); get(s, "https://api.github.com/user/repos?sort=updated&per_page=100&affiliation=owner,collaborator", P_MYREPOS); }
  void openSearch(std::string q, bool popular) {
    Screen& s = push(S_LIST, popular ? "الأكثر نجوماً" : "نتائج البحث: " + q, popular ? "" : "بحث في GitHub");
    std::string url = popular ? "https://api.github.com/search/repositories?q=stars:%3E100000&sort=stars&order=desc&per_page=30" : "https://api.github.com/search/repositories?q=" + urlEnc(q) + "&per_page=30";
    get(s, url, P_SEARCH);
  }
  void openRepo(std::string full, const std::string& path = "", const std::string& ref = "") {
    if (path.empty()) remember("r:" + full);
    Screen& s = push(S_DIR, full, path.empty() ? full : full + "/" + path); s.repo = full; s.path = path; s.ref = ref;
    if (path.empty()) { get(s, "https://api.github.com/repos/" + full, P_REPO); get(s, "https://api.github.com/repos/" + full + "/commits?per_page=1" + (ref.empty() ? "" : "&sha=" + urlEnc(ref)), P_LASTC);
      if (loggedIn()) { get(s, "https://api.github.com/user/starred/" + full, P_ISSTAR); get(s, "https://api.github.com/repos/" + full + "/subscription", P_ISWATCH); } }
    else { Screen* root = nullptr; for (auto& x : st) if (x.k == S_DIR && x.repo == full && x.path.empty()) root = &x; if (root) { s.info1 = root->info1; s.info2 = root->info2; s.info3 = root->info3; s.defBranch = root->defBranch; } }
    get(s, "https://api.github.com/repos/" + full + "/contents/" + urlEnc(path, true) + (ref.empty() ? "" : "?ref=" + urlEnc(ref)), P_CONTENTS);
  }
  static bool isMd(const std::string& n) { std::string l = n; for (auto& c : l) c = tolower(c); return l.size() > 3 && (l.substr(l.size() - 3) == ".md" || (l.size() > 9 && l.substr(l.size() - 9) == ".markdown")); }
  void openFile(std::string repo, const Item& it, const std::string& ref = "") {
    if (it.size > 3 * 1024 * 1024) { showToast("الملف كبير بزاف (أكثر من 3 ميغا)."); return; }
    if (it.sub.empty()) { showToast("ما فيش رابط لهذا الملف."); return; }
    Screen& s = push(S_FILE, it.title, repo + "/" + it.key); s.repo = repo; s.path = it.key; s.sha = it.sha; s.md = isMd(it.title); s.mode = F_FILE; s.ref = ref;
    // private repos: raw.githubusercontent needs a token, the contents API works for both
    get(s, "https://api.github.com/repos/" + repo + "/contents/" + urlEnc(it.key, true) + (ref.empty() ? "" : "?ref=" + urlEnc(ref)), P_FILE, true);
  }
  // ---------- Settings (same order as github.com/settings) ----------
  void showText(const std::string& title, const std::string& crumb, const std::string& text) { Screen& n = push(S_FILE, title, crumb); n.md = true; n.mode = F_FILE; n.src = splitLines(text); setFile(n, text); }
  JVal meJson() { JVal j; if (!meRaw.empty()) parseJson(meRaw, j); return j; }
  static std::string yn(bool b) { return b ? "Yes" : "No"; }
  std::string maskedToken() { if (token.size() < 8) return token.empty() ? "(none)" : "****"; return token.substr(0, 4) + "..." + token.substr(token.size() - 4); }
  void buildProfile(Screen& n) {
    JVal j = meJson(); n.items.clear();
    struct F { const char* k; const char* label; const char* key; } fs[] = { {"name", "Name", "name"}, {"bio", "Bio", "bio"}, {"company", "Company", "company"}, {"location", "Location", "location"}, {"blog", "Website", "blog"} };
    for (auto& f : fs) { Item it; it.icon = I_EDIT; it.title = f.label; it.key = std::string("#f:") + f.k; it.sub = j[f.key].str(); if (it.sub.empty()) it.sub = "(not set)  X to edit"; n.items.push_back(it); }
    Item u; u.icon = I_USER; u.title = "Username"; u.key = "#none"; u.sub = "@" + login + "  (cannot be changed here)"; n.items.push_back(u);
  }
  void buildInfo(Screen& n) {
    std::string t; JVal a, b;
    if (n.state == "emails") {
      t = "# Emails\n\n"; if (parseJson(n.raw1, a)) { for (size_t i = 0; i < a.size(); i++) t += "- " + a[i]["email"].str() + "   " + (a[i]["primary"].b ? "[Primary] " : "") + (a[i]["verified"].b ? "[Verified] " : "[Unverified] ") + (a[i]["visibility"].isNull() ? "" : "(" + a[i]["visibility"].str() + ")") + "\n"; if (!a.size()) t += "No emails.\n"; }
      t += "\n> Needs the user:email permission on your token. Manage emails on github.com.\n";
    } else if (n.state == "keys") {
      t = "# SSH keys\n\n"; if (parseJson(n.raw1, a)) { for (size_t i = 0; i < a.size(); i++) t += "- " + a[i]["title"].str() + "   " + a[i]["key"].str().substr(0, 30) + "...\n"; if (!a.size()) t += "No SSH keys.\n"; }
      t += "\n# GPG keys\n\n"; if (!n.raw2.empty() && parseJson(n.raw2, b)) { for (size_t i = 0; i < b.size(); i++) t += "- " + b[i]["key_id"].str() + "   " + (b[i]["emails"].size() ? b[i]["emails"][(size_t)0]["email"].str() : "") + "\n"; if (!b.size()) t += "No GPG keys.\n"; }
      t += "\n> Adding keys is done on github.com.\n";
    }
    n.src = splitLines(t); setFile(n, t);
  }
  void openSettings() {
    Screen& n = push(S_SET, "Settings", loggedIn() ? "@" + login : "RepoView");
    n.state = "root"; auto add = [&](int ic, const std::string& t, const std::string& sub, const std::string& key) { Item it; it.icon = ic; it.title = t; it.sub = sub; it.key = key; n.items.push_back(it); };
    if (loggedIn()) {
      add(I_USER, "Public profile", "Name, bio, company, location, website", "#set:profile");
      add(I_KEY, "Account", "Username, plan and account details", "#set:account");
      add(I_EDIT, "Appearance", "Theme and display", "#set:appearance");
      add(I_CLOCK, "Notifications", "Inbox and mark all as read", "#set:notif");
      add(I_FILE, "Billing and plans", "Plan, private repositories, storage", "#set:billing");
      add(I_BOOK, "Emails", "Your email addresses", "#set:emails");
      add(I_KEY, "Password and authentication", "Two-factor status and tokens", "#set:auth");
      add(I_KEY, "SSH and GPG keys", "Keys added to your account", "#set:keys");
      add(I_USER, "Organizations", "Organizations you belong to", "#set:orgs");
      add(I_REPO, "Repositories", "All your repositories", "#set:repos");
      add(I_LINK, "Developer settings", "Personal access token", "#set:dev");
    } else add(I_KEY, "Sign in with a token", "Paste a personal access token", "#token");
    add(I_ISSUE, "About RepoView", "Version " VERSION_STR " and build", "#set:about");
    if (loggedIn()) { add(I_EXIT, "Sign out", "@" + login, "#logout"); }
  }
  void activateSetting(Screen& s, const Item& it) {
    const std::string& k = it.key;
    if (k == "#logout") { logout(); while (st.size() > 1) st.pop_back(); return; }
    if (k == "#token") { openKb(K_TOKEN, "اكتب التوكن الشخصي", "", false); return; }
    if (k.rfind("#f:", 0) == 0) { std::string f = k.substr(3); kbHold = f; JVal j = meJson(); openKb(K_PROFILE, "Edit " + it.title, j[f.c_str()].str(), f == "bio"); return; }
    if (k == "#none" || k.rfind("#set:", 0) != 0) { if (k.rfind("u:", 0) == 0) openUser(k.substr(2)); else if (k == "#markread") request(s, "PUT", "https://api.github.com/notifications", "{}", P_MARKREAD); else if (k == "#notifs") { Screen& n = push(S_ISSUES, "Notifications", "Inbox"); get(n, "https://api.github.com/notifications?per_page=50", P_NOTIFS); } else if (k == "#changetoken") openKb(K_TOKEN, "اكتب التوكن الجديد", "", false); else if (k == "#signout") { logout(); while (st.size() > 1) st.pop_back(); } return; }
    std::string w = k.substr(5); JVal j = meJson();
    if (w == "profile") { Screen& n = push(S_SET, "Public profile", "@" + login); n.state = "profile"; buildProfile(n); return; }
    if (w == "account") {
      std::string t = "# Account\n\n- Username: @" + login + "\n- Name: " + j["name"].str() + "\n- Type: " + j["type"].str() + "\n- Member since: " + datefmt(j["created_at"].str()) + "\n- Plan: " + j["plan"]["name"].str() + "\n- Public repositories: " + itos(j["public_repos"].num()) + "\n- Followers: " + itos(j["followers"].num()) + "   Following: " + itos(j["following"].num()) + "\n- Profile: github.com/" + login + "\n\n> Changing the username, transferring or deleting the account is done on github.com.\n";
      showText("Account", "@" + login, t); return;
    }
    if (w == "appearance") { showText("Appearance", "RepoView", "# Appearance\n\n- Theme: Dark (GitHub dark default)\n- Layout: 1920x1080 TV, controller navigation\n- Text direction: automatic (Arabic right-to-left, English left-to-right)\n\n> RepoView uses the dark theme on PS4. More themes are not available yet.\n"); return; }
    if (w == "notif") { Screen& n = push(S_SET, "Notifications", "@" + login); n.state = "notif"; Item a; a.icon = I_CLOCK; a.title = "Inbox"; a.sub = "Your notifications"; a.key = "#notifs"; n.items.push_back(a); Item b; b.icon = I_PLUS; b.title = "Mark all as read"; b.sub = "Clear every unread notification"; b.key = "#markread"; n.items.push_back(b); return; }
    if (w == "billing") {
      std::string t = "# Billing and plans\n\n- Current plan: " + j["plan"]["name"].str() + "\n- Private repositories: " + itos(j["owned_private_repos"].num()) + " of " + itos(j["plan"]["private_repos"].num()) + "\n- Storage used: " + sizefmt(j["disk_usage"].num() * 1024) + " of " + sizefmt(j["plan"]["space"].num() * 1024) + "\n- Collaborators allowed: " + itos(j["plan"]["collaborators"].num()) + "\n\n> Payments and plan changes are done on github.com.\n";
      showText("Billing and plans", "@" + login, t); return;
    }
    if (w == "emails") { Screen& n = push(S_FILE, "Emails", "@" + login); n.md = true; n.mode = F_FILE; n.state = "emails"; get(n, "https://api.github.com/user/emails", P_INFO1); return; }
    if (w == "auth") {
      std::string t = "# Password and authentication\n\n- Two-factor authentication: " + (j["two_factor_authentication"].t == JVal::BOOL ? yn(j["two_factor_authentication"].b) : std::string("unknown")) + "\n- Signed in on PS4 with: personal access token (" + maskedToken() + ")\n\n> Passwords and two-factor are changed on github.com. GitHub does not accept email and password in apps.\n";
      showText("Password and authentication", "@" + login, t); return;
    }
    if (w == "keys") { Screen& n = push(S_FILE, "SSH and GPG keys", "@" + login); n.md = true; n.mode = F_FILE; n.state = "keys"; get(n, "https://api.github.com/user/keys", P_INFO1); get(n, "https://api.github.com/user/gpg_keys", P_INFO2); return; }
    if (w == "orgs") { Screen& n = push(S_SET, "Organizations", "@" + login); n.state = "orgs"; get(n, "https://api.github.com/user/orgs", P_SETLIST); return; }
    if (w == "repos") { openMine(); return; }
    if (w == "dev") {
      Screen& n = push(S_SET, "Developer settings", "Personal access token"); n.state = "dev";
      Item a; a.icon = I_KEY; a.title = "Personal access token"; a.sub = maskedToken() + "   (stored on this PS4)"; a.key = "#none"; n.items.push_back(a);
      Item b; b.icon = I_EDIT; b.title = "Change token"; b.sub = "Paste a new token"; b.key = "#changetoken"; n.items.push_back(b);
      Item c; c.icon = I_EXIT; c.title = "Remove token and sign out"; c.sub = "Deletes token.txt from this PS4"; c.key = "#signout"; n.items.push_back(c);
      Item d; d.icon = I_LINK; d.title = "OAuth app (device code login)"; d.sub = clientId.empty() ? "Not configured" : "Client ID " + clientId; d.key = "#none"; n.items.push_back(d); return;
    }
    if (w == "about") { std::string t = std::string("# RepoView\n\n- Version: ") + VERSION_STR + "\n- Build: " + (RV_BUILD > 0 ? itos(RV_BUILD) : std::string("dev")) + "\n- Data folder: " + dataDir + "\n- Rate limit: " + (loggedIn() ? "5000" : "60") + " requests per hour\n- Source: github.com/20091211mn/ps4-github\n\n> A native GitHub client for PS4. It uses the real GitHub API, so everything you change here shows up in the GitHub app.\n"; if (updBuild > RV_BUILD) t += "\n## Update available: build " + itos(updBuild) + "\n"; showText("About RepoView", "RepoView", t); return; }
  }
  void openBranches(Screen& d) { std::string repo = d.repo; std::string db = d.defBranch, rf = d.ref; Screen& n = push(S_BR, "Branches", repo); n.repo = repo; n.defBranch = db; n.ref = rf; get(n, "https://api.github.com/repos/" + repo + "/branches?per_page=100", P_BRANCHES); }
  void openCommits(Screen& d) { std::string repo = d.repo; Screen& n = push(S_CM, "Commits", repo + (d.ref.empty() ? "" : "  @" + d.ref)); n.repo = repo; get(n, "https://api.github.com/repos/" + repo + "/commits?per_page=50" + (d.ref.empty() ? "" : "&sha=" + urlEnc(d.ref)), P_COMMITS); }
  void openReadme(std::string repo) { Screen& s = push(S_FILE, "README", repo + "/README"); s.repo = repo; s.md = true; s.mode = F_README; get(s, "https://api.github.com/repos/" + repo + "/readme", P_README, true); }
  void openIssues(std::string repo, bool closed = false) {
    Screen& s = push(S_ISSUES, closed ? "Issues المقفولة" : "Issues", repo); s.repo = repo; s.closedFilter = closed;
    get(s, "https://api.github.com/repos/" + repo + "/issues?state=" + (closed ? "closed" : "open") + "&per_page=50", P_ISSUES);
  }
  void openPulls(std::string repo, bool closed = false) {
    Screen& s = push(S_ISSUES, closed ? "Pull requests المقفولة" : "Pull requests", repo); s.repo = repo; s.closedFilter = closed; s.prs = true;
    get(s, "https://api.github.com/repos/" + repo + "/pulls?state=" + (closed ? "closed" : "open") + "&per_page=50", P_PULLS);
  }
  void openIssue(std::string repo, long long n) {
    Screen& s = push(S_FILE, "Issue #" + itos(n), repo); s.repo = repo; s.num = n; s.md = true; s.mode = F_ISSUE;
    get(s, issueUrl(s), P_ISSUE); get(s, issueUrl(s) + "/comments?per_page=100", P_COMMENTS);
  }
  void openRuns(std::string repo) { Screen& s = push(S_RUNS, "Actions", repo); s.repo = repo; get(s, "https://api.github.com/repos/" + repo + "/actions/runs?per_page=30", P_RUNS); }
  void openRun(std::string repo, long long id) {
    Screen& s = push(S_FILE, "Actions", repo); s.repo = repo; s.num = id; s.md = true; s.mode = F_RUN;
    std::string base = "https://api.github.com/repos/" + repo + "/actions/runs/" + itos(id);
    get(s, base, P_RUN); get(s, base + "/jobs?per_page=50", P_JOBS); get(s, base + "/artifacts?per_page=30", P_ARTS);
  }
  void startLogin() {
    if (clientId.empty()) { showToast("ما فيش Client ID. شوف README (خطوة تسجيل الدخول)."); return; }
    Screen& s = push(S_LOGIN, "تسجيل الدخول", "GitHub");
    request(s, "POST", "https://github.com/login/device/code", "{\"client_id\":" + jstr(clientId) + ",\"scope\":\"repo workflow\"}", P_DEVCODE);
  }
  void rerun(Screen& s, long long id, const std::string& conclusion) {
    if (!loggedIn()) { showToast("سجّل الدخول أول."); return; }
    bool failed = conclusion == "failure" || conclusion == "cancelled" || conclusion == "timed_out";
    request(s, "POST", "https://api.github.com/repos/" + s.repo + "/actions/runs/" + itos(id) + (failed ? "/rerun-failed-jobs" : "/rerun"), "{}", P_RERUN);
    showToast(failed ? "عاودنا تشغيل الأجزاء اللي فشلت..." : "عاودنا التشغيل...");
    s.autoT = 4;
  }
  void retry(Screen& s) {
    if (s.pending || s.reqs.empty()) return;
    auto again = s.reqs; s.err.clear();
    if (s.k == S_FILE) { s.lines.clear(); s.raw1.clear(); s.raw2.clear(); s.editing = false; s.modified = false; } else if (s.k != S_HOME) s.items.clear();
    for (auto& q : again) request(s, q.method, q.url, q.body, q.purpose, q.raw);
  }
  // background refresh of lists that show live state (no spinner flash: keep items until data arrives)
  void refreshQuiet(Screen& s) { if (s.pending) return; for (auto& q : s.reqs) request(s, q.method, q.url, q.body, q.purpose, q.raw); }
  void showToast(const std::string& m) { toast = m; toastT = 3.5f; dirty = true; }
  void back() {
    if (st.size() > 1) {
      st.pop_back(); Screen& s = st.back(); if (s.k == S_HOME) buildHome();
      if (s.live && (s.k == S_ISSUES || s.k == S_DIR)) { s.live = false; refreshQuiet(s); }
      dirty = true;
    }
  }
  void activate() {
    Screen& s = st.back();
    if (s.k == S_FILE || s.items.empty()) return;
    Item it = s.items[s.sel];
    if (s.k == S_HOME) {
      std::string q = trimS(query);
      if (it.key == "#edit") { openKb(K_QUERY, "اكتب الاسم", query, false); return; }
      if (it.key == "#popular") { openSearch("", true); return; }
      if (it.key == "#login") { startLogin(); return; }
      if (it.key == "#token") { openKb(K_TOKEN, "اكتب التوكن الشخصي", "", false); return; }
      if (it.key == "#hdr") return;
      if (it.key == "#mine") { openMine(); return; }
      if (it.key == "#settings") { openSettings(); return; }
      if (it.key == "#newrepo") { openKb(K_NEWREPO, "اسم المستودع الجديد", "", false); return; }
      if (it.key == "#starred") { Screen& n = push(S_LIST, "Starred", ""); get(n, "https://api.github.com/user/starred?per_page=100", P_STARRED); return; }
      if (it.key == "#issues") { Screen& n = push(S_ISSUES, "Issues", "Assigned to you"); get(n, "https://api.github.com/issues?filter=assigned&state=open&per_page=50", P_ASSIGNED); return; }
      if (it.key == "#notifs") { Screen& n = push(S_ISSUES, "Notifications", "Inbox"); get(n, "https://api.github.com/notifications?per_page=50", P_NOTIFS); return; }
      if (it.key == "#update") { Screen& n = push(S_FILE, "Update", "RepoView"); n.md = true; n.mode = F_README; setFile(n, "# Update available\n> build " + itos(updBuild) + "  (you have " + itos(RV_BUILD) + ")\n\nDownload RepoView.pkg from:\n## github.com/20091211mn/ps4-github/releases/tag/latest\n\nThen install it over the old one (e.g. from PS4-Xplorer).\n\n---\n" + updNotes); return; }
      if (it.key == "#logout") { logout(); return; }
      if (it.key.rfind("u:", 0) == 0) { openUser(it.key.substr(2)); return; }
      if (it.key.rfind("r:", 0) == 0) { openRepo(it.key.substr(2)); return; }
      if (q.empty()) { showToast("اكتب اسم أول (اضغط على الخانة الأولى)."); return; }
      if (it.key == "#user") { std::string u = q.substr(0, q.find('/')); openUser(u); return; }
      if (it.key == "#repo") { if (q.find('/') == std::string::npos || q.back() == '/') { showToast("اسم المستودع لازم يكون هكي: user/repo"); return; } std::string r = q; size_t p2 = r.find('/', r.find('/') + 1); if (p2 != std::string::npos) r = r.substr(0, p2); openRepo(r); return; }
      if (it.key == "#search") { openSearch(q, false); return; }
      return;
    }
    if (s.k == S_LIST) { openRepo(it.key); return; }
    if (s.k == S_ISSUES) {
      if (it.key == "#new") { kbHold.clear(); openKb(K_ISSUE_TITLE, "عنوان الـ Issue", "", false); return; }
      if (it.key == "#none") { showToast("Open this one in the GitHub app."); return; }
      openIssue(it.repo.empty() ? s.repo : it.repo, it.num); return;
    }
    if (s.k == S_RUNS) { openRun(s.repo, it.num); return; }
    if (s.k == S_SET) { activateSetting(s, it); return; }
    if (s.k == S_BR) { std::string repo = s.repo, b = it.title, db = s.defBranch; while (!st.empty() && !(st.back().k == S_DIR && st.back().path.empty())) st.pop_back(); if (!st.empty()) st.pop_back(); openRepo(repo, "", b == db ? "" : b); return; }
    if (s.k == S_CM) { Screen& n = push(S_FILE, "Commit " + it.key.substr(0, 7), s.repo); n.repo = s.repo; n.mode = F_FILE; n.md = false; get(n, "https://api.github.com/repos/" + s.repo + "/commits/" + it.key, P_COMMIT); return; }
    if (s.k == S_SC) { openFile(s.repo, it, ""); return; }
    if (s.k == S_DIR) {
      std::string repo = s.repo;
      if (it.key == "#readme") { openReadme(repo); return; }
      if (it.key == "#branch") { openBranches(s); return; }
      if (it.key == "#commits") { openCommits(s); return; }
      if (it.key == "#csearch") { if (!loggedIn()) { showToast("بحث الكود يحتاج تسجيل دخول."); return; } openKb(K_CSEARCH, "ابحث في كود " + repo, "", false); return; }
      if (it.key == "#zip") { if (s.pending > 0) return; if (s.zipKB > 38000) { showToast("المستودع كبير (" + sizefmt(s.zipKB * 1024) + "). الحد 40 ميغا."); return; } std::string b = s.ref.empty() ? s.defBranch : s.ref; std::string nm = repo; for (auto& c : nm) if (c == '/') c = '_'; s.zipName = nm + "-" + b + ".zip"; for (auto& c : s.zipName) if (c == '/') c = '_'; request(s, "GET", "https://api.github.com/repos/" + repo + "/zipball/" + urlEnc(b), "", P_ZIP); showToast("جاري تنزيل الـ ZIP..."); return; }
      if (it.key == "#star") { if (s.pending > 0) return; s.starred = !s.starred; s.nStar += s.starred ? 1 : -1; refreshActions(s); request(s, s.starred ? "PUT" : "DELETE", "https://api.github.com/user/starred/" + repo, "", P_STARSET); return; }
      if (it.key == "#watch") { if (s.pending > 0) return; s.watching = !s.watching; refreshActions(s); if (s.watching) request(s, "PUT", "https://api.github.com/repos/" + repo + "/subscription", "{\"subscribed\":true}", P_WATCHSET); else request(s, "DELETE", "https://api.github.com/repos/" + repo + "/subscription", "", P_WATCHSET); return; }
      if (it.key == "#fork") { request(s, "POST", "https://api.github.com/repos/" + repo + "/forks", "{}", P_FORK); showToast("جاري عمل Fork..."); return; }
      if (it.key == "#issues") { openIssues(repo); return; }
      if (it.key == "#actions") { openRuns(repo); return; }
      if (it.key == "#up") { back(); return; }
      if (it.icon == I_DIR) { openRepo(repo, it.key, s.ref); return; }
      if (it.icon == I_FILE) { openFile(repo, it, s.ref); return; }
      showToast("هذا رابط لمستودع ثاني (submodule)."); return;
    }
  }

  // ---------- file editing ----------
  void startEdit(Screen& s) {
    if (!loggedIn()) { showToast("سجّل الدخول باش تعدّل."); return; }
    if (s.sha.empty() || s.lines.empty() && s.src.empty()) { showToast("هذا الملف ما ينفعش يتعدّل من هنا."); return; }
    s.editing = true; s.cur = 0; s.escroll = 0;
    // start the cursor on the first line currently on screen
    if (!s.md && s.scroll < (int)s.lines.size()) s.cur = std::max(0, s.lines[s.scroll].no - 1);
    s.cur = std::min(s.cur, std::max(0, (int)s.src.size() - 1)); if (s.src.empty()) s.src.push_back("");
    showToast("وضع التعديل: X تعديل السطر  \xC2\xB7  OPTIONS حفظ");
  }
  void saveFile(Screen& s, const std::string& msg) {
    std::string body; for (size_t i = 0; i < s.src.size(); i++) { body += s.src[i]; if (i + 1 < s.src.size() || s.trailingNl) body += "\n"; }
    request(s, "PUT", "https://api.github.com/repos/" + s.repo + "/contents/" + urlEnc(s.path, true),
            "{\"message\":" + jstr(msg) + ",\"content\":\"" + b64(body) + "\",\"sha\":" + jstr(s.sha) + (s.ref.empty() ? "" : ",\"branch\":" + jstr(s.ref)) + "}", P_SAVE);
    showToast("جاري الحفظ...");
  }

  // ---------- keyboard ----------
  // layouts: 0 abc, 1 ABC, 2 symbols, 3 Arabic. Each key is one UTF-8 character.
  static const char* kbKey(int layout, int r, int c) {
    static const char* L[4][4][10] = {
      {{"1","2","3","4","5","6","7","8","9","0"},{"q","w","e","r","t","y","u","i","o","p"},{"a","s","d","f","g","h","j","k","l","-"},{"z","x","c","v","b","n","m","_",".","/"}},
      {{"1","2","3","4","5","6","7","8","9","0"},{"Q","W","E","R","T","Y","U","I","O","P"},{"A","S","D","F","G","H","J","K","L","-"},{"Z","X","C","V","B","N","M","_",".","/"}},
      {{"!","@","#","$","%","^","&","*","(",")"},{"[","]","{","}","<",">","=","+",";",":"},{"'","\"","`","~","|","\\","?",",","-","_"},{".","/","\xC2\xB7","\xE2\x80\xA6","\xE2\x86\x92","\xE2\x9C\x93","\xE2\x98\x85","\xC2\xB0","\xC2\xA9","\xE2\x80\x94"}},
      {{"\xD8\xB6","\xD8\xB5","\xD8\xAB","\xD9\x82","\xD9\x81","\xD8\xBA","\xD8\xB9","\xD9\x87","\xD8\xAE","\xD8\xAD"},
       {"\xD8\xB4","\xD8\xB3","\xD9\x8A","\xD8\xA8","\xD9\x84","\xD8\xA7","\xD8\xAA","\xD9\x86","\xD9\x85","\xD9\x83"},
       {"\xD8\xA6","\xD8\xA1","\xD8\xA4","\xD8\xB1","\xD9\x89","\xD8\xA9","\xD9\x88","\xD8\xB2","\xD8\xB8","\xD8\xB7"},
       {"\xD8\xAC","\xD8\xAF","\xD8\xB0","\xD8\xA3","\xD8\xA5","\xD8\xA2","\xD8\x8C","\xD8\x9F",".","!"}}};
    return L[layout][r][c];
  }
  static const char* kbLayoutName(int l) { static const char* n[4] = {"abc", "ABC", "#+=", "عربي"}; return n[l]; }
  static const int KB_SPECIAL = 6; // layout, space, newline, delete, clear, done
  int kbCols(int r) { return r < 4 ? 10 : KB_SPECIAL; }
  void openKb(int target, const std::string& title, const std::string& text, bool multi) {
    kb = true; kbTarget = target; kbTitle = title; kbText = text; kbCur = (int)text.size(); kbMulti = multi; kr = 1; kc = 0; kbScreen = st.back().uid;
    if (target == K_QUERY && kbLayout > 1) kbLayout = 0;
    dirty = true;
  }
  void kbInsert(const std::string& s) { if (kbText.size() + s.size() > 4000) return; kbText.insert(kbCur, s); kbCur += (int)s.size(); }
  void kbDel() { if (kbCur > 0) { int i = kbCur - 1; while (i > 0 && (kbText[i] & 0xC0) == 0x80) i--; kbText.erase(i, kbCur - i); kbCur = i; } }
  void kbMove(int d) {
    if (d < 0 && kbCur > 0) { kbCur--; while (kbCur > 0 && (kbText[kbCur] & 0xC0) == 0x80) kbCur--; }
    if (d > 0 && kbCur < (int)kbText.size()) { kbCur++; while (kbCur < (int)kbText.size() && (kbText[kbCur] & 0xC0) == 0x80) kbCur++; }
  }
  void kbCancel() { kb = false; if (kbTarget == K_QUERY) { query = kbText; saveState(); buildHome(); } dirty = true; }
  void kbDone() {
    kb = false; dirty = true; std::string txt = kbText;
    Screen* s = byUid(kbScreen); if (!s) return;
    switch (kbTarget) {
      case K_QUERY: query = trimS(txt); saveState(); buildHome(); break;
      case K_NEWREPO: { std::string nm = trimS(txt); if (nm.empty() || nm.find(' ') != std::string::npos || nm.find('/') != std::string::npos) { showToast("الاسم بدون مسافات أو /"); return; } request(st[0], "POST", "https://api.github.com/user/repos", "{\"name\":" + jstr(nm) + ",\"auto_init\":true,\"private\":false}", P_NEWREPO); showToast("جاري الإنشاء..."); break; }
      case K_PROFILE: { std::string f = kbHold; request(*s, "PATCH", "https://api.github.com/user", "{\"" + f + "\":" + jstr(trimS(txt)) + "}", P_PROFSAVE); showToast("جاري الحفظ..."); break; }
      case K_CSEARCH: { std::string q = trimS(txt); if (q.empty()) return; std::string repo = s->repo; Screen& n = push(S_SC, "بحث الكود: " + q, repo); n.repo = repo; get(n, "https://api.github.com/search/code?per_page=30&q=" + urlEnc(q) + "+repo:" + repo, P_CSEARCH); break; }
      case K_TOKEN: { std::string t = trimS(txt); if (t.size() < 20) { showToast("التوكن قصير. تأكد منه."); return; } token = t; writeFile(dataDir + "/token.txt", token); buildHome(); get(st[0], "https://api.github.com/user", P_ME); showToast("نتحقق من التوكن..."); break; }
      case K_LINE: if (s->cur < (int)s->src.size() && s->src[s->cur] != txt) { s->src[s->cur] = txt; s->modified = true; } break;
      case K_COMMIT: if (trimS(txt).empty()) { showToast("رسالة الحفظ ما تنفعش فاضية."); return; } saveFile(*s, trimS(txt)); break;
      case K_COMMENT: if (trimS(txt).empty()) return; request(*s, "POST", issueUrl(*s) + "/comments", "{\"body\":" + jstr(txt) + "}", P_COMMENT); showToast("جاري الإرسال..."); break;
      case K_ISSUE_TITLE: if (trimS(txt).empty()) { showToast("العنوان ما ينفعش يكون فاضي."); return; } kbHold = trimS(txt); openKb(K_ISSUE_BODY, "وصف الـ Issue (اختياري)", "", true); break;
      case K_ISSUE_BODY: request(*s, "POST", "https://api.github.com/repos/" + s->repo + "/issues", "{\"title\":" + jstr(kbHold) + ",\"body\":" + jstr(txt) + "}", P_NEWISSUE); showToast("جاري فتح الـ Issue..."); break;
    }
  }
  void kbPress() {
    if (kr < 4) kbInsert(kbKey(kbLayout, kr, kc));
    else if (kc == 0) kbLayout = (kbLayout + 1) % 4;
    else if (kc == 1) kbInsert(" ");
    else if (kc == 2) { if (kbMulti) kbInsert("\n"); else showToast("هذي الخانة سطر واحد بس."); }
    else if (kc == 3) kbDel();
    else if (kc == 4) { kbText.clear(); kbCur = 0; }
    else kbDone();
    dirty = true;
  }

  // ---------- input ----------
  void update(uint32_t held, float dt) {
    t += dt;
    if (toastT > 0) { toastT -= dt; if (toastT <= 0) dirty = true; }
    Screen& top = st.back();
    if (top.pending) dirty = true; // spinner
    if (top.k == S_LOGIN) {
      if (!top.userCode.empty()) dirty = true;
      if (!top.deviceCode.empty() && top.err.empty() && !top.pending) {
        top.pollT -= dt;
        if (top.pollT <= 0) request(top, "POST", "https://github.com/login/oauth/access_token", "{\"client_id\":" + jstr(clientId) + ",\"device_code\":" + jstr(top.deviceCode) + ",\"grant_type\":\"urn:ietf:params:oauth:grant-type:device_code\"}", P_POLL);
      }
    }
    if (!kb && top.live && (top.k == S_RUNS || (top.k == S_FILE && top.mode == F_RUN)) && !top.pending) { top.autoT -= dt; if (top.autoT <= 0) { top.autoT = 10; refreshQuiet(top); } }
    if (top.quitArm > 0) top.quitArm -= dt;
    uint32_t pressed = held & ~prevHeld;
    const uint32_t rep = B_UP | B_DOWN | B_LEFT | B_RIGHT | B_L1 | B_R1 | B_L2 | B_R2;
    for (int i = 0; i < 13; i++) {
      uint32_t m = 1u << i; if (!(rep & m)) continue;
      if (held & m) { if (pressed & m) repT[i] = 0.38f; else { repT[i] -= dt; if (repT[i] <= 0) { pressed |= m; repT[i] = 0.055f; } } }
    }
    prevHeld = held;
    if (pressed) { handle(pressed); dirty = true; }
  }
  int visibleRows() { Screen& s = st.back(); return (BOT - listTop(s)) / rowH(s); }
  int rowH(const Screen& s) { return s.k == S_DIR ? 66 : (s.k == S_HOME ? 72 : 100); }
  int dirHead(const Screen& s) { return s.path.empty() ? 322 : 84; }
  int listTop(const Screen& s) { return s.k == S_DIR ? TOP + dirHead(s) : s.k == S_HOME ? TOP + 134 : TOP + 10; }
  int fileRows() { return (BOT - TOP - 70) / 34; }
  void handle(uint32_t p) {
    Screen& s = st.back();
    if (kb) {
      if (p & B_UP) { kr = (kr + 4) % 5; kc = std::min(kc, kbCols(kr) - 1); }
      if (p & B_DOWN) { kr = (kr + 1) % 5; kc = std::min(kc, kbCols(kr) - 1); }
      if (p & B_LEFT) kc = (kc + kbCols(kr) - 1) % kbCols(kr);
      if (p & B_RIGHT) kc = (kc + 1) % kbCols(kr);
      if (p & B_CROSS) kbPress();
      if (p & B_SQUARE) kbDel();
      if (p & B_TRI) kbInsert(" ");
      if (p & B_L1) kbLayout = (kbLayout + 1) % 4;
      if (p & B_L2) kbMove(-1);
      if (p & B_R2) kbMove(1);
      if (p & (B_R1 | B_OPTIONS)) kbDone();
      else if (p & B_CIRCLE) kbCancel();
      return;
    }
    if (s.k == S_LOGIN) { if (p & B_CIRCLE) back(); else if ((p & B_SQUARE) && !s.err.empty()) { back(); startLogin(); } return; }
    if (s.k == S_FILE && s.editing) {
      int n = (int)s.src.size(), rows = fileRows();
      if (p & B_DOWN) s.cur = std::min(n - 1, s.cur + 1);
      if (p & B_UP) s.cur = std::max(0, s.cur - 1);
      if (p & (B_R1 | B_RIGHT)) s.cur = std::min(n - 1, s.cur + rows - 2);
      if (p & (B_L1 | B_LEFT)) s.cur = std::max(0, s.cur - rows + 2);
      if (p & B_CROSS) openKb(K_LINE, "تعديل السطر " + itos(s.cur + 1), s.src[s.cur], false);
      if (p & B_SQUARE) { s.src.insert(s.src.begin() + s.cur + 1, ""); s.cur++; s.modified = true; openKb(K_LINE, "سطر جديد " + itos(s.cur + 1), "", false); }
      if (p & B_R2) { if (n > 1) { s.src.erase(s.src.begin() + s.cur); s.cur = std::min(s.cur, n - 2); } else s.src[0].clear(); s.modified = true; showToast("تم مسح السطر."); }
      if (p & (B_OPTIONS | B_TRI)) { if (!s.modified) { showToast("ما تغيّر شي."); } else openKb(K_COMMIT, "رسالة الحفظ (commit)", "Update " + s.path.substr(s.path.rfind('/') + 1) + " from PS4", false); }
      if (p & B_CIRCLE) {
        if (!s.modified) { s.editing = false; }
        else if (s.quitArm > 0) { s.editing = false; s.modified = false; std::string body; for (size_t i = 0; i < s.src.size(); i++) body += s.src[i] + "\n"; retry(s); showToast("تم إلغاء التعديلات."); }
        else { s.quitArm = 2.5f; showToast("اضغط O مرة ثانية باش تلغي التعديلات"); }
      }
      if (s.cur < s.escroll) s.escroll = s.cur; if (s.cur >= s.escroll + rows) s.escroll = s.cur - rows + 1;
      return;
    }
    if (p & B_CIRCLE) { back(); return; }
    if (s.k == S_FILE) {
      if (p & B_SQUARE) { retry(s); return; }
      if (p & B_TRI) {
        if (s.mode == F_FILE) startEdit(s);
        else if (s.mode == F_ISSUE) { if (!loggedIn()) showToast("سجّل الدخول أول."); else if (!s.pending) request(s, "PATCH", issueUrl(s), s.state == "open" ? "{\"state\":\"closed\"}" : "{\"state\":\"open\"}", P_ISSUESTATE); }
        else if (s.mode == F_RUN) rerun(s, s.num, s.state);
        return;
      }
      if ((p & B_CROSS) && s.mode == F_ISSUE) { if (!loggedIn()) showToast("سجّل الدخول باش ترد."); else openKb(K_COMMENT, "ردّك على Issue #" + itos(s.num), "", true); return; }
      int page = fileRows() - 2, mx = std::max(0, (int)s.lines.size() - fileRows());
      if (p & B_DOWN) s.scroll++; if (p & B_UP) s.scroll--;
      if (p & (B_R1 | B_RIGHT)) s.scroll += page; if (p & (B_L1 | B_LEFT)) s.scroll -= page;
      if (p & B_R2) s.scroll = mx; if (p & B_L2) s.scroll = 0;
      s.scroll = std::max(0, std::min(mx, s.scroll));
      return;
    }
    if (p & B_TRI) {
      if (s.k == S_DIR) openReadme(s.repo);
      else if (s.k == S_ISSUES) { if (s.repo.empty()) return; std::string r = s.repo; bool c = !s.closedFilter, pr = s.prs; st.pop_back(); if (pr) openPulls(r, c); else openIssues(r, c); }
      else if (s.k == S_RUNS) { if (!s.items.empty()) rerun(s, s.items[s.sel].num, s.items[s.sel].lang); }
      else if (s.k != S_HOME) { while (st.size() > 1) st.pop_back(); buildHome(); }
      return;
    }
    if (p & B_SQUARE) { if (s.k == S_HOME) openKb(K_QUERY, "اكتب الاسم", query, false); else retry(s); return; }
    if (p & B_OPTIONS) { while (st.size() > 1) st.pop_back(); buildHome(); return; }
    if (s.k == S_DIR) { std::string rp = s.repo; if (p & B_L2) { openIssues(rp); return; } if (p & B_R2) { openRuns(rp); return; } if ((p & B_R1) && dirHead(s) > 100) { openPulls(rp); return; } }
    int n = (int)s.items.size(); if (!n) return;
    int vr = std::max(1, visibleRows());
    if (p & B_DOWN) s.sel = (s.sel + 1) % n;
    if (p & B_UP) s.sel = (s.sel + n - 1) % n;
    if (p & (B_R1 | B_RIGHT)) s.sel = std::min(n - 1, s.sel + vr);
    if (p & (B_L1 | B_LEFT)) s.sel = std::max(0, s.sel - vr);
    if (p & B_R2) s.sel = n - 1; if (p & B_L2) s.sel = 0;
    if (s.k == S_HOME) { int dir = (p & (B_UP | B_L1 | B_LEFT | B_L2)) ? -1 : 1; for (int g = 0; g < n && s.items[s.sel].key == "#hdr"; g++) s.sel = (s.sel + dir + n) % n; if (s.sel == 0) s.top = 0; }
    if (s.sel < s.top) s.top = s.sel; if (s.sel >= s.top + vr) s.top = s.sel - vr + 1;
    if (s.k == S_HOME && s.sel > 0 && s.items[s.sel - 1].key == "#hdr" && s.top > s.sel - 1) s.top = s.sel - 1;
    if (p & B_CROSS) activate();
  }

  // ---------- drawing ----------
  void icon(int ic, int x, int y, int sz, uint32_t c) { // x,y = top-left of an sz box
    float s = sz / 40.f; auto L = [&](float a, float b, float d, float e, float th = 3) { cv.line(x + a * s, y + b * s, x + d * s, y + e * s, th * s, c); };
    switch (ic) {
      case I_REPO: case I_BOOK: L(9, 5, 9, 35); L(9, 5, 31, 5); L(31, 5, 31, 30); L(9, 30, 31, 30); L(14, 30, 14, 37); L(14, 37, 17, 34); L(17, 34, 20, 37); L(20, 37, 20, 30); if (ic == I_BOOK) { L(15, 13, 26, 13, 2.5f); L(15, 19, 26, 19, 2.5f); } break;
      case I_DIR: cv.rrect(x + (int)(4 * s), y + (int)(9 * s), (int)(14 * s), (int)(8 * s), (int)(2 * s), c); cv.rrect(x + (int)(4 * s), y + (int)(13 * s), (int)(32 * s), (int)(21 * s), (int)(3 * s), c); break;
      case I_FILE: L(10, 4, 23, 4); L(23, 4, 31, 12); L(31, 12, 31, 36); L(31, 36, 10, 36); L(10, 36, 10, 4); L(23, 4, 23, 12); L(23, 12, 31, 12); break;
      case I_USER: { cv.circle(x + 20 * s, y + 13 * s, 7.5f * s, c, 3 * s); float px0 = 0, py0 = 0; for (int k = 0; k <= 16; k++) { float an = 3.14159f + k * 3.14159f / 16; float qx = 20 + std::cos(an) * 14, qy = 37 + std::sin(an) * 12; if (k) L(px0, py0, qx, qy); px0 = qx; py0 = qy; } break; }
      case I_SEARCH: cv.circle(x + 17 * s, y + 17 * s, 11 * s, c, 3.5f * s); L(25, 25, 35, 35, 4.5f); break;
      case I_STAR: { cv.text(FONT_L, x - (int)(2 * s), y - (int)(8 * s), "\xE2\x98\x85", c); break; }
      case I_EDIT: L(8, 32, 28, 12, 6); L(30, 10, 33, 7, 6); L(6, 35, 9, 31, 3); break;
      case I_CLOCK: cv.circle(x + 20 * s, y + 20 * s, 15 * s, c, 3 * s); L(20, 11, 20, 20); L(20, 20, 27, 24); break;
      case I_LINK: cv.circle(x + 14 * s, y + 20 * s, 8 * s, c, 3 * s); cv.circle(x + 26 * s, y + 20 * s, 8 * s, c, 3 * s); break;
      case I_ISSUE: cv.circle(x + 20 * s, y + 20 * s, 15 * s, c, 3 * s); cv.circle(x + 20 * s, y + 20 * s, 4 * s, c); break;
      case I_PLAY: cv.circle(x + 20 * s, y + 20 * s, 15 * s, c, 3 * s); L(16, 13, 16, 27, 3); L(16, 13, 27, 20, 3); L(27, 20, 16, 27, 3); break;
      case I_PLUS: L(20, 6, 20, 34, 4.5f); L(6, 20, 34, 20, 4.5f); break;
      case I_KEY: cv.circle(x + 13 * s, y + 20 * s, 8 * s, c, 3.5f * s); L(21, 20, 36, 20, 3.5f); L(31, 20, 31, 27, 3.5f); L(36, 20, 36, 26, 3.5f); break;
      case I_EXIT: L(8, 6, 8, 34); L(8, 6, 22, 6); L(8, 34, 22, 34); L(16, 20, 35, 20); L(28, 13, 35, 20); L(28, 27, 35, 20); break;
    }
  }
  // PlayStation face buttons drawn as shapes (no emoji)
  void padBtn(int which, int cx, int cy, int r) {
    float k = r * 0.48f;
    if (which == B_CROSS || which == B_CIRCLE || which == B_TRI || which == B_SQUARE) cv.circle(cx, cy, r, Col::PANEL2);
    if (which == B_CROSS) { uint32_t c = RGB(124, 178, 232); cv.line(cx - k, cy - k, cx + k, cy + k, 3.5f, c); cv.line(cx - k, cy + k, cx + k, cy - k, 3.5f, c); }
    else if (which == B_CIRCLE) cv.circle(cx, cy, k + 1, RGB(255, 102, 102), 3.5f);
    else if (which == B_TRI) { uint32_t c = RGB(64, 226, 160); float h = k * 1.1f; cv.line(cx, cy - h, cx - h, cy + h * 0.7f, 3.5f, c); cv.line(cx - h, cy + h * 0.7f, cx + h, cy + h * 0.7f, 3.5f, c); cv.line(cx + h, cy + h * 0.7f, cx, cy - h, 3.5f, c); }
    else if (which == B_SQUARE) { uint32_t c = RGB(255, 105, 248); cv.line(cx - k, cy - k, cx + k, cy - k, 3.5f, c); cv.line(cx + k, cy - k, cx + k, cy + k, 3.5f, c); cv.line(cx + k, cy + k, cx - k, cy + k, 3.5f, c); cv.line(cx - k, cy + k, cx - k, cy - k, 3.5f, c); }
    else { const char* lb = which == B_L1 ? "L1" : which == B_R1 ? "R1" : which == B_L2 ? "L2" : which == B_R2 ? "R2" : which == B_OPTIONS ? "OPT" : "?"; int bw = which == B_OPTIONS ? 2 * r + 34 : 2 * r + 16; cv.rrect(cx - bw / 2, cy - r + 4, bw, 2 * r - 8, 8, Col::PANEL2); cv.textC(FONT_S, cx, cy - FONT_S.size / 2 - 4, lb, Col::TEXT); }
  }
  void hints(const std::vector<std::pair<int, std::string>>& h) {
    int x = W - MX, y = H - 70; // right-to-left
    for (auto& e : h) { int tw = Canvas::width(FONT_S, e.second); cv.textR(FONT_S, x, y - 15, e.second, Col::MUTED); x -= tw + 12; padBtn(e.first, x - 20, y, 20); x -= 40 + (e.first == B_OPTIONS ? 58 : 44); }
  }
  void spinner(int cx, int cy, int r) {
    for (int i = 0; i < 10; i++) { float a = t * 6.f + i * 0.628f; float al = (i + 1) / 10.f; cv.circle(cx + std::cos(a) * r, cy + std::sin(a) * r, 5 + i * 0.5f, Canvas::mix(Col::BG, Col::ACCENT, al)); }
  }
  void header(const Screen& s) {
    cv.fill(0, 0, W, 150, Col::PANEL); cv.fill(0, 150, W, 2, Col::BORDER);
    cv.circle(MX + 30, 75, 30, Col::ACCENT); icon(I_REPO, MX + 10, 55, 40, Col::TEXT);
    cv.text(FONT_L, MX + 80, 44, "RepoView", Col::TEXT);
    cv.text(FONT_S, MX + 84, 104, loggedIn() && !login.empty() ? "@" + login : "GitHub \xC2\xB7 PS4", loggedIn() ? Col::GREEN : Col::MUTED);
    std::string title = s.title; if (s.k == S_FILE && s.editing) title = (s.modified ? "\xE2\x97\x8F " : "") + std::string("تعديل: ") + s.title;
    cv.textR(FONT_M, W - MX, 46, title, s.editing ? Col::YELLOW : Col::TEXT, 1000);
    if (!s.crumb.empty() && s.k != S_HOME && s.crumb != s.title) cv.textR(FONT_S, W - MX, 92, s.crumb, Col::MUTED, 1000);
    else if (s.k == S_HOME) cv.textR(FONT_S, W - MX, 92, loggedIn() ? "مسجّل الدخول: 5000 طلب في الساعة" : "بدون تسجيل دخول: 60 طلب في الساعة", Col::MUTED);
  }
  void drawHome(Screen& s) {
    int y0 = listTop(s), rh = rowH(s), vr = (BOT - y0) / rh, n = (int)s.items.size(), x = MX, w = W - 2 * MX;
    // profile card
    int cy = TOP + 8; cv.rrect(x, cy, w, 112, 14, Col::PANEL);
    cv.circle(x + 70, cy + 56, 40, loggedIn() ? Col::ACCENT : Col::PANEL2);
    std::string ini = loggedIn() && !login.empty() ? std::string(1, (char)toupper((unsigned char)login[0])) : "?";
    cv.text(FONT_L, x + 70 - Canvas::width(FONT_L, ini) / 2, cy + 56 - FONT_L.size / 2 - 2, ini, Col::TEXT);
    if (loggedIn()) {
      std::string nm = meName.empty() ? login : meName;
      cv.text(FONT_M, x + 130, cy + 14, nm, Col::TEXT, 700);
      cv.text(FONT_S, x + 130, cy + 60, "@" + login, Col::MUTED, 700);
      int sx = x + w - 40; const char* lb[3] = {"repos", "followers", "following"}; long long v[3] = {mePub, meFol, meFing};
      for (int k = 2; k >= 0; k--) { if (v[k] < 0) continue; std::string a = kfmt(v[k]), b = lb[k]; int wb = Canvas::width(FONT_S, b), wa = Canvas::width(FONT_M, a), cw = std::max(wa, wb) + 30; cv.textR(FONT_M, sx - (cw - 30 - wa) / 2 , cy + 16, a, Col::TEXT); cv.textR(FONT_S, sx - (cw - 30 - wb) / 2, cy + 64, b, Col::MUTED); sx -= cw + 24; }
    } else {
      cv.text(FONT_M, x + 130, cy + 14, "Welcome to RepoView", Col::TEXT);
      cv.text(FONT_S, x + 130, cy + 60, "Sign in to see your repositories and issues", Col::MUTED);
    }
    for (int i = s.top; i < std::min(n, s.top + vr); i++) {
      const Item& it = s.items[i]; int y = y0 + (i - s.top) * rh; bool sel = i == s.sel;
      if (it.key == "#hdr") { cv.text(FONT_S, x + 8, y + rh - 6 - FONT_S.size - 6, it.title, Col::MUTED); cv.fill(x, y + rh - 6, w, 2, Col::BORDER); continue; }
      if (sel) cv.frame(x - 6, y - 3, w + 12, rh - 6 + 6, 14, 3, Col::ACCENT, Col::SEL); else cv.rrect(x, y, w, rh - 6, 12, Col::PANEL);
      int th = rh - 6;
      if (it.key == "#edit") {
        icon(I_SEARCH, x + 24, y + (th - 34) / 2, 34, Col::MUTED);
        cv.rrect(x + 76, y + 10, w - 100, th - 20, 8, Col::BG);
        if (it.title.empty()) cv.text(FONT_S, x + 94, y + (th - FONT_S.size) / 2 - 2, "Search or jump to...", Col::MUTED); else cv.text(FONT_M, x + 94, y + (th - FONT_M.size) / 2 - 4, it.title, Col::TEXT, w - 160);
        continue;
      }
      uint32_t ic = it.color ? it.color : it.icon == I_STAR ? Col::YELLOW : sel ? Col::TEXT : Col::MUTED;
      icon(it.icon, x + 24, y + (th - 34) / 2, 34, ic);
      int tx = x + 78, tw = cv.text(FONT_M, tx, y + (th - FONT_M.size) / 2 - 4, it.title, it.key == "#update" ? Col::GREEN : Col::TEXT, 700);
      if (!it.sub.empty()) cv.text(FONT_S, tw + 28, y + (th - FONT_S.size) / 2 - 2, it.sub, Col::MUTED, x + w - 160 - tw - 28);
      if (!it.right.empty()) cv.textR(FONT_S, x + w - 28, y + (th - FONT_S.size) / 2 - 2, it.right, Col::MUTED);
    }
    if (n > vr) { int bh = BOT - y0, th = std::max(40, bh * vr / n), ty = y0 + (bh - th) * s.top / std::max(1, n - vr); cv.rrect(W - MX + 30, y0, 8, bh, 4, Col::PANEL2); cv.rrect(W - MX + 30, ty, 8, th, 4, Col::MUTED); }
    if (n) { char b[48]; snprintf(b, sizeof b, "%d / %d", s.sel + 1, n); cv.text(FONT_S, MX, H - 85, b, Col::MUTED); }
  }
  void drawList(Screen& s) {
    int y0 = listTop(s), rh = rowH(s), vr = (BOT - y0) / rh, n = (int)s.items.size();
    if (s.k == S_HOME) { drawHome(s); return; }
    bool rtl = false;
    for (int i = s.top; i < std::min(n, s.top + vr); i++) {
      const Item& it = s.items[i]; int y = y0 + (i - s.top) * rh; bool sel = i == s.sel;
      int x = MX, w = W - 2 * MX;
      if (sel) { cv.frame(x - 6, y - 3, w + 12, rh - 6 + 6, 14, 3, Col::ACCENT, Col::SEL); }
      else cv.rrect(x, y, w, rh - 6, 12, (s.k == S_HOME && it.right == "#hist") ? Col::BG : Col::PANEL);
      uint32_t ic = it.icon == I_DIR ? RGB(84, 174, 255) : it.icon == I_STAR ? Col::YELLOW : it.icon == I_KEY ? Col::GREEN : it.icon == I_PLUS ? Col::GREEN : (it.icon == I_ISSUE || it.icon == I_PLAY) && it.color ? it.color : sel ? Col::TEXT : Col::MUTED;
      int isz = rh >= 90 ? 44 : 34, iy = y + (rh - 6 - isz) / 2;
      if (rtl) {
        icon(it.icon, x + w - 30 - isz, iy, isz, ic);
        int tx = x + w - 60 - isz;
        if (it.key == "#edit") { // text field look
          cv.rrect(x + 24, y + 14, w - 120 - isz, 48, 8, Col::BG);
          cv.text(FONT_M, x + 40, y + 20, it.title, Col::TEXT, w - 200);
          cv.textR(FONT_S, tx, y + 66, it.sub, Col::MUTED, w - 140);
        } else {
          cv.textR(FONT_M, tx, y + 14, it.title, it.key == "#login" ? Col::GREEN : Col::TEXT, w - 200);
          cv.textR(FONT_S, tx, y + 60, it.sub, Col::MUTED, w - 200);
        }
      } else {
        icon(it.icon, x + 26, iy, isz, ic);
        int tx = x + 40 + isz, rw = it.right.empty() ? 0 : Canvas::width(FONT_S, it.right) + 30;
        if (s.k == S_DIR) {
          cv.text(FONT_M, tx, y + (rh - 6 - FONT_M.size) / 2 - 4, it.title, Col::TEXT, w - 160 - rw);
          if (!it.right.empty()) cv.textR(FONT_S, x + w - 28, y + (rh - 6 - FONT_S.size) / 2 - 2, it.right, Col::MUTED);
          if (it.key.size() && it.key[0] == '#' && it.key != "#up") cv.text(FONT_S, tx + Canvas::width(FONT_M, it.title) + 30, y + (rh - 6 - FONT_S.size) / 2 - 2, it.sub, Col::MUTED);
        } else {
          uint32_t tc = sel ? Col::TEXT : (s.k == S_LIST ? RGB(88, 166, 255) : Col::TEXT);
          if (it.key == "#new") tc = Col::GREEN;
          if (hasRtl(it.title)) cv.textR(FONT_M, x + w - 30 - rw, y + 12, it.title, tc, w - 200 - rw); else cv.text(FONT_M, tx, y + 12, it.title, tc, w - 200 - rw);
          int sx = tx;
          if (!it.lang.empty() && s.k == S_LIST) { cv.circle(sx + 9, y + 72, 8, langColor(it.lang)); sx = cv.text(FONT_S, sx + 26, y + 57, it.lang, Col::MUTED) + 28; }
          std::string sub = it.sub.empty() ? (s.k == S_LIST ? "بدون وصف" : "") : it.sub; int maxw = x + w - 30 - sx;
          if (hasRtl(sub) && s.k == S_LIST) cv.textR(FONT_S, x + w - 30, y + 57, sub, Col::MUTED, maxw); else cv.text(FONT_S, sx, y + 57, sub, Col::MUTED, maxw);
          cv.textR(FONT_S, x + w - 28, y + 16, it.right, it.color ? it.color : Col::YELLOW);
        }
      }
    }
    if (s.k == S_HOME && (int)s.items.size() > homeFixed && s.top <= homeFixed && s.top + vr > homeFixed) { int y = y0 + (homeFixed - s.top) * rh - 4; cv.fill(MX, y - 2, W - 2 * MX, 2, Col::BORDER); }
    if (n > vr) { int bh = BOT - y0, th = std::max(40, bh * vr / n), ty = y0 + (bh - th) * s.top / std::max(1, n - vr); cv.rrect(W - MX + 30, y0, 8, bh, 4, Col::PANEL2); cv.rrect(W - MX + 30, ty, 8, th, 4, Col::MUTED); }
    if (n) { char b[48]; snprintf(b, sizeof b, "%d / %d", s.sel + 1, n); cv.text(FONT_S, MX, H - 85, b, Col::MUTED); }
  }
  void pill(int x, int y, const std::string& label, const std::string& val, uint32_t vc = Col::TEXT) {
    int w = Canvas::width(FONT_S, label) + Canvas::width(FONT_S, val) + 70;
    cv.frame(x, y, w, 46, 10, 2, Col::BORDER, Col::PANEL);
    int nx = cv.text(FONT_S, x + 18, y + 9, label, Col::TEXT); cv.rrect(nx + 12, y + 8, 30, 30, 15, Col::PANEL2); cv.textC(FONT_S, nx + 27, y + 9, val, vc);
  }
  void drawRepoHeader(Screen& s) {
    int y = TOP, L0 = MX + 10, R0 = W - MX - 10;
    std::string owner = s.repo.substr(0, s.repo.find('/')), rname = s.repo.find('/') == std::string::npos ? s.repo : s.repo.substr(s.repo.find('/') + 1);
    if (!s.path.empty()) { // inside a folder: breadcrumb only
      cv.rrect(MX, y, W - 2 * MX, 64, 12, Col::PANEL); icon(I_DIR, L0 + 10, y + 12, 40, RGB(84, 174, 255));
      cv.text(FONT_M, L0 + 66, y + 14, rname + " / " + s.path, Col::TEXT, W - 2 * MX - 140); return;
    }
    int x = cv.text(FONT_M, L0, y, owner + " /", Col::MUTED); x = cv.text(FONT_L, x + 12, y - 8, rname, Col::TEXT, 900);
    if (!s.info1.empty()) { std::string badge = s.priv ? "Private" : "Public"; int bw = Canvas::width(FONT_S, badge) + 36; cv.frame(x + 22, y + 2, bw, 40, 20, 2, Col::BORDER, Col::BG); cv.text(FONT_S, x + 40, y + 7, badge, Col::MUTED); }
    if (s.info1.empty()) { cv.text(FONT_S, L0, y + 70, "...", Col::MUTED); return; }
    if (hasRtl(s.info1)) cv.textR(FONT_S, R0, y + 66, s.info1, Col::TEXT, W - 2 * MX - 20); else cv.text(FONT_S, L0, y + 66, s.info1, Col::TEXT, W - 2 * MX - 20);
    int cx = L0, cy = y + 116;
    pill(cx, cy, "Watch", kfmt(s.nWatch)); cx += Canvas::width(FONT_S, "Watch") + Canvas::width(FONT_S, kfmt(s.nWatch)) + 70 + 16;
    pill(cx, cy, "Fork", kfmt(s.nFork)); cx += Canvas::width(FONT_S, "Fork") + Canvas::width(FONT_S, kfmt(s.nFork)) + 70 + 16;
    pill(cx, cy, "\xE2\x98\x85 Star", kfmt(s.nStar), Col::YELLOW); cx += Canvas::width(FONT_S, "\xE2\x98\x85 Star") + Canvas::width(FONT_S, kfmt(s.nStar)) + 70 + 16;
    if (!s.info3.empty()) cv.textR(FONT_S, R0, cy + 9, s.info3, Col::MUTED, 700);
    // tab bar (Code / Issues / Actions), Code active like GitHub
    int ty = y + 182; cv.fill(MX, ty + 52, W - 2 * MX, 2, Col::BORDER);
    struct Tab { const char* n; std::string badge; const char* key; bool act; }; Tab tabs[] = { {"Code", "", "", true}, {"Issues", s.openIssues >= 0 ? kfmt(s.openIssues) : "", "L2", false}, {"Pull requests", "", "R1", false}, {"Actions", "", "R2", false} };
    int tx = L0; for (auto& t : tabs) {
      int tw = Canvas::width(FONT_S, t.n); cv.text(FONT_S, tx, ty + 8, t.n, t.act ? Col::TEXT : Col::MUTED); int ex = tx + tw;
      if (!t.badge.empty()) { int bw = Canvas::width(FONT_S, t.badge) + 22; cv.rrect(ex + 12, ty + 6, bw, 34, 17, Col::PANEL2); cv.textC(FONT_S, ex + 12 + bw / 2, ty + 7, t.badge, Col::TEXT); ex += 12 + bw; }
      if (t.key[0]) { cv.text(FONT_S, ex + 14, ty + 8, std::string("(") + t.key + ")", RGB(110, 118, 129)); ex += 14 + Canvas::width(FONT_S, std::string("(") + t.key + ")"); }
      if (t.act) cv.fill(tx - 6, ty + 50, ex - tx + 12, 4, RGB(247, 129, 102));
      tx = ex + 50;
    }
    // latest commit strip
    int sy = y + 244; cv.rrect(MX, sy, W - 2 * MX, 56, 12, Col::PANEL2); cv.circle(L0 + 20, sy + 28, 16, Col::BORDER);
    if (!s.lc1.empty()) { std::string msg = s.lc2.substr(0, s.lc2.find('\x01')), dt = s.lc2.find('\x01') == std::string::npos ? "" : s.lc2.substr(s.lc2.find('\x01') + 1);
      int ax = cv.text(FONT_S, L0 + 52, sy + 12, s.lc1, Col::TEXT); cv.text(FONT_S, ax + 20, sy + 12, msg, Col::MUTED, W - 2 * MX - 520 - (ax - L0)); cv.textR(FONT_S, R0, sy + 12, dt, Col::MUTED); }
  }
  void drawEditor(Screen& s) {
    int y0 = TOP, rows = fileRows(), lh = 34;
    cv.rrect(MX, y0, W - 2 * MX, BOT - y0, 14, Col::PANEL);
    cv.fill(MX + 110, y0 + 10, 2, BOT - y0 - 20, Col::BORDER);
    int y = y0 + 20;
    for (int i = s.escroll; i < std::min((int)s.src.size(), s.escroll + rows); i++, y += lh) {
      bool c = i == s.cur;
      if (c) cv.frame(MX + 8, y - 4, W - 2 * MX - 16, lh + 2, 8, 2, Col::ACCENT, Col::SEL);
      cv.textR(FONT_C, MX + 92, y, itos(i + 1), c ? Col::TEXT : RGB(110, 118, 129));
      std::string ex; for (char ch : s.src[i]) { if (ch == '\t') ex += "    "; else ex += ch; }
      cv.text(FONT_C, MX + 135, y, ex, Col::TEXT, W - 2 * MX - 170);
    }
    int n = (int)s.src.size();
    cv.text(FONT_S, MX, H - 85, "سطر " + itos(s.cur + 1) + " / " + itos(n), Col::MUTED);
  }
  void statusDot(int cx, int cy, int state, int r = 15) {
    uint32_t c = state == 0 ? Col::GREEN : state == 1 ? Col::RED : state == 2 ? Col::YELLOW : Col::MUTED;
    if (state == 0) { cv.circle(cx, cy, r, c); cv.line(cx - 7, cy, cx - 2, cy + 6, 3.5f, Col::BG); cv.line(cx - 2, cy + 6, cx + 8, cy - 6, 3.5f, Col::BG); }
    else if (state == 1) { cv.circle(cx, cy, r, c); cv.line(cx - 6, cy - 6, cx + 6, cy + 6, 3.5f, Col::BG); cv.line(cx - 6, cy + 6, cx + 6, cy - 6, 3.5f, Col::BG); }
    else if (state == 2) { cv.circle(cx, cy, r, c, 4); cv.circle(cx, cy, 5, c); }
    else { cv.circle(cx, cy, r, c, 3.5f); cv.line(cx - 7, cy, cx + 7, cy, 3.5f, c); }
  }
  void drawRunLine(const Line& l, int y, int lh) {
    int L0 = MX + 30, R0 = W - MX - 30; size_t sp = l.s.find('\x01'); std::string a = l.s.substr(0, sp), b = sp == std::string::npos ? "" : l.s.substr(sp + 1);
    int ty = y + (lh - FONT_S.size) / 2 - 4;
    switch (l.style) {
      case L_TITLE: statusDot(L0 + 20, y + lh / 2 + 4, l.no, 20); { int x = cv.text(FONT_M, L0 + 56, y + (lh - FONT_M.size) / 2 - 2, a, Col::TEXT, W - 2 * MX - 330); cv.text(FONT_M, x + 16, y + (lh - FONT_M.size) / 2 - 2, b, Col::MUTED); } break;
      case L_STAT: { uint32_t c = l.no == 1 ? Col::GREEN : l.no == 2 ? Col::RED : l.no == 3 ? Col::YELLOW : l.no == 4 ? Col::MUTED : Col::TEXT; cv.text(FONT_S, L0 + 56, ty, a, Col::MUTED); cv.text(FONT_S, L0 + 340, ty, b, c, W - 2 * MX - 440); } break;
      case L_JOB: statusDot(L0 + 20, y + lh / 2, l.no, 13); cv.text(FONT_S, L0 + 56, ty, a, l.no == 1 ? Col::RED : Col::TEXT, W - 2 * MX - 360); cv.textR(FONT_S, R0, ty, b, Col::MUTED); break;
      case L_ART: cv.frame(L0 + 8, y + lh / 2 - 12, 24, 24, 5, 3, Col::MUTED, Col::PANEL); cv.text(FONT_S, L0 + 56, ty, a, Col::TEXT, W - 2 * MX - 400); cv.textR(FONT_S, R0, ty, b, Col::MUTED); break;
      case L_BULLET: cv.text(FONT_S, L0 + 90, ty, l.s, l.no == 1 ? Col::RED : Col::MUTED, W - 2 * MX - 200); break;
      case L_H2: cv.text(FONT_M, L0, y + (lh - FONT_M.size) / 2 - 4, l.s, Col::TEXT); break;
      case L_RULE: cv.fill(MX + 30, y + lh / 2, W - 2 * MX - 60, 2, Col::BORDER); break;
      default: if (!l.s.empty()) cv.text(FONT_S, L0, ty, l.s, Col::MUTED, W - 2 * MX - 60); break;
    }
  }
  void drawFile(Screen& s) {
    if (s.editing) { drawEditor(s); return; }
    int y0 = TOP, rows = fileRows(), lh = 34;
    cv.rrect(MX, y0, W - 2 * MX, BOT - y0, 14, Col::PANEL);
    bool code = !s.md;
    if (code) cv.fill(MX + 110, y0 + 10, 2, BOT - y0 - 20, Col::BORDER);
    int y = y0 + 20;
    for (int i = s.scroll; i < std::min((int)s.lines.size(), s.scroll + rows); i++, y += lh) {
      const Line& l = s.lines[i];
      if (l.style == L_CODE) {
        if (code) { if (l.first) cv.textR(FONT_C, MX + 92, y, itos(l.no), RGB(110, 118, 129)); cv.text(FONT_C, MX + 135, y, l.s, Col::TEXT); }
        else { cv.fill(MX + 30, y - 2, W - 2 * MX - 60, lh, Col::BG); cv.text(FONT_C, MX + 50, y + 2, l.s, RGB(201, 209, 217)); }
        continue;
      }
      if (s.mode == F_RUN && (l.style == L_TITLE || l.style == L_STAT || l.style == L_JOB || l.style == L_ART || l.style == L_BULLET || l.style == L_H2 || l.style == L_RULE || l.style == L_QUOTE || l.style == L_TEXT)) { drawRunLine(l, y, lh); continue; }
      const FFont& f = l.style == L_H1 ? FONT_L : (l.style == L_H2 || l.style == L_H3) ? FONT_M : FONT_S;
      uint32_t c = l.style == L_H1 ? Col::TEXT : l.style == L_H2 ? RGB(121, 192, 255) : l.style == L_H3 ? Col::TEXT : l.style == L_QUOTE ? Col::MUTED : Col::TEXT;
      if (s.mode == F_RUN && l.style == L_BULLET) c = l.s.find("\xE2\x9C\x97") != std::string::npos ? Col::RED : l.s.find("\xE2\x9C\x93") != std::string::npos ? Col::TEXT : Col::MUTED;
      if (s.mode == F_RUN && l.style == L_H2) c = l.s.find("\xE2\x9C\x97") != std::string::npos ? Col::RED : l.s.find("\xE2\x9C\x93") != std::string::npos ? Col::GREEN : Col::YELLOW;
      int ty = y + (lh - f.size) / 2 - 4; if (l.style == L_H1) ty -= 2;
      if (l.style == L_RULE) { cv.fill(MX + 30, y + lh / 2, W - 2 * MX - 60, 2, Col::BORDER); continue; }
      bool rtl = hasRtl(l.s) && !(s.mode == F_RUN && l.style != L_QUOTE); int L0 = MX + 30, R0 = W - MX - 30;
      int ind = (l.style == L_BULLET || l.style == L_QUOTE) ? 50 : 0;
      if (l.style == L_BULLET && l.first) { if (rtl) cv.circle(R0 - 18, y + lh / 2, 5, Col::MUTED); else cv.circle(L0 + 18, y + lh / 2, 5, Col::MUTED); }
      if (l.style == L_QUOTE) { if (rtl) cv.fill(R0 - 20, y, 4, lh, Col::BORDER); else cv.fill(L0 + 16, y, 4, lh, Col::BORDER); }
      if (rtl) cv.textR(f, R0 - ind, ty, l.s, c); else cv.text(f, L0 + ind, ty, l.s, c);
    }
    int n = (int)s.lines.size();
    if (n > rows) { int bh = BOT - y0 - 20, th = std::max(40, bh * rows / n), tyb = y0 + 10 + (bh - th) * s.scroll / std::max(1, n - rows); cv.rrect(W - MX + 30, y0 + 10, 8, bh, 4, Col::PANEL2); cv.rrect(W - MX + 30, tyb, 8, th, 4, Col::MUTED); }
    if (n && s.mode == F_FILE) { char b[96]; snprintf(b, sizeof b, "%d-%d / %d", s.lines[s.scroll].no, s.lines[std::min(n, s.scroll + rows) - 1].no, s.lines.back().no); cv.text(FONT_S, MX, H - 85, b, Col::MUTED); cv.text(FONT_S, MX + 260, H - 85, "\xC2\xB7  " + s.fileMeta, Col::MUTED); }
  }
  void drawLogin(Screen& s) {
    int cx = W / 2;
    if (insecure) cv.textC(FONT_S, cx, H - 150, "تنبيه: اتصال بلايستيشن مع GitHub غير متحقَّق من شهادته. استعمل شبكة بيتك فقط.", RGB(240, 180, 60));
    if (s.userCode.empty()) return;
    cv.textC(FONT_M, cx, TOP + 30, "1. من جوالك أو الكمبيوتر افتح الرابط هذا:", Col::MUTED);
    cv.rrect(cx - 520, TOP + 90, 1040, 90, 16, Col::PANEL);
    cv.textC(FONT_L, cx, TOP + 104, s.verifyUri.substr(s.verifyUri.find("//") == std::string::npos ? 0 : s.verifyUri.find("//") + 2), RGB(88, 166, 255));
    cv.textC(FONT_M, cx, TOP + 230, "2. اكتب الكود هذا:", Col::MUTED);
    int bw = 760; cv.frame(cx - bw / 2, TOP + 290, bw, 150, 20, 4, Col::ACCENT, Col::PANEL2);
    // draw the code big: scale FONT_L glyph row by spacing out characters
    std::string code = s.userCode; int gap = 18, tw = 0; for (char c : code) tw += Canvas::adv(FONT_L, (unsigned char)c) + gap; tw -= gap;
    int x = cx - tw / 2; for (char c : code) { char b[2] = {c, 0}; cv.text(FONT_L, x, TOP + 336, b, Col::TEXT); x += Canvas::adv(FONT_L, (unsigned char)c) + gap; }
    cv.textC(FONT_M, cx, TOP + 490, "3. وافق على الصلاحيات، والبلايستيشن يدخل وحده.", Col::MUTED);
    if (s.err.empty()) { spinner(cx - 220, TOP + 620, 18); cv.text(FONT_S, cx - 180, TOP + 604, "نستنّى موافقتك من GitHub...", Col::MUTED); }
  }
  void drawKeyboard() {
    cv.fill(0, 0, W, H, Col::BG);
    int pw = 1400, px0 = (W - pw) / 2, py0 = 70;
    cv.textR(FONT_M, px0 + pw, py0, kbTitle, Col::TEXT);
    cv.text(FONT_S, px0, py0 + 6, kbLayoutName(kbLayout), Col::MUTED);
    // text box: wrap by characters, track byte offsets for the cursor
    int boxH = kbMulti ? 260 : 96, tx0 = px0 + 24, tw = pw - 48, lh = 40;
    cv.frame(px0, py0 + 54, pw, boxH, 12, 3, Col::ACCENT, Col::PANEL);
    struct Row { size_t a, b; }; std::vector<Row> rows; size_t a = 0; int w = 0;
    for (size_t i = 0; i <= kbText.size();) {
      if (i == kbText.size()) { rows.push_back({a, i}); break; }
      if (kbText[i] == '\n') { rows.push_back({a, i}); a = i + 1; w = 0; i++; continue; }
      int n = u8len((unsigned char)kbText[i]); uint32_t cp = AR::utf8(kbText.substr(i, n).c_str()).empty() ? '?' : AR::utf8(kbText.substr(i, n).c_str())[0];
      int ad = Canvas::adv(FONT_M, cp); if (w + ad > tw && i > a) { rows.push_back({a, i}); a = i; w = 0; }
      w += ad; i += n;
    }
    int curRow = 0; for (size_t r = 0; r < rows.size(); r++) if ((size_t)kbCur >= rows[r].a && (size_t)kbCur <= rows[r].b) curRow = (int)r;
    int maxRows = kbMulti ? 6 : 1, first = std::max(0, curRow - maxRows + 1);
    for (int r = first; r < std::min((int)rows.size(), first + maxRows); r++) {
      std::string piece = kbText.substr(rows[r].a, rows[r].b - rows[r].a); int y = py0 + 54 + 22 + (r - first) * lh; bool rtl = hasRtl(piece);
      if (rtl) cv.textR(FONT_M, tx0 + tw, y, piece, Col::TEXT); else cv.text(FONT_M, tx0, y, piece, Col::TEXT);
      if (r == curRow && std::fmod(t, 1.f) < 0.6f) {
        std::string pre = kbText.substr(rows[r].a, kbCur - rows[r].a); int cxp = rtl ? tx0 + tw - Canvas::width(FONT_M, pre) : tx0 + Canvas::width(FONT_M, pre);
        cv.fill(cxp + 1, y + 2, 3, 36, Col::ACCENT);
      }
    }
    if (kbText.empty()) cv.text(FONT_M, tx0 + 10, py0 + 54 + 22, "", Col::MUTED);
    int ky = py0 + 54 + boxH + 40, kw = 128, kh = 92, gap = 12, rx = px0 + (pw - (10 * kw + 9 * gap)) / 2;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++) {
      bool sel = kr == r && kc == c; int x = rx + c * (kw + gap), y = ky + r * (kh + gap);
      if (sel) cv.frame(x, y, kw, kh, 12, 3, Col::ACCENT, Col::SEL); else cv.rrect(x, y, kw, kh, 12, Col::PANEL2);
      cv.textC(FONT_L, x + kw / 2, y + 16, kbKey(kbLayout, r, c), Col::TEXT);
    }
    std::string sp[KB_SPECIAL] = {kbLayoutName((kbLayout + 1) % 4), "مسافة", "سطر جديد", "مسح حرف", "مسح الكل", "تم"};
    int sw[KB_SPECIAL] = {150, 330, 200, 190, 190, 218}, x = rx, y = ky + 4 * (kh + gap);
    for (int c = 0; c < KB_SPECIAL; c++) {
      bool sel = kr == 4 && kc == c; uint32_t bg = c == 5 ? RGB(35, 134, 54) : Col::PANEL2; uint32_t fg = (c == 2 && !kbMulti) ? Col::MUTED : Col::TEXT;
      if (sel) cv.frame(x, y, sw[c], kh, 12, 3, Col::ACCENT, c == 5 ? RGB(35, 134, 54) : Col::SEL); else cv.rrect(x, y, sw[c], kh, 12, bg);
      cv.textC(FONT_M, x + sw[c] / 2, y + 26, sp[c], fg); x += sw[c] + gap;
    }
    hints({{B_CROSS, "اختيار"}, {B_SQUARE, "مسح"}, {B_TRI, "مسافة"}, {B_L1, "اللغة"}, {B_L2, "تحريك المؤشر"}, {B_R1, "تم"}, {B_CIRCLE, "إلغاء"}});
  }
  void render() {
    dirty = false; cv.clear(Col::BG);
    if (kb) { drawKeyboard(); if (toastT > 0) drawToast(); return; }
    Screen& s = st.back(); header(s);
    if (s.k == S_DIR) drawRepoHeader(s);
    if (s.k == S_LOGIN) drawLogin(s); else if (s.k == S_FILE) drawFile(s); else drawList(s);
    bool empty = s.k == S_FILE ? s.lines.empty() && !s.editing : s.k == S_LOGIN ? s.userCode.empty() : s.items.empty();
    if (s.pending && empty) { spinner(W / 2, 560, 40); cv.textC(FONT_M, W / 2, 630, "جاري التحميل...", Col::MUTED); }
    else if (s.pending && s.k != S_LOGIN) spinner(W - MX - 30, 180, 14);
    if (!s.err.empty()) { int bw = std::min(W - 2 * MX, Canvas::width(FONT_M, s.err) + 80); cv.rrect((W - bw) / 2, 520, bw, 100, 16, RGB(73, 27, 30)); cv.textC(FONT_M, W / 2, 550, s.err, RGB(255, 180, 175)); }
    if (toastT > 0) drawToast();
    switch (s.k) {
      case S_HOME: hints({{B_CROSS, "فتح"}, {B_SQUARE, "كتابة"}, {B_CIRCLE, "رجوع"}}); break;
      case S_LIST: hints({{B_CROSS, "فتح المستودع"}, {B_L1, "صفحة"}, {B_SQUARE, "تحديث"}, {B_TRI, "الرئيسية"}, {B_CIRCLE, "رجوع"}}); break;
      case S_DIR: if (!s.path.empty()) hints({{B_CROSS, "فتح"}, {B_R1, "صفحة"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); else hints({{B_CROSS, "فتح"}, {B_L2, "Issues"}, {B_R1, "PRs"}, {B_R2, "Actions"}, {B_TRI, "README"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); break;
      case S_ISSUES: hints({{B_CROSS, "فتح"}, {B_TRI, s.closedFilter ? "المفتوحة" : "المقفولة"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); break;
      case S_SET: hints({{B_CROSS, "فتح / تعديل"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); break;
      case S_BR: hints({{B_CROSS, "اختيار الفرع"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); break;
      case S_CM: hints({{B_CROSS, "التفاصيل"}, {B_L1, "صفحة"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); break;
      case S_SC: hints({{B_CROSS, "فتح الملف"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); break;
      case S_RUNS: hints({{B_CROSS, "التفاصيل"}, {B_TRI, "إعادة التشغيل"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}}); break;
      case S_LOGIN: hints({{B_CIRCLE, "إلغاء"}}); break;
      case S_FILE:
        if (s.editing) hints({{B_CROSS, "تعديل السطر"}, {B_SQUARE, "سطر جديد"}, {B_R2, "مسح السطر"}, {B_OPTIONS, "حفظ"}, {B_CIRCLE, "خروج"}});
        else if (s.mode == F_ISSUE) hints({{B_CROSS, "رد"}, {B_TRI, s.state == "open" ? "قفل" : "فتح من جديد"}, {B_L1, "صفحة"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}});
        else if (s.mode == F_RUN) hints({{B_TRI, "إعادة التشغيل"}, {B_L1, "صفحة"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}});
        else if (s.mode == F_FILE && loggedIn() && !s.sha.empty()) hints({{B_TRI, "تعديل"}, {B_L1, "صفحة"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}});
        else hints({{B_L1, "صفحة"}, {B_SQUARE, "تحديث"}, {B_CIRCLE, "رجوع"}});
        break;
    }
  }
  void drawToast() { int bw = std::min(W - 2 * MX, Canvas::width(FONT_M, toast) + 80); cv.rrect((W - bw) / 2, BOT - 120, bw, 80, 16, RGB(48, 54, 61)); cv.textC(FONT_M, W / 2, BOT - 98, toast, Col::TEXT); }
};
