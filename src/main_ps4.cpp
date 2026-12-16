// PS4Droid - Integrated Linux + Android Boot Launcher with Auto-Downloader (OpenOrbis + Piglet GLES2)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string>
#include <vector>
#include <orbis/libkernel.h>
#include <orbis/Pigletv2VSH.h>
#include <orbis/SystemService.h>
#include <orbis/Sysmodule.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/Net.h>
#include <orbis/Http.h>
#include <orbis/Ssl.h>
#include "gfx.h"

#define OUT_W 1920
#define OUT_H 1080

// ضع هنا الرابط المباشر لملف android.img (أو عدّله لرابطك الخاص)
#define DEFAULT_ANDROID_URL "https://github.com/odiecay/android-tv-ps4/releases/download/release-1.0/android.img"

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

// ================= Globals & UI Render =================
static Canvas cv;
static std::string statusMsg = "جاهز — اضغط X للإقلاع أو تحميل Android تلقائياً";
static float dlProgress = -1.0f;
static bool hasKernel = false, hasInitrd = false, hasPayload = false, hasAndroid = false;

static void renderScreen() {
  cv.clear(Col::BG);
  cv.rrect(120, 60, 1680, 90, 16, Col::PANEL);
  cv.text(FONT_S, 160, 86, "PS4Droid — Android Boot Launcher", Col::GREEN);

  cv.frame(120, 175, 1680, 680, 16, 2, Col::BORDER, Col::PANEL);
  auto drawCheck = [&](int y, const char* label, const char* path, bool ok) {
    cv.rrect(160, y, 1600, 90, 12, Col::PANEL2);
    cv.text(FONT_S, 200, y + 26, label, Col::TEXT);
    cv.text(FONT_C, 540, y + 28, path, Col::MUTED);
    cv.textR(FONT_S, 1720, y + 26, ok ? "متوفر" : "مفقود", ok ? Col::GREEN : Col::RED);
  };

  drawCheck(220, "نواة Linux",      "/app0/assets/bzImage",            hasKernel);
  drawCheck(340, "ملف Initramfs",   "/app0/assets/initramfs.cpio.gz",  hasInitrd);
  drawCheck(460, "Linux Loader",    "/app0/assets/payload.bin",        hasPayload);
  drawCheck(580, "صورة Android",    "/data/android/android.img",       hasAndroid);

  if (dlProgress >= 0.0f) {
    cv.rrect(160, 710, 1600, 32, 8, Col::PANEL2);
    int barW = (int)(1600.0f * (dlProgress > 1.0f ? 1.0f : dlProgress));
    if (barW > 0) cv.rrect(160, 710, barW, 32, 8, Col::GREEN);
  }

  cv.rrect(120, 885, 1680, 120, 16, Col::PANEL);
  cv.text(FONT_S, 160, 908, statusMsg, Col::YELLOW, 1600);
  cv.text(FONT_S, 160, 955, "X: تحميل / إقلاع إلى Android   |   □: فحص الملفات", Col::MUTED);

  present(cv.px.data(), true);
}

// ================= File & Network Helpers =================
static bool fileExists(const char* p) {
  struct stat st;
  return stat(p, &st) == 0 && st.st_size > 0;
}

static bool copyFile(const char* src, const char* dst) {
  FILE* in = fopen(src, "rb");
  if (!in) return false;
  FILE* out = fopen(dst, "wb");
  if (!out) { fclose(in); return false; }
  char buf[65536];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
    if (fwrite(buf, 1, n, out) != n) { fclose(in); fclose(out); return false; }
  }
  fclose(in);
  fclose(out);
  return true;
}

static int sslSkipVerify(int, unsigned int, void*, int) { return 0; }

