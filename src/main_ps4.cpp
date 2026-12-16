// PS4Droid - Android Emulator / Launcher Shell for PS4 (OpenOrbis + Piglet GLES2)
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <string>
#include <vector>
#include <algorithm>
#include <orbis/libkernel.h>
#include <orbis/Pigletv2VSH.h>
#include <orbis/SystemService.h>
#include <orbis/Sysmodule.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include "gfx.h"

#define OUT_W 1920
#define OUT_H 1080

// ================= GPU (Piglet) =================
struct NikShader { char* ident; unsigned char hash[16]; uint64_t len; unsigned char* code; };
extern "C" NikShader scePrecompiledShaderEntries[];
static EGLDisplay gD = EGL_NO_DISPLAY;
static EGLSurface gS = EGL_NO_SURFACE;
static EGLContext gC = EGL_NO_CONTEXT;
static GLuint gTex = 0, gProg = 0;
static GLint uMV = -1, uPR = -1, uTS = -1, uSam = -1, uOp = -1, aV = -1;

static bool fetchSh(const char* n, unsigned char*& p, uint64_t& l) {
  for (NikShader* e = scePrecompiledShaderEntries; e->ident; ++e)
    if (!strcmp(n, e->ident)) { p = e->code; l = e->len; return true; }
  return false;
}

static bool glInit() {
  int mret = 0;
  const char* rw = sceKernelGetFsSandboxRandomWord();
  std::string pre = std::string("/") + (rw ? rw : "") + "/common/lib/";
  if ((int)sceKernelLoadStartModule((pre + "libScePigletv2VSH.sprx").c_str(), 0, NULL, 0, NULL, &mret) < 0) return false;
  if ((int)sceKernelLoadStartModule((pre + "libScePrecompiledShaders.sprx").c_str(), 0, NULL, 0, NULL, &mret) < 0) return false;

  OrbisPglConfig c; memset(&c, 0, sizeof(c));
  c.size = sizeof(c);
  c.flags = ORBIS_PGL_FLAGS_USE_COMPOSITE_EXT | ORBIS_PGL_FLAGS_USE_FLEXIBLE_MEMORY | 0x60;
  c.processOrder = 1;
  c.systemSharedMemorySize = 64 * 1024 * 1024;
  c.videoSharedMemorySize = 128 * 1024 * 1024;
  c.maxMappedFlexibleMemory = 64 * 1024 * 1024;
  c.drawCommandBufferSize = 1 * 1024 * 1024;
  c.lcueResourceBufferSize = 1 * 1024 * 1024;
  c.dbgPosCmd_0x40 = OUT_W; c.dbgPosCmd_0x44 = OUT_H; c.unk_0x5C = 2;
  if (!scePigletSetConfigurationVSH(&c)) return false;

  OrbisPglWindow w = {0, (khronos_uint32_t)OUT_W, (khronos_uint32_t)OUT_H};
  EGLint at[] = {EGL_RED_SIZE,8, EGL_GREEN_SIZE,8, EGL_BLUE_SIZE,8, EGL_ALPHA_SIZE,8,
                 EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE,EGL_WINDOW_BIT, EGL_NONE};
  const EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
  const EGLint wa[] = {EGL_RENDER_BUFFER, EGL_BACK_BUFFER, EGL_NONE};
  EGLConfig cfg; EGLint nc = 0, maj = 0, mi = 0;

  gD = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if (gD == EGL_NO_DISPLAY || !eglInitialize(gD, &maj, &mi)) return false;
  eglBindAPI(EGL_OPENGL_ES_API);
  eglSwapInterval(gD, 0);
  if (!eglChooseConfig(gD, at, &cfg, 1, &nc) || nc < 1) return false;
  gS = eglCreateWindowSurface(gD, cfg, &w, wa);
  gC = eglCreateContext(gD, cfg, EGL_NO_CONTEXT, ca);
  if (gS == EGL_NO_SURFACE || gC == EGL_NO_CONTEXT || !eglMakeCurrent(gD, gS, gS, gC)) return false;

  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
  sceSystemServiceHideSplashScreen();

  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glGenTextures(1, &gTex);
  glBindTexture(GL_TEXTURE_2D, gTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, OUT_W, OUT_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  unsigned char *vp, *fp; uint64_t vl, fl;
  if (!fetchSh("texmap/v_2.vert", vp, vl) || !fetchSh("texmap/f_2.frag", fp, fl)) return false;
  GLuint fs = glCreateShader(GL_FRAGMENT_SHADER), vs = glCreateShader(GL_VERTEX_SHADER);
  gProg = glCreateProgram();
  glShaderBinary(1, &vs, 0, vp, vl);
  glShaderBinary(1, &fs, 0, fp, fl);
  glAttachShader(gProg, vs); glAttachShader(gProg, fs);
  glLinkProgram(gProg);

  uMV = glGetUniformLocation(gProg, "u_modelViewMatrix");
  uPR = glGetUniformLocation(gProg, "u_projectionMatrix");
  uTS = glGetUniformLocation(gProg, "u_textureSpaceMatrix");
  uSam = glGetUniformLocation(gProg, "s_sampler");
  uOp = glGetUniformLocation(gProg, "u_opacity");
  aV = glGetAttribLocation(gProg, "a_vertex");
  return (uMV >= 0 && uPR >= 0 && uTS >= 0 && uSam >= 0 && uOp >= 0 && aV >= 0);
}

static void present(const uint32_t* px, bool upload) {
  glViewport(0, 0, OUT_W, OUT_H);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
  glBindTexture(GL_TEXTURE_2D, gTex);
  if (upload) glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, OUT_W, OUT_H, GL_RGBA, GL_UNSIGNED_BYTE, px);
  static const GLfloat v[] = {0,1,0,1, 1,0,1,0, 0,0,0,0, 0,1,0,1, 1,1,1,1, 1,0,1,0};
  GLfloat id[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  GLfloat mv[16] = {(GLfloat)OUT_W,0,0,0, 0,(GLfloat)OUT_H,0,0, 0,0,1,0, 0,0,0,1};
  GLfloat pr[16] = {2.f/OUT_W,0,0,0, 0,-2.f/OUT_H,0,0, 0,0,-1,0, -1,1,0,1};
  glUseProgram(gProg);
  glUniform1f(uOp, 1.f);
  glUniformMatrix4fv(uMV, 1, GL_FALSE, mv);
  glUniformMatrix4fv(uPR, 1, GL_FALSE, pr);
  glUniformMatrix4fv(uTS, 1, GL_FALSE, id);
  glVertexAttribPointer(aV, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), v);
  glEnableVertexAttribArray(aV);
  glActiveTexture(GL_TEXTURE0);
  glUniform1i(uSam, 0);
  glDrawArrays(GL_TRIANGLES, 0, 6);
  eglSwapBuffers(gD, gS);
}

// ================= Android Target Scanner & Hook =================
struct AndroidItem {
  std::string name;
  std::string path;
  std::string kind;
};

static bool endsWith(const std::string& s, const char* ext) {
  size_t n = strlen(ext);
  if (s.size() < n) return false;
  return strcasecmp(s.c_str() + s.size() - n, ext) == 0;
}

static void scanDir(const char* dirPath, std::vector<AndroidItem>& out) {
  DIR* d = opendir(dirPath);
  if (!d) return;
  struct dirent* e;
  while ((e = readdir(d)) != NULL) {
    if (e->d_name[0] == '.') continue;
    std::string nm = e->d_name;
    std::string full = std::string(dirPath) + "/" + nm;
    if (endsWith(nm, ".apk")) out.push_back({nm, full, "APK"});
    else if (endsWith(nm, ".img")) out.push_back({nm, full, "IMG"});
    else if (endsWith(nm, ".iso")) out.push_back({nm, full, "ISO"});
  }
  closedir(d);
}

static std::string statusMsg = "جاهز — ضع ملفات .apk أو .img في /data/android أو /mnt/usb0/android";

