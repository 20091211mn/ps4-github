#include <stdint.h>
#include <string.h>
#include <math.h>
#include <string>
#include <orbis/libkernel.h>
#include <orbis/Pigletv2VSH.h>
#include <orbis/SystemService.h>
#include <orbis/Sysmodule.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include "granny_render.h"

#define OUT_W 1920
#define OUT_H 1080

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
  if ((int)sceKernelLoadStartModule((pre + "libScePigletv2VSH.sprx").c_str(), 0, NULL, 0, NULL, &mret) < 0) return false;
  if ((int)sceKernelLoadStartModule((pre + "libScePrecompiledShaders.sprx").c_str(), 0, NULL, 0, NULL, &mret) < 0) return false;
  OrbisPglConfig c; memset(&c, 0, sizeof(c)); c.size = sizeof(c);
  c.flags = ORBIS_PGL_FLAGS_USE_COMPOSITE_EXT | ORBIS_PGL_FLAGS_USE_FLEXIBLE_MEMORY | 0x60; c.processOrder = 1;
  c.systemSharedMemorySize = 64 * 1024 * 1024; c.videoSharedMemorySize = 128 * 1024 * 1024; c.maxMappedFlexibleMemory = 64 * 1024 * 1024;
  c.drawCommandBufferSize = 1 * 1024 * 1024; c.lcueResourceBufferSize = 1 * 1024 * 1024;
  c.dbgPosCmd_0x40 = OUT_W; c.dbgPosCmd_0x44 = OUT_H; c.unk_0x5C = 2;
  if (!scePigletSetConfigurationVSH(&c)) return false;
  OrbisPglWindow w = {0, (khronos_uint32_t)OUT_W, (khronos_uint32_t)OUT_H};
  EGLint at[] = {EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 0, EGL_STENCIL_SIZE, 0,
                 EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_NONE};
  const EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}; const EGLint wa[] = {EGL_RENDER_BUFFER, EGL_BACK_BUFFER, EGL_NONE};
  EGLConfig cfg; EGLint nc = 0, maj = 0, mi = 0;
  gD = eglGetDisplay(EGL_DEFAULT_DISPLAY); if (gD == EGL_NO_DISPLAY) return false;
  if (!eglInitialize(gD, &maj, &mi)) return false;
  eglBindAPI(EGL_OPENGL_ES_API); eglSwapInterval(gD, 0);
  if (!eglChooseConfig(gD, at, &cfg, 1, &nc) || nc < 1) return false;
  gS = eglCreateWindowSurface(gD, cfg, &w, wa); if (gS == EGL_NO_SURFACE) return false;
  gC = eglCreateContext(gD, cfg, EGL_NO_CONTEXT, ca); if (gC == EGL_NO_CONTEXT) return false;
  if (!eglMakeCurrent(gD, gS, gS, gC)) return false;
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE); sceSystemServiceHideSplashScreen();
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glGenTextures(1, &gTex); glBindTexture(GL_TEXTURE_2D, gTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, REN_W, REN_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  unsigned char *vp, *fp; uint64_t vl, fl;
  if (!fetchSh("texmap/v_2.vert", vp, vl) || !fetchSh("texmap/f_2.frag", fp, fl)) return false;
  GLuint fs = glCreateShader(GL_FRAGMENT_SHADER), vs = glCreateShader(GL_VERTEX_SHADER); gProg = glCreateProgram();
  glShaderBinary(1, &vs, 0, vp, vl); glShaderBinary(1, &fs, 0, fp, fl); glAttachShader(gProg, vs); glAttachShader(gProg, fs); glLinkProgram(gProg);
  uMV = glGetUniformLocation(gProg, "u_modelViewMatrix"); uPR = glGetUniformLocation(gProg, "u_projectionMatrix"); uTS = glGetUniformLocation(gProg, "u_textureSpaceMatrix");
  uSam = glGetUniformLocation(gProg, "s_sampler"); uOp = glGetUniformLocation(gProg, "u_opacity"); aV = glGetAttribLocation(gProg, "a_vertex");
  return true;
}

static void present(uint32_t* px) {
  glViewport(0, 0, OUT_W, OUT_H); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); glUseProgram(gProg);
  static const float id[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  glUniformMatrix4fv(uMV, 1, GL_FALSE, id); glUniformMatrix4fv(uPR, 1, GL_FALSE, id); glUniformMatrix4fv(uTS, 1, GL_FALSE, id);
  glUniform1i(uSam, 0); glUniform1f(uOp, 1.0f); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, gTex);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, REN_W, REN_H, GL_RGBA, GL_UNSIGNED_BYTE, px);
  static const float q[] = {-1,-1, 1,-1, -1,1, 1,1};
  glEnableVertexAttribArray(aV); glVertexAttribPointer(aV, 2, GL_FLOAT, GL_FALSE, 0, q);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); eglSwapBuffers(gD, gS);
}

