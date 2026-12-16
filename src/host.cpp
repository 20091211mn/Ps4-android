// Host test: runs the real app logic with offline API responses and scripted button presses,
// saving screenshots as PPM. Build: g++ -O2 -std=c++17 src/host.cpp -o host
// Run:   ./host fixtures out "X shot:home D X wait shot:user ..."
#include "app.h"
#include <map>
#include <sstream>
#include <sys/stat.h>

static std::map<std::string, std::vector<std::string>> idx; // key -> responses served in order (last one repeats)
static std::map<std::string, size_t> served;
static std::vector<std::string> log_;
static std::string fixDir;
static bool netDown = false;

static void serve(App& a) {
  while (!a.out.empty()) {
    Req r = a.out.front(); a.out.pop_front();
    Resp p; p.id = r.id; p.status = 0;
    if (netDown) p.err = "0x80410104";
    std::string key = r.method == "GET" ? r.url : r.method + " " + r.url;
    log_.push_back(key + (r.body.empty() ? "" : "  " + r.body.substr(0, 160)) + (r.auth.empty() ? "" : "  [auth]"));
    if (netDown) {}
    else if (idx.count(key)) { auto& v = idx[key]; size_t i = std::min(served[key]++, v.size() - 1); std::string f = v[i]; p.status = 200; if (f.rfind("status", 0) == 0) { p.status = atoi(f.c_str() + 6); f = f.substr(f.find(':') + 1); } p.body = a.readFile(fixDir + "/" + f); }
    else { p.status = 404; p.body = "{\"message\":\"Not Found\"}"; fprintf(stderr, "  [404] %s\n", key.c_str()); }
    a.onResponse(p);
  }
}
static void shot(App& a, const std::string& path) {
  a.render(); FILE* f = fopen(path.c_str(), "wb"); fprintf(f, "P6\n%d %d\n255\n", a.cv.W, a.cv.H);
  for (uint32_t p : a.cv.px) { unsigned char c[3] = {(unsigned char)(p & 255), (unsigned char)((p >> 8) & 255), (unsigned char)((p >> 16) & 255)}; fwrite(c, 1, 3, f); }
  fclose(f); printf("shot %s\n", path.c_str());
}
int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: host fixtures outdir script\n"); return 1; }
  fixDir = argv[1]; std::string outDir = argv[2]; mkdir(outDir.c_str(), 0755);
  std::string ix; { App tmp; ix = tmp.readFile(fixDir + "/index.txt"); }
  std::istringstream is(ix); std::string line;
  while (std::getline(is, line)) { size_t t = line.find('\t'); if (t != std::string::npos) idx[line.substr(0, t)].push_back(line.substr(t + 1)); }
  std::string data = outDir + "/data"; mkdir(data.c_str(), 0755);
  static App a; a.init(data);
  std::map<std::string, uint32_t> B = {{"U", B_UP}, {"D", B_DOWN}, {"L", B_LEFT}, {"R", B_RIGHT}, {"X", B_CROSS}, {"O", B_CIRCLE}, {"T", B_TRI}, {"S", B_SQUARE}, {"L1", B_L1}, {"R1", B_R1}, {"L2", B_L2}, {"R2", B_R2}, {"OPT", B_OPTIONS}};
  std::istringstream sc(argv[3]); std::string tok; bool hold = false;
  while (sc >> tok) {
    if (tok.rfind("shot:", 0) == 0) { shot(a, outDir + "/" + tok.substr(5) + ".ppm"); continue; }
    if (tok == "wait") { a.update(0, 0.016f); serve(a); continue; }
    if (tok == "hold") { hold = true; continue; }                // next request stays pending (spinner shot)
    if (tok == "netdown") { netDown = true; continue; }
    if (tok == "netup") { netDown = false; continue; }
    if (tok.rfind("type:", 0) == 0) { a.query = tok.substr(5); a.buildHome(); continue; }
    if (tok.rfind("kb:", 0) == 0) { a.kbText = tok.substr(3); for (auto& c : a.kbText) if (c == '~') c = ' '; a.kbCur = (int)a.kbText.size(); continue; }  // fill the on-screen keyboard
    if (tok.rfind("tick:", 0) == 0) { float sec = (float)atof(tok.c_str() + 5); for (float x = 0; x < sec; x += 0.25f) { a.update(0, 0.25f); serve(a); } continue; }
    if (!B.count(tok)) { fprintf(stderr, "bad token %s\n", tok.c_str()); return 2; }
    a.update(B[tok], 0.016f); a.update(0, 0.016f);
    if (hold) { hold = false; a.t = 0.7f; } else serve(a);
  }
  // sanity: every screen renders without crashing at every state reached
  for (auto& l : log_) printf("  req %s\n", l.c_str());
  printf("ok screens=%zu pending=%zu\n", a.st.size(), a.pend.size());
  return 0;
}