static bool downloadAndroidImage(const char* url, const char* outPath) {
  mkdir("/data/android", 0777);
  std::string tmpPath = std::string(outPath) + ".part";

  int libnetMemId = sceNetPoolCreate("ps4droid_net", 64 * 1024, 0);
  if (libnetMemId < 0) { statusMsg = "فشل تهيئة ذاكرة الشبكة"; return false; }

  int libsslCtxId = sceSslInit(1024 * 1024);
  if (libsslCtxId < 0) { sceNetPoolDestroy(libnetMemId); statusMsg = "فشل تهيئة SSL"; return false; }

  int libhttpCtxId = sceHttpInit(libnetMemId, libsslCtxId, 1024 * 1024);
  if (libhttpCtxId < 0) { sceSslTerm(libsslCtxId); sceNetPoolDestroy(libnetMemId); statusMsg = "فشل تهيئة HTTP"; return false; }

  int tplId = sceHttpCreateTemplate(libhttpCtxId, "PS4Droid/1.0", ORBIS_HTTP_VERSION_1_1, 1);
  if (tplId < 0) { statusMsg = "فشل إنشاء قالب الاتصال"; return false; }

  sceHttpsSetSslCallback(tplId, sslSkipVerify, NULL);
  sceHttpSetAutoRedirect(tplId, 1);

  int connId = sceHttpCreateConnectionWithURL(tplId, url, 1);
  if (connId < 0) { sceHttpDeleteTemplate(tplId); statusMsg = "فشل الاتصال بالخادم — تحقق من الإنترنت"; return false; }

  int reqId = sceHttpCreateRequestWithURL(connId, ORBIS_HTTP_METHOD_GET, url, 0);
  if (reqId < 0 || sceHttpSendRequest(reqId, NULL, 0) < 0) {
    sceHttpDeleteConnection(connId); sceHttpDeleteTemplate(tplId);
    statusMsg = "تعذر إرسال طلب التحميل — تحقق من رابط android.img";
    return false;
  }

  int statusCode = 0;
  sceHttpGetStatusCode(reqId, &statusCode);
  if (statusCode != 200 && statusCode != 206) {
    char msg[128];
    snprintf(msg, sizeof(msg), "الخادم أعاد خطأ HTTP %d (تأكد من وجود ملف android.img في الرابط)", statusCode);
    statusMsg = msg;
    sceHttpDeleteRequest(reqId); sceHttpDeleteConnection(connId); sceHttpDeleteTemplate(tplId);
    return false;
  }

  uint64_t totalSize = 0;
  int resType = 0;
  sceHttpGetResponseContentLength(reqId, &resType, &totalSize);

  FILE* out = fopen(tmpPath.c_str(), "wb");
  if (!out) {
    statusMsg = "تعذر الكتابة في /data/android/android.img (تأكد من المساحة الحرة)";
    sceHttpDeleteRequest(reqId); sceHttpDeleteConnection(connId); sceHttpDeleteTemplate(tplId);
    return false;
  }

  std::vector<uint8_t> buf(256 * 1024);
  uint64_t downloaded = 0;
  uint64_t lastUiUpdate = 0;
  bool ok = true;

  for (;;) {
    int n = sceHttpReadData(reqId, buf.data(), buf.size());
    if (n < 0) { ok = false; statusMsg = "انقطع الاتصال أثناء تحميل android.img"; break; }
    if (n == 0) break;
    if (fwrite(buf.data(), 1, (size_t)n, out) != (size_t)n) {
      ok = false; statusMsg = "فشل حفظ البيانات — القرص ممتلئ"; break;
    }
    downloaded += (uint64_t)n;
    if (downloaded - lastUiUpdate >= 2 * 1024 * 1024) {
      lastUiUpdate = downloaded;
      double mb = (double)downloaded / (1024.0 * 1024.0);
      char prog[160];
      if (totalSize > 0) {
        dlProgress = (float)((double)downloaded / (double)totalSize);
        double totMb = (double)totalSize / (1024.0 * 1024.0);
        snprintf(prog, sizeof(prog), "جاري تحميل android.img: %.1f / %.1f MB (%.0f%%)", mb, totMb, dlProgress * 100.0f);
      } else {
        dlProgress = 0.5f;
        snprintf(prog, sizeof(prog), "جاري تحميل android.img: %.1f MB...", mb);
      }
      statusMsg = prog;
      renderScreen();
    }
  }

  fclose(out);
  sceHttpDeleteRequest(reqId);
  sceHttpDeleteConnection(connId);
  sceHttpDeleteTemplate(tplId);
  sceHttpTerm(libhttpCtxId);
  sceSslTerm(libsslCtxId);
  sceNetPoolDestroy(libnetMemId);

  if (!ok || downloaded == 0) {
    unlink(tmpPath.c_str());
    dlProgress = -1.0f;
    return false;
  }

  rename(tmpPath.c_str(), outPath);
  dlProgress = -1.0f;
  return true;
}

static bool sendPayloadToBinLoader(const char* payloadPath, std::string& errOut) {
  FILE* f = fopen(payloadPath, "rb");
  if (!f) { errOut = "تعذر فتح payload.bin"; return false; }
  fseek(f, 0, SEEK_END);
  long sz = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (sz <= 0) { fclose(f); errOut = "ملف payload.bin فارغ"; return false; }
  std::vector<uint8_t> buf((size_t)sz);
  if (fread(buf.data(), 1, (size_t)sz, f) != (size_t)sz) { fclose(f); errOut = "فشل قراءة payload.bin"; return false; }
  fclose(f);

  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) { errOut = "فشل فتح منفذ الشبكة المحلي"; return false; }
  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(9090);
  addr.sin_addr.s_addr = inet_addr("127.0.0.1");

  if (connect(s, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
    close(s);
    errOut = "فعّل GoldHEN -> Servers -> BinLoader (منفذ 9090) ثم اضغط X";
    return false;
  }

  size_t sent = 0;
  while (sent < buf.size()) {
    ssize_t r = send(s, buf.data() + sent, buf.size() - sent, 0);
    if (r <= 0) { close(s); errOut = "انقطع الإرسال إلى BinLoader"; return false; }
    sent += (size_t)r;
  }
  close(s);
  return true;
}

static void bootAndroid() {
  mkdir("/data/linux", 0777);
  mkdir("/data/linux/boot", 0777);
  mkdir("/data/android", 0777);

  if (fileExists("/app0/assets/bzImage") && !fileExists("/data/linux/boot/bzImage"))
    copyFile("/app0/assets/bzImage", "/data/linux/boot/bzImage");
  if (fileExists("/app0/assets/initramfs.cpio.gz") && !fileExists("/data/linux/boot/initramfs.cpio.gz"))
    copyFile("/app0/assets/initramfs.cpio.gz", "/data/linux/boot/initramfs.cpio.gz");

  hasKernel  = fileExists("/data/linux/boot/bzImage");
  hasInitrd  = fileExists("/data/linux/boot/initramfs.cpio.gz");
  const char* payloadSrc = fileExists("/app0/assets/payload.bin") ? "/app0/assets/payload.bin" : "/data/linux/boot/payload.bin";
  hasPayload = fileExists(payloadSrc);

  if (!hasKernel || !hasInitrd || !hasPayload) {
    statusMsg = "ملفات الإقلاع ناقصة: تأكد من bzImage و initramfs.cpio.gz و payload.bin";
    return;
  }

  hasAndroid = fileExists("/data/android/android.img") || fileExists("/mnt/usb0/android/android.img");
  if (!hasAndroid) {
    std::string url = DEFAULT_ANDROID_URL;
    FILE* uf = fopen("/data/android/url.txt", "r");
    if (uf) {
      char line[512] = {0};
      if (fgets(line, sizeof(line), uf)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r' || line[len-1] == ' ')) line[--len] = 0;
        if (len > 8) url = line;
      }
      fclose(uf);
    }
    statusMsg = "بدء التحميل التلقائي لـ android.img...";
    renderScreen();
    if (!downloadAndroidImage(url.c_str(), "/data/android/android.img")) {
      return;
    }
    hasAndroid = true;
  }

  std::string err;
  statusMsg = "جاري إرسال Linux Loader عبر المنفذ 9090...";
  renderScreen();
  if (!sendPayloadToBinLoader(payloadSrc, err)) {
    statusMsg = err;
  }
}

// ================= Main =================
int main(int, char**) {
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL);
  sceNetInit();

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
  cv.init(OUT_W, OUT_H);

  auto refreshFlags = [&]() {
    hasKernel  = fileExists("/app0/assets/bzImage") || fileExists("/data/linux/boot/bzImage");
    hasInitrd  = fileExists("/app0/assets/initramfs.cpio.gz") || fileExists("/data/linux/boot/initramfs.cpio.gz");
    hasPayload = fileExists("/app0/assets/payload.bin") || fileExists("/data/linux/boot/payload.bin");
    hasAndroid = fileExists("/data/android/android.img") || fileExists("/mnt/usb0/android/android.img");
  };
  refreshFlags();

  bool dirty = true;
  uint32_t prevB = 0;

  for (;;) {
    OrbisPadData pd;
    memset(&pd, 0, sizeof(pd));
    if (padH >= 0) scePadReadState(padH, &pd);
    uint32_t pressed = pd.buttons & ~prevB;
    prevB = pd.buttons;

    if (pressed & ORBIS_PAD_BUTTON_CROSS) {
      bootAndroid();
      dirty = true;
    }
    if (pressed & ORBIS_PAD_BUTTON_SQUARE) {
      refreshFlags();
      statusMsg = "تم إعادة فحص الملفات";
      dirty = true;
    }

    if (dirty) {
      renderScreen();
      dirty = false;
    } else {
      present(cv.px.data(), false);
    }
    sceKernelUsleep(16000);
  }
  return 0;
}
