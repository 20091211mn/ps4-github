#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <algorithm>

#define REN_W 640
#define REN_H 360
#define TEX_S 64

static uint32_t texWall[6][TEX_S * TEX_S];
static uint32_t texGranny[TEX_S * TEX_S];
static uint32_t texItem[4][TEX_S * TEX_S];

static void genTextures() {
  for (int y = 0; y < TEX_S; y++) {
    for (int x = 0; x < TEX_S; x++) {
      int grain = ((x * 7 + y * 2) % 16) * 2;
      int plank = (x % 16 == 0) ? -30 : 0;
      uint8_t r1 = std::max(20, std::min(255, 110 + grain + plank));
      uint8_t g1 = std::max(15, std::min(255, 72 + grain/2 + plank));
      uint8_t b1 = std::max(10, std::min(255, 42 + plank));
      texWall[1][y * TEX_S + x] = 0xFF000000 | (b1 << 16) | (g1 << 8) | r1;

      bool mortar = (y % 8 == 0) || ((x + (y / 8) * 8) % 16 == 0);
      uint8_t br = mortar ? 50 : (95 + ((x ^ y) & 15));
      texWall[2][y * TEX_S + x] = 0xFF000000 | (br << 16) | (br << 8) | br;

      bool frame = (x < 4 || x > 59 || y < 4);
      bool knob = (x > 50 && x < 56 && y > 30 && y < 36);
      texWall[3][y * TEX_S + x] = knob ? 0xFF00D7FF : (frame ? 0xFF1A2535 : (0xFF000000 | ((35 + (x%8)*2) << 16) | ((55 + (x%8)*2) << 8) | (85 + (x%8)*2)));

      bool lock = (y == 20 || y == 42);
      texWall[4][y * TEX_S + x] = lock ? 0xFF0000CC : 0xFF224422;

      bool shelf = (y % 16 < 2);
      uint32_t bookCol = ((x / 6) % 3 == 0) ? 0xFF222288 : (((x / 6) % 3 == 1) ? 0xFF226622 : 0xFF774422);
      texWall[5][y * TEX_S + x] = shelf ? 0xFF1E2D40 : bookCol;

      uint32_t gc = 0x00000000;
      int dx = x - 32;
      if (y >= 6 && y <= 22 && dx*dx + (y-14)*(y-14) <= 64) {
        gc = 0xFFAABBCC;
        if (y == 12 && (dx == -3 || dx == 3)) gc = 0xFF0000FF;
        if (y >= 16 && y <= 18 && abs(dx) <= 3) gc = 0xFF111122;
      } else if (y > 22 && y < 60 && abs(dx) <= (10 + (y - 22) / 5)) {
        gc = ((x + y) % 4 == 0) ? 0xFF555566 : 0xFF777788;
        if (y > 35 && y < 52 && dx > 8 && dx < 14) gc = 0xFF152545;
      }
      texGranny[y * TEX_S + x] = gc;

      texItem[1][y * TEX_S + x] = (dx*dx + (y-32)*(y-32) < 100) ? 0xFF00D7FF : 0;
      texItem[2][y * TEX_S + x] = (abs(dx) < 8 && abs(y-32) < 8) ? 0xFF3355AA : 0;
      texItem[3][y * TEX_S + x] = (abs(dx) < 7 && abs(y-32) < 9) ? 0xFFEEEEEE : 0;
    }
  }
}

static void drawRect(uint32_t* buf, int x, int y, int w, int h, uint32_t col) {
  for (int j = std::max(0, y); j < std::min(REN_H, y + h); j++)
    for (int i = std::max(0, x); i < std::min(REN_W, x + w); i++)
      buf[j * REN_W + i] = col;
}
