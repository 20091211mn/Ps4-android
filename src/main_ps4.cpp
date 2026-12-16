// RepoView for PS4 (OpenOrbis homebrew).
// The UI is drawn by the CPU into a 1920x1080 buffer; Piglet (GLES2 on the PS4 GPU) shows it.
// Networking (sceHttp + sceSsl) runs on a worker thread so the UI never freezes.
// GPU setup and pad init follow the war project's native/src/main_ps4.cpp, which runs on real hardware.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <pthread.h>
#include <string>
#include <orbis/libkernel.h>
#include <orbis/Pigletv2VSH.h>
#include <orbis/SystemService.h>
#include <orbis/Sysmodule.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/Http.h>
#include <orbis/Ssl.h>
#include <orbis/Net.h>
#include "app.h"
#include "cacerts.h"
struct RvHttpsData { char* ptr; size_t size; };

#define OUT_W 1920
#define OUT_H 1080
static const char* DATA_DIR = "/data/repoview";

static void rlog(const char* f, ...) {
  FILE* fp = fopen("/data/repoview/log.txt", "a"); if (!fp) return;
  va_list a; va_start(a, f); vfprintf(fp, f, a); va_end(a); fputc('\n', fp); fclose(fp);
}

// ================= GPU (Piglet) =================
struct NikShader { char* ident; unsigned char hash[16]; uint64_t len; unsigned char* code; };
extern "C" NikShader scePrecompiledShaderEntries[];
static EGLDisplay gD = EGL_NO_DISPLAY; static EGLSurface gS = EGL_NO_SURFACE; static EGLContext gC = EGL_NO_CONTEXT;
static GLuint gTex = 0, gProg = 0; static GLint uMV = -1, uPR = -1, uTS = -1, uSam = -1, uOp = -1, aV = -1;