int main() {
  int uid = -1, padH = -1;
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);
  OrbisUserServiceInitializeParams up; up.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
  sceUserServiceInitialize(&up); sceUserServiceGetInitialUser(&uid);
  scePadInit(); padH = scePadOpen(uid, 0, 0, NULL);
  if (!glInit()) { for (;;) sceKernelUsleep(100000); }
  genTextures();

  static uint32_t fb[REN_W * REN_H];
  float posX = 9.5f, posY = 10.0f, dirX = 0.0f, dirY = -1.0f, planeX = 0.66f, planeY = 0.0f;
  float grannyX = 3.5f, grannyY = 3.5f, hurtFlash = 0.0f;
  int day = 1, keysFound = 0, frame = 0;
  bool crouch = false, gameOver = false, escaped = false;
  uint64_t last = sceKernelGetProcessTime();

  for (;;) {
    frame++;
    OrbisPadData pd; memset(&pd, 0, sizeof(pd));
    if (padH >= 0) scePadReadState(padH, &pd);
    if (!pd.connected && frame % 60 == 0) { if (padH >= 0) scePadClose(padH); padH = scePadOpen(uid, 0, 0, NULL); }

    uint64_t now = sceKernelGetProcessTime();
    float dt = (now - last) / 1e6f; last = now;
    if (dt > 0.1f) dt = 0.1f;
    if (hurtFlash > 0) hurtFlash -= dt;

    if (!gameOver && !escaped && pd.connected) {
      float lx = ((int)pd.leftStick.x - 128) / 128.0f, ly = ((int)pd.leftStick.y - 128) / 128.0f, rx = ((int)pd.rightStick.x - 128) / 128.0f;
      if (fabsf(lx) < 0.18f) lx = 0; if (fabsf(ly) < 0.18f) ly = 0; if (fabsf(rx) < 0.18f) rx = 0;
      if (pd.buttons & ORBIS_PAD_BUTTON_UP) ly = -1.0f; if (pd.buttons & ORBIS_PAD_BUTTON_DOWN) ly = 1.0f;
      if (pd.buttons & ORBIS_PAD_BUTTON_LEFT) rx = -0.8f; if (pd.buttons & ORBIS_PAD_BUTTON_RIGHT) rx = 0.8f;
      crouch = (pd.buttons & ORBIS_PAD_BUTTON_CIRCLE) != 0;

      float moveSpeed = (crouch ? 1.8f : 3.4f) * dt, rotSpeed = 2.2f * rx * dt;
      float oldDirX = dirX; dirX = dirX * cosf(rotSpeed) - dirY * sinf(rotSpeed); dirY = oldDirX * sinf(rotSpeed) + dirY * cosf(rotSpeed);
      float oldPlaneX = planeX; planeX = planeX * cosf(rotSpeed) - planeY * sinf(rotSpeed); planeY = oldPlaneX * sinf(rotSpeed) + planeY * cosf(rotSpeed);

      float vx = (-ly * dirX + lx * planeX) * moveSpeed, vy = (-ly * dirY + lx * planeY) * moveSpeed;
      if (worldMap[(int)(posX + vx * 1.5f)][(int)posY] == 0) posX += vx;
      if (worldMap[(int)posX][(int)(posY + vy * 1.5f)] == 0) posY += vy;

      if (pd.buttons & ORBIS_PAD_BUTTON_CROSS) {
        int cx = (int)(posX + dirX * 1.3f), cy = (int)(posY + dirY * 1.3f);
        if (cx >= 0 && cx < MAP_W && cy >= 0 && cy < MAP_H) {
          if (worldMap[cx][cy] == 3) worldMap[cx][cy] = 0;
          else if (worldMap[cx][cy] == 4 && keysFound >= 3) escaped = true;
        }
        for (auto& it : items) if (!it.collected && hypotf(it.x - posX, it.y - posY) < 1.5f) { it.collected = true; keysFound++; }
      }

      float gDist = hypotf(posX - grannyX, posY - grannyY);
      float gSpeed = (gDist < (crouch ? 4.5f : 9.5f) ? 2.35f : 1.1f) * dt;
      float gx = (posX - grannyX) / (gDist + 0.001f) * gSpeed, gy = (posY - grannyY) / (gDist + 0.001f) * gSpeed;
      if (worldMap[(int)(grannyX + gx)][(int)grannyY] == 0 || worldMap[(int)(grannyX + gx)][(int)grannyY] == 3) { worldMap[(int)(grannyX + gx)][(int)grannyY] = 0; grannyX += gx; }
      if (worldMap[(int)grannyX][(int)(grannyY + gy)] == 0 || worldMap[(int)grannyX][(int)(grannyY + gy)] == 3) { worldMap[(int)grannyX][(int)(grannyY + gy)] = 0; grannyY += gy; }

      if (gDist < 0.75f) {
        hurtFlash = 1.0f; day++;
        if (day > 5) gameOver = true;
        else { posX = 9.5f; posY = 10.0f; grannyX = 2.5f; grannyY = 15.5f; }
      }
    } else if ((gameOver || escaped) && (pd.buttons & ORBIS_PAD_BUTTON_OPTIONS)) {
      day = 1; keysFound = 0; gameOver = false; escaped = false; posX = 9.5f; posY = 10.0f; grannyX = 3.5f; grannyY = 3.5f;
      for (auto& it : items) it.collected = false;
    }

    renderWorld(fb, posX, posY, dirX, dirY, planeX, planeY, grannyX, grannyY, crouch, day, keysFound, hurtFlash, gameOver, escaped);
    present(fb);
    uint64_t e = sceKernelGetProcessTime() - now;
    if (e < 16000) sceKernelUsleep(16000 - (unsigned)e);
  }
  return 0;
}