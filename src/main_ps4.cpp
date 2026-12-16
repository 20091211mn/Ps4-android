// PS4Droid - Integrated Linux + Android Boot Launcher for PS4 (OpenOrbis + Piglet GLES2)
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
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

// ================= File & Payload Helpers =================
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

static bool sendPayloadToBinLoader(const char* payloadPath, std::string& errOut) {
  FILE* f = fopen(payloadPath, "rb");
  if (!f) { errOut = "لم يتم العثور على payload.bin داخل الحزمة أو /data/linux/boot/"; return false; }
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
    errOut = "فعّل GoldHEN -> Servers -> BinLoader (منفذ 9090) ثم أعد المحاولة";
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

static std::string statusMsg = "جاهز — اضغط X لتحضير ملفات الإقلاع وتشغيل Android";

static void bootAndroid(bool& hasKernel, bool& hasInitrd, bool& hasPayload) {
  mkdir("/data/linux", 0777);
  mkdir("/data/linux/boot", 0777);
  mkdir("/data/android", 0777);

  if (fileExists("/app0/assets/boot/bzImage"))
    copyFile("/app0/assets/boot/bzImage", "/data/linux/boot/bzImage");
  if (fileExists("/app0/assets/boot/initramfs.cpio.gz"))
    copyFile("/app0/assets/boot/initramfs.cpio.gz", "/data/linux/boot/initramfs.cpio.gz");

  hasKernel  = fileExists("/data/linux/boot/bzImage");
  hasInitrd  = fileExists("/data/linux/boot/initramfs.cpio.gz");

  const char* payloadSrc = fileExists("/app0/assets/boot/payload.bin")
                             ? "/app0/assets/boot/payload.bin"
                             : "/data/linux/boot/payload.bin";
  hasPayload = fileExists(payloadSrc);

  if (!hasKernel || !hasInitrd || !hasPayload) {
    statusMsg = "ملفات الإقلاع ناقصة: تأكد من bzImage و initramfs.cpio.gz و payload.bin";
    return;
  }

  std::string err;
  statusMsg = "جاري إرسال Linux Loader وتشغيل Android...";
  if (!sendPayloadToBinLoader(payloadSrc, err)) {
    statusMsg = err;
  }
}

// ================= Main =================
int main(int, char**) {
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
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

  Canvas cv;
  cv.init(OUT_W, OUT_H);

  bool hasKernel  = fileExists("/app0/assets/boot/bzImage") || fileExists("/data/linux/boot/bzImage");
  bool hasInitrd  = fileExists("/app0/assets/boot/initramfs.cpio.gz") || fileExists("/data/linux/boot/initramfs.cpio.gz");
  bool hasPayload = fileExists("/app0/assets/boot/payload.bin") || fileExists("/data/linux/boot/payload.bin");
  bool hasAndroid = fileExists("/data/android/android.img") || fileExists("/mnt/usb0/android/android.img");

  bool dirty = true;
  uint32_t prevB = 0;

  for (;;) {
    OrbisPadData pd;
    memset(&pd, 0, sizeof(pd));
    if (padH >= 0) scePadReadState(padH, &pd);
    uint32_t pressed = pd.buttons & ~prevB;
    prevB = pd.buttons;

    if (pressed & ORBIS_PAD_BUTTON_CROSS) {
      bootAndroid(hasKernel, hasInitrd, hasPayload);
      dirty = true;
    }
    if (pressed & ORBIS_PAD_BUTTON_SQUARE) {
      hasKernel  = fileExists("/app0/assets/boot/bzImage") || fileExists("/data/linux/boot/bzImage");
      hasInitrd  = fileExists("/app0/assets/boot/initramfs.cpio.gz") || fileExists("/data/linux/boot/initramfs.cpio.gz");
      hasPayload = fileExists("/app0/assets/boot/payload.bin") || fileExists("/data/linux/boot/payload.bin");
      hasAndroid = fileExists("/data/android/android.img") || fileExists("/mnt/usb0/android/android.img");
      statusMsg = "تم إعادة فحص ملفات الإقلاع وصورة Android";
      dirty = true;
    }

    if (dirty) {
      cv.clear(Col::BG);
      cv.rrect(60, 40, 1800, 100, 16, Col::PANEL);
      cv.text(FONT_S, 100, 68, "PS4Droid — Android Boot Launcher (Linux + Android x86)", Col::GREEN);

      cv.frame(60, 170, 1800, 720, 16, 2, Col::BORDER, Col::PANEL);
      auto drawCheck = [&](int y, const char* label, const char* path, bool ok) {
        cv.rrect(100, y, 1720, 90, 12, Col::PANEL2);
        cv.text(FONT_S, 140, y + 26, label, Col::TEXT);
        cv.text(FONT_C, 560, y + 28, path, Col::MUTED);
        cv.textR(FONT_S, 1780, y + 26, ok ? "متوفر" : "مفقود", ok ? Col::GREEN : Col::RED);
      };

      drawCheck(220, "نواة Linux",       "/app0/assets/boot/bzImage",            hasKernel);
      drawCheck(340, "ملف Initramfs",    "/app0/assets/boot/initramfs.cpio.gz",  hasInitrd);
      drawCheck(460, "Linux Loader",     "/app0/assets/boot/payload.bin",        hasPayload);
      drawCheck(580, "صورة Android",     "/data/android/android.img (أو USB)",   hasAndroid);

      cv.rrect(60, 920, 1800, 110, 16, Col::PANEL);
      cv.text(FONT_S, 100, 940, statusMsg, Col::YELLOW, 1720);
      cv.text(FONT_S, 100, 985, "X: إقلاع إلى Android   |   □: فحص الملفات", Col::MUTED);

      present(cv.px.data(), true);
      dirty = false;
    } else {
      present(cv.px.data(), false);
    }
    sceKernelUsleep(16000);
  }
  return 0;
}