static bool fetchSh(const char* n, unsigned char*& p, uint64_t& l) {
  for (NikShader* e = scePrecompiledShaderEntries; e->ident; ++e) if (!strcmp(n, e->ident)) { p = e->code; l = e->len; return true; }
  return false;
}
static bool glInit() {
  int mret = 0; const char* rw = sceKernelGetFsSandboxRandomWord(); std::string pre = std::string("/") + (rw ? rw : "") + "/common/lib/";
  if ((int)sceKernelLoadStartModule((pre + "libScePigletv2VSH.sprx").c_str(), 0, NULL, 0, NULL, &mret) < 0) { rlog("piglet load fail"); return false; }
  if ((int)sceKernelLoadStartModule((pre + "libScePrecompiledShaders.sprx").c_str(), 0, NULL, 0, NULL, &mret) < 0) { rlog("shaders load fail"); return false; }
  OrbisPglConfig c; memset(&c, 0, sizeof(c)); c.size = sizeof(c);
  c.flags = ORBIS_PGL_FLAGS_USE_COMPOSITE_EXT | ORBIS_PGL_FLAGS_USE_FLEXIBLE_MEMORY | 0x60; c.processOrder = 1;
  c.systemSharedMemorySize = 64 * 1024 * 1024; c.videoSharedMemorySize = 128 * 1024 * 1024; c.maxMappedFlexibleMemory = 64 * 1024 * 1024;
  c.drawCommandBufferSize = 1 * 1024 * 1024; c.lcueResourceBufferSize = 1 * 1024 * 1024;
  c.dbgPosCmd_0x40 = OUT_W; c.dbgPosCmd_0x44 = OUT_H; c.dbgPosCmd_0x48 = 0; c.dbgPosCmd_0x4C = 0; c.unk_0x5C = 2;
  if (!scePigletSetConfigurationVSH(&c)) { rlog("piglet config fail"); return false; }
  OrbisPglWindow w = {0, (khronos_uint32_t)OUT_W, (khronos_uint32_t)OUT_H};
  EGLint at[] = {EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 0, EGL_STENCIL_SIZE, 0, EGL_SAMPLE_BUFFERS, 0, EGL_SAMPLES, 0,
                 EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_NONE};
  const EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; const EGLint wa[] = {EGL_RENDER_BUFFER, EGL_BACK_BUFFER, EGL_NONE};
  EGLConfig cfg; EGLint nc = 0, maj = 0, mi = 0;
  gD = eglGetDisplay(EGL_DEFAULT_DISPLAY); if (gD == EGL_NO_DISPLAY) { rlog("no display"); return false; }
  if (!eglInitialize(gD, &maj, &mi)) { rlog("egl init fail 0x%x", eglGetError()); return false; }
  eglBindAPI(EGL_OPENGL_ES_API); eglSwapInterval(gD, 0);
  if (!eglChooseConfig(gD, at, &cfg, 1, &nc) || nc < 1) { rlog("choose config fail"); return false; }
  gS = eglCreateWindowSurface(gD, cfg, &w, wa); if (gS == EGL_NO_SURFACE) { rlog("surface fail 0x%x", eglGetError()); return false; }
  gC = eglCreateContext(gD, cfg, EGL_NO_CONTEXT, ca); if (gC == EGL_NO_CONTEXT) { rlog("context fail"); return false; }
  if (!eglMakeCurrent(gD, gS, gS, gC)) { rlog("makecurrent fail"); return false; }
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE); sceSystemServiceHideSplashScreen();
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glGenTextures(1, &gTex); glBindTexture(GL_TEXTURE_2D, gTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, OUT_W, OUT_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  unsigned char *vp, *fp; uint64_t vl, fl;
  if (!fetchSh("texmap/v_2.vert", vp, vl) || !fetchSh("texmap/f_2.frag", fp, fl)) { rlog("shader entries missing"); return false; }
  GLuint fs = glCreateShader(GL_FRAGMENT_SHADER), vs = glCreateShader(GL_VERTEX_SHADER); gProg = glCreateProgram();
  glShaderBinary(1, &vs, 0, vp, vl); glShaderBinary(1, &fs, 0, fp, fl); glAttachShader(gProg, vs); glAttachShader(gProg, fs); glLinkProgram(gProg);
  if (glGetError()) { rlog("shader link fail"); return false; }
  uMV = glGetUniformLocation(gProg, "u_modelViewMatrix"); uPR = glGetUniformLocation(gProg, "u_projectionMatrix"); uTS = glGetUniformLocation(gProg, "u_textureSpaceMatrix");
  uSam = glGetUniformLocation(gProg, "s_sampler"); uOp = glGetUniformLocation(gProg, "u_opacity"); aV = glGetAttribLocation(gProg, "a_vertex");
  if (uMV < 0 || uPR < 0 || uTS < 0 || uSam < 0 || uOp < 0 || aV < 0) { rlog("uniform lookup fail"); return false; }
  rlog("gpu ok");
  return true;
}
static void present(const uint32_t* px, bool upload) {
  glViewport(0, 0, OUT_W, OUT_H); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
  glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
  glBindTexture(GL_TEXTURE_2D, gTex);
  if (upload) glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, OUT_W, OUT_H, GL_RGBA, GL_UNSIGNED_BYTE, px);
  static const GLfloat v[] = {0, 1, 0, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 0, 1, 0};
  GLfloat id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  GLfloat mv[16] = {(GLfloat)OUT_W, 0, 0, 0, 0, (GLfloat)OUT_H, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  GLfloat pr[16] = {2.f / OUT_W, 0, 0, 0, 0, -2.f / OUT_H, 0, 0, 0, 0, -1, 0, -1, 1, 0, 1};
  glUseProgram(gProg); glUniform1f(uOp, 1.f); glUniformMatrix4fv(uMV, 1, GL_FALSE, mv); glUniformMatrix4fv(uPR, 1, GL_FALSE, pr); glUniformMatrix4fv(uTS, 1, GL_FALSE, id);
  glVertexAttribPointer(aV, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), v); glEnableVertexAttribArray(aV);
  glActiveTexture(GL_TEXTURE0); glUniform1i(uSam, 0); glDrawArrays(GL_TRIANGLES, 0, 6);
  eglSwapBuffers(gD, gS);
}

// ================= Network (worker thread) =================
static int httpCtx = -1; static int sslLoose = 0;
static pthread_mutex_t qm = PTHREAD_MUTEX_INITIALIZER;
static std::deque<Req> qIn; static std::deque<Resp> qOut;

static int acceptAnyCert(int, unsigned int, void* const[], int, void*) { return 0; } // 0 = SCE_OK: accept and continue (non-zero aborts the connection)
static bool netInit() {
  if (sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET) < 0) return false;
  if (sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP) < 0) return false;
  if (sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL) < 0) return false;
  sceNetInit();
  int mem = sceNetPoolCreate("repoview", 64 * 1024, 0); if (mem < 0) { rlog("net pool 0x%x", mem); return false; }
  int ssl = sceSslInit(SSL_POOLSIZE * 4); if (ssl < 0) { rlog("ssl init 0x%x", ssl); return false; }
  httpCtx = sceHttpInit(mem, ssl, LIBHTTP_POOLSIZE * 4); if (httpCtx < 0) { rlog("http init 0x%x", httpCtx); return false; }
  { // add the root CAs GitHub needs (the console's built-in list is old). Try several formats, log each result.
    static RvHttpsData items[CA_COUNT]; static RvHttpsData* list[CA_COUNT]; int lr = -1;
    for (int i = 0; i < CA_COUNT; i++) { items[i].ptr = (char*)CA_PTR[i]; items[i].size = CA_LEN[i]; list[i] = &items[i]; }
    lr = sceHttpsLoadCert(httpCtx, CA_COUNT, list, NULL, NULL); rlog("load CAs DER all (%d) -> 0x%x", (int)CA_COUNT, (unsigned)lr);
    if (lr != 0) {
      for (int i = 0; i < CA_COUNT; i++) { items[i].ptr = (char*)PEM_PTR[i]; items[i].size = PEM_LEN[i]; list[i] = &items[i]; }
      lr = sceHttpsLoadCert(httpCtx, CA_COUNT, list, NULL, NULL); rlog("load CAs PEM all -> 0x%x", (unsigned)lr);
    }
    if (lr != 0) for (int i = 0; i < CA_COUNT; i++) { // one by one, DER then PEM
      items[i].ptr = (char*)CA_PTR[i]; items[i].size = CA_LEN[i]; RvHttpsData* one[1] = {&items[i]};
      int r1 = sceHttpsLoadCert(httpCtx, 1, one, NULL, NULL);
      int r2 = 1; if (r1 != 0) { items[i].ptr = (char*)PEM_PTR[i]; items[i].size = PEM_LEN[i]; r2 = sceHttpsLoadCert(httpCtx, 1, one, NULL, NULL); }
      rlog("load CA #%d der 0x%x pem 0x%x", i, (unsigned)r1, (unsigned)r2);
    }
  }
  return true;
}
static Resp doReq(const Req& r, int mode) {
  bool loose = mode != 0;
  Resp out; out.id = r.id; out.status = 0; char eb[32];
  int tpl = sceHttpCreateTemplate(httpCtx, "RepoView-PS4/1.0", ORBIS_HTTP_VERSION_1_1, 1);
  if (tpl < 0) { snprintf(eb, sizeof eb, "0x%08X", tpl); out.err = eb; return out; }
  if (mode == 1) sceHttpsSetSslCallback(tpl, acceptAnyCert, NULL);
  if (mode == 2) { int dr = sceHttpsDisableOption(tpl, 0x1F); if (dr != 0) rlog("disable ssl options -> 0x%x", (unsigned)dr); }
  sceHttpSetConnectTimeOut(tpl, 15 * 1000 * 1000); sceHttpSetSendTimeOut(tpl, 30 * 1000 * 1000); sceHttpSetResolveTimeOut(tpl, 15 * 1000 * 1000);
  int conn = sceHttpCreateConnectionWithURL(tpl, r.url.c_str(), true), req = -1;
  if (conn < 0) { snprintf(eb, sizeof eb, "0x%08X", conn); out.err = eb; goto done; }
  req = sceHttpCreateRequestWithURL2(conn, r.method.empty() ? "GET" : r.method.c_str(), r.url.c_str(), (uint64_t)r.body.size());
  if (req < 0) { snprintf(eb, sizeof eb, "0x%08X", req); out.err = eb; goto done; }
  if (r.url.find("api.github.com") != std::string::npos) {
    sceHttpAddRequestHeader(req, "Accept", r.raw ? "application/vnd.github.raw" : "application/vnd.github+json", 0);
    sceHttpAddRequestHeader(req, "X-GitHub-Api-Version", "2022-11-28", 0);
  } else if (r.url.find("github.com/login") != std::string::npos) {
    sceHttpAddRequestHeader(req, "Accept", "application/json", 0);
  }
  if (!r.body.empty()) sceHttpAddRequestHeader(req, "Content-Type", "application/json", 0);
  if (!r.auth.empty()) sceHttpAddRequestHeader(req, "Authorization", r.auth.c_str(), 0);
  {
    int ret = sceHttpSendRequest(req, r.body.empty() ? NULL : r.body.data(), r.body.size());
    if (ret < 0) { snprintf(eb, sizeof eb, "0x%08X", ret); out.err = eb; int se = 0; unsigned sd = 0; int gr = ((int (*)(int, int*, unsigned int*))sceHttpsGetSslError)(req, &se, &sd); rlog("ssl error ret 0x%x err 0x%x detail 0x%x", (unsigned)gr, (unsigned)se, sd); goto done; }
    int32_t st = 0; sceHttpGetStatusCode(req, &st); out.status = st;
    static char buf[64 * 1024];
    for (;;) {
      int n = sceHttpReadData(req, buf, sizeof buf);
      if (n < 0) { snprintf(eb, sizeof eb, "0x%08X", n); out.err = eb; break; }
      if (n == 0) break;
      out.body.append(buf, n);
      if (out.body.size() > (r.url.find("zipball") != std::string::npos ? 40u : 4u) * 1024 * 1024) break;
    }
  }
done:
  if (req >= 0) sceHttpDeleteRequest(req);
  if (conn >= 0) sceHttpDeleteConnection(conn);
  sceHttpDeleteTemplate(tpl);
  return out;
}
static void* netThread(void*) {
  bool ok = netInit(); rlog("net init %d", (int)ok);
  for (;;) {
    Req r; bool have = false;
    pthread_mutex_lock(&qm); if (!qIn.empty()) { r = qIn.front(); qIn.pop_front(); have = true; } pthread_mutex_unlock(&qm);
    if (!have) { sceKernelUsleep(10000); continue; }
    Resp p;
    if (!ok) { p.id = r.id; p.status = 0; p.err = "net init"; }
    else {
      p = doReq(r, sslLoose);
      // The console's TLS stack may reject GitHub's certificate chain (0x80431073). Retry without verification
      // (two different ways) and remember what worked so the UI can warn the user.
      if (!p.err.empty() && p.status == 0 && !sslLoose) {
        for (int m = 1; m <= 2; m++) { Resp q = doReq(r, m); rlog("retry mode %d -> status %d err %s", m, q.status, q.err.c_str()); if (q.err.empty()) { sslLoose = m; p = q; break; } }
        if (!sslLoose && r.method == "POST") { // diagnostics: is it the host or the POST?
          Req g; g.id = 0; g.method = "GET"; g.url = "https://github.com/login/device"; Resp a1 = doReq(g, 1); rlog("probe GET github.com cb -> %d %s", a1.status, a1.err.c_str());
          Resp a2 = doReq(g, 2); rlog("probe GET github.com opt -> %d %s", a2.status, a2.err.c_str());
          Req m2; m2.id = 0; m2.method = "POST"; m2.url = "https://api.github.com/markdown"; m2.body = "{\"text\":\"x\"}"; Resp a3 = doReq(m2, 0); rlog("probe POST api markdown strict -> %d %s", a3.status, a3.err.c_str());
        }
      }
    }
    rlog("%s %s -> %d %s (%u bytes)", r.method.c_str(), r.url.c_str(), p.status, p.err.c_str(), (unsigned)p.body.size());
    pthread_mutex_lock(&qm); qOut.push_back(p); pthread_mutex_unlock(&qm);
  }
  return NULL;
}