static void launchAndroidTarget(const AndroidItem& item) {
  // TODO: هنا يتم ربط محرك المحاكاة (QEMU / ART / Linux Payload Loader)
  statusMsg = "تم تحديد: " + item.name + " (" + item.kind + ") — بانتظار ربط نواة التشغيل";
}

// ================= Main =================
int main(int, char**) {
  mkdir("/data/android", 0777);

  int uid = 0, padH = -1;
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);
  OrbisUserServiceInitializeParams up;
  up.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
  sceUserServiceInitialize(&up);
  sceUserServiceGetInitialUser(&uid);
  scePadInit();
  padH = scePadOpen(uid, 0, 0, NULL);

  if (!glInit()) { for (;;) sceKernelUsleep(100000); }

  Canvas cv;
  cv.init(OUT_W, OUT_H);

  std::vector<AndroidItem> items;
  auto rescan = [&]() {
    items.clear();
    scanDir("/data/android", items);
    scanDir("/mnt/usb0/android", items);
  };
  rescan();

  int sel = 0;
  bool dirty = true;
  uint32_t prevB = 0;

  for (;;) {
    OrbisPadData pd;
    memset(&pd, 0, sizeof(pd));
    if (padH >= 0) scePadReadState(padH, &pd);
    uint32_t b = pd.buttons;
    uint32_t pressed = b & ~prevB;
    prevB = b;

    if (!items.empty()) {
      if (pressed & ORBIS_PAD_BUTTON_UP)   { sel = (sel - 1 + (int)items.size()) % (int)items.size(); dirty = true; }
      if (pressed & ORBIS_PAD_BUTTON_DOWN) { sel = (sel + 1) % (int)items.size(); dirty = true; }
      if (pressed & ORBIS_PAD_BUTTON_CROSS) { launchAndroidTarget(items[sel]); dirty = true; }
    }
    if (pressed & ORBIS_PAD_BUTTON_SQUARE) {
      rescan();
      sel = 0;
      statusMsg = "تم تحديث القائمة (" + std::to_string(items.size()) + " ملفات)";
      dirty = true;
    }

    if (dirty) {
      cv.clear(Col::BG);
      // الشريط العلوي
      cv.rrect(60, 40, 1800, 100, 16, Col::PANEL);
      cv.text(FONT_S, 100, 68, "PS4Droid — Android Launcher Shell (OrbisOS / Piglet)", Col::GREEN);

      // قائمة الملفات
      cv.frame(60, 170, 1800, 720, 16, 2, Col::BORDER, Col::PANEL);
      if (items.empty()) {
        cv.textC(FONT_S, OUT_W / 2, 480, "لا توجد ملفات .apk أو .img حالياً", Col::MUTED);
        cv.textC(FONT_S, OUT_W / 2, 530, "المسارات المدعومة: /data/android/  أو  /mnt/usb0/android/", Col::ACCENT);
      } else {
        int maxShow = std::min((int)items.size(), 9);
        for (int i = 0; i < maxShow; i++) {
          int y = 200 + i * 74;
          bool isSel = (i == sel);
          cv.rrect(90, y, 1740, 62, 10, isSel ? Col::SEL : Col::PANEL2);
          cv.text(FONT_C, 120, y + 16, "[" + items[i].kind + "]", Col::GREEN);
          cv.text(FONT_S, 230, y + 16, items[i].name, Col::TEXT, 1100);
          cv.textR(FONT_C, 1800, y + 16, items[i].path, Col::MUTED, 500);
        }
      }

      // الشريط السفلي للحالة والأزرار
      cv.rrect(60, 920, 1800, 110, 16, Col::PANEL);
      cv.text(FONT_S, 100, 940, statusMsg, Col::YELLOW, 1720);
      cv.text(FONT_S, 100, 985, "X: تشغيل/تحديد   |   □: تحديث القائمة   |   ↑↓: تنقل", Col::MUTED);

      present(cv.px.data(), true);
      dirty = false;
    } else {
      present(cv.px.data(), false);
    }
    sceKernelUsleep(16000);
  }
  return 0;
}