// ================= main =================
int main(int, char**) {
  mkdir(DATA_DIR, 0777);
  rlog("== RepoView %s start (built %s %s) ==", VERSION_STR, __DATE__, __TIME__);
  int uid = 0, padH = -1;
  {
    int m1 = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE), m2 = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);
    rlog("modules 0x%x 0x%x", (unsigned)m1, (unsigned)m2);
    OrbisUserServiceInitializeParams up; up.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    int u = sceUserServiceInitialize(&up); int g = sceUserServiceGetInitialUser(&uid); rlog("userservice 0x%x user 0x%x uid %d", (unsigned)u, (unsigned)g, uid);
    int pi = scePadInit(); padH = scePadOpen(uid, 0, 0, NULL); rlog("padinit 0x%x open %d", (unsigned)pi, padH);
  }
  if (!glInit()) { rlog("glInit FAILED"); for (;;) sceKernelUsleep(100000); }
  static App app; app.init(DATA_DIR);
  pthread_t nt; pthread_create(&nt, NULL, netThread, NULL);

  uint64_t last = sceKernelGetProcessTime();
  bool everInput = false, overlay = false; int frame = 0, lastRet = 0, tries = 0; unsigned lastBtn = 0; int connectedN = 0;
  for (;;) {
    frame++; bool hb = frame <= 3 || frame % 300 == 0; if (hb) rlog("frame %d begin", frame);
    OrbisPadData pd; memset(&pd, 0, sizeof pd);
    if (padH >= 0) lastRet = scePadReadState(padH, &pd);
    // no input yet: keep trying other users (system user 0xFF, every logged-in user) and other pad indexes
    if (!everInput && frame % 90 == 0) {
      static const int cand[] = {-1, 0xFF, 1, 2, 3, 4};
      OrbisUserServiceLoginUserIdList ul; memset(&ul, 0xFF, sizeof ul); sceUserServiceGetLoginUserIdList(&ul);
      int n = tries++ % 6, u = cand[n]; if (u == -1) u = uid; if (n >= 2 && n - 2 < 4 && ul.userId[n - 2] != -1) u = ul.userId[n - 2];
      if (padH >= 0 && (!pd.connected)) { scePadClose(padH); padH = -1; }
      if (padH < 0) { padH = scePadOpen(u, 0, 0, NULL); rlog("reopen pad user %d -> %d", u, padH); }
    }
    if (hb) rlog("frame %d pad ret 0x%x connected %d btn 0x%x", frame, (unsigned)lastRet, (int)pd.connected, (unsigned)pd.buttons);
    if (pd.connected) connectedN++;
    lastBtn = pd.buttons;
    uint32_t b = pd.buttons, h = 0;
    if (b & ORBIS_PAD_BUTTON_UP) h |= B_UP; if (b & ORBIS_PAD_BUTTON_DOWN) h |= B_DOWN;
    if (b & ORBIS_PAD_BUTTON_LEFT) h |= B_LEFT; if (b & ORBIS_PAD_BUTTON_RIGHT) h |= B_RIGHT;
    if (b & ORBIS_PAD_BUTTON_CROSS) h |= B_CROSS; if (b & ORBIS_PAD_BUTTON_CIRCLE) h |= B_CIRCLE;
    if (b & ORBIS_PAD_BUTTON_TRIANGLE) h |= B_TRI; if (b & ORBIS_PAD_BUTTON_SQUARE) h |= B_SQUARE;
    if (b & ORBIS_PAD_BUTTON_L1) h |= B_L1; if (b & ORBIS_PAD_BUTTON_R1) h |= B_R1;
    if (b & ORBIS_PAD_BUTTON_L2) h |= B_L2; if (b & ORBIS_PAD_BUTTON_R2) h |= B_R2;
    if (b & ORBIS_PAD_BUTTON_OPTIONS) h |= B_OPTIONS;
    if (pd.connected) { // left stick works like the d-pad
      int sx = (int)pd.leftStick.x - 128, sy = (int)pd.leftStick.y - 128;
      if (sy < -80) h |= B_UP; if (sy > 80) h |= B_DOWN; if (sx < -80) h |= B_LEFT; if (sx > 80) h |= B_RIGHT;
    }
    if (h && !everInput) { everInput = true; rlog("first input 0x%x pad %d", (unsigned)b, padH); }
    uint64_t now = sceKernelGetProcessTime(); float dt = (now - last) / 1e6f; last = now; if (dt > 0.1f) dt = 0.1f;
    app.insecure = sslLoose != 0; app.update(h, dt); if (hb) rlog("frame %d updated", frame);
    pthread_mutex_lock(&qm);
    while (!app.out.empty()) { qIn.push_back(app.out.front()); app.out.pop_front(); }
    std::deque<Resp> got; got.swap(qOut);
    pthread_mutex_unlock(&qm);
    for (auto& r : got) app.onResponse(r);
    bool up = app.dirty; if (up) { app.render(); overlay = false; }
    if (!everInput && frame > 120) { // diagnostics on screen until the first button press
      char t[160]; snprintf(t, sizeof t, "pad=%d ret=0x%x connected=%d btn=0x%x  press any button", padH, (unsigned)lastRet, connectedN, lastBtn);
      app.cv.fill(0, 1040, 1100, 40, 0xFF000000); app.cv.text(FONT_S, 20, 1046, t, 0xFF00FFFF); up = true; overlay = true;
    } else if (everInput && overlay) { app.dirty = true; overlay = false; }
    if (hb) rlog("frame %d presenting up=%d", frame, (int)up);
    present(app.cv.px.data(), up); 
    if (hb) rlog("frame %d presented", frame);
    { uint64_t e = sceKernelGetProcessTime() - now; if (e < 16000) sceKernelUsleep(16000 - (unsigned)e); } // ~60 fps pacing (swap interval is 0)
  }
  return 0;
}
