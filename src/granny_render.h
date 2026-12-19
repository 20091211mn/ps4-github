#pragma once
#include <math.h>
#include <vector>
#include <algorithm>
#include "granny_map.h"
#include "granny_gfx.h"

static void renderWorld(uint32_t* fb, float posX, float posY, float dirX, float dirY, float planeX, float planeY,
                        float grannyX, float grannyY, bool crouch, int day, int keysFound, float hurtFlash, bool gameOver, bool escaped) {
  static float zBuf[REN_W];
  int horizon = REN_H / 2 + (crouch ? -28 : 0);
  for (int y = 0; y < REN_H; y++) {
    uint32_t col = (y < horizon) ? 0xFF141820 : 0xFF1E2630;
    for (int x = 0; x < REN_W; x++) fb[y * REN_W + x] = col;
  }

  for (int x = 0; x < REN_W; x++) {
    float cameraX = 2.0f * x / (float)REN_W - 1.0f;
    float rayDirX = dirX + planeX * cameraX;
    float rayDirY = dirY + planeY * cameraX;
    int mapX = (int)posX, mapY = (int)posY;
    float deltaDistX = (rayDirX == 0) ? 1e30f : fabsf(1.0f / rayDirX);
    float deltaDistY = (rayDirY == 0) ? 1e30f : fabsf(1.0f / rayDirY);
    float sideDistX, sideDistY, perpWallDist;
    int stepX, stepY, hit = 0, side = 0;

    if (rayDirX < 0) { stepX = -1; sideDistX = (posX - mapX) * deltaDistX; }
    else { stepX = 1; sideDistX = (mapX + 1.0f - posX) * deltaDistX; }
    if (rayDirY < 0) { stepY = -1; sideDistY = (posY - mapY) * deltaDistY; }
    else { stepY = 1; sideDistY = (mapY + 1.0f - posY) * deltaDistY; }

    while (hit == 0) {
      if (sideDistX < sideDistY) { sideDistX += deltaDistX; mapX += stepX; side = 0; }
      else { sideDistY += deltaDistY; mapY += stepY; side = 1; }
      if (mapX < 0 || mapX >= MAP_W || mapY < 0 || mapY >= MAP_H) { hit = 1; break; }
      if (worldMap[mapX][mapY] > 0) hit = worldMap[mapX][mapY];
    }
    perpWallDist = (side == 0) ? (sideDistX - deltaDistX) : (sideDistY - deltaDistY);
    if (perpWallDist < 0.05f) perpWallDist = 0.05f;
    zBuf[x] = perpWallDist;

    int lineHeight = (int)(REN_H / perpWallDist);
    int drawStart = std::max(0, -lineHeight / 2 + horizon);
    int drawEnd = std::min(REN_H - 1, lineHeight / 2 + horizon);
    float wallX = (side == 0) ? (posY + perpWallDist * rayDirY) : (posX + perpWallDist * rayDirX);
    wallX -= floorf(wallX);
    int texX = (int)(wallX * TEX_S);
    if ((side == 0 && rayDirX > 0) || (side == 1 && rayDirY < 0)) texX = TEX_S - texX - 1;
    float shade = (1.0f / (1.0f + perpWallDist * perpWallDist * 0.08f)) * (side == 1 ? 0.75f : 1.0f);

    for (int y = drawStart; y <= drawEnd; y++) {
      int d = (y - horizon) * 256 + lineHeight * 128;
      int texY = std::max(0, std::min(TEX_S - 1, ((d * TEX_S) / lineHeight) / 256));
      uint32_t c = texWall[hit][texY * TEX_S + texX];
      fb[y * REN_W + x] = 0xFF000000 | ((uint8_t)(((c >> 16) & 0xFF) * shade) << 16) | ((uint8_t)(((c >> 8) & 0xFF) * shade) << 8) | (uint8_t)((c & 0xFF) * shade);
    }
  }

  struct Spr { float x, y; uint32_t* tex; };
  std::vector<Spr> sprs = {{grannyX, grannyY, texGranny}};
  for (auto& it : items) if (!it.collected) sprs.push_back({it.x, it.y, texItem[it.type]});
  std::sort(sprs.begin(), sprs.end(), [&](const Spr& a, const Spr& b) {
    return ((posX - a.x)*(posX - a.x) + (posY - a.y)*(posY - a.y)) > ((posX - b.x)*(posX - b.x) + (posY - b.y)*(posY - b.y));
  });

  for (auto& sp : sprs) {
    float sx = sp.x - posX, sy = sp.y - posY;
    float invDet = 1.0f / (planeX * dirY - dirX * planeY);
    float tx = invDet * (dirY * sx - dirX * sy), ty = invDet * (-planeY * sx + planeX * sy);
    if (ty <= 0.1f) continue;
    int scrX = (int)((REN_W / 2) * (1 + tx / ty)), sprH = abs((int)(REN_H / ty)), sprW = sprH;
    int startY = std::max(0, -sprH / 2 + horizon), endY = std::min(REN_H - 1, sprH / 2 + horizon);
    int startX = std::max(0, -sprW / 2 + scrX), endX = std::min(REN_W - 1, sprW / 2 + scrX);
    float shade = 1.0f / (1.0f + ty * ty * 0.08f);

    for (int stripe = startX; stripe < endX; stripe++) {
      int texX = (int)((stripe - (-sprW / 2 + scrX)) * TEX_S / sprW);
      if (ty < zBuf[stripe] && texX >= 0 && texX < TEX_S) {
        for (int y = startY; y < endY; y++) {
          int d = (y - horizon) * 256 + sprH * 128;
          int texY = ((d * TEX_S) / sprH) / 256;
          if (texY >= 0 && texY < TEX_S) {
            uint32_t c = sp.tex[texY * TEX_S + texX];
            if ((c >> 24) > 128)
              fb[y * REN_W + stripe] = 0xFF000000 | ((uint8_t)(((c >> 16) & 0xFF) * shade) << 16) | ((uint8_t)(((c >> 8) & 0xFF) * shade) << 8) | (uint8_t)((c & 0xFF) * shade);
          }
        }
      }
    }
  }

  for (int d = 0; d < 5; d++) drawRect(fb, 16 + d * 24, 16, 18, 10, (d >= day - 1) ? 0xFF0000CC : 0xFF333333);
  for (int k = 0; k < 3; k++) drawRect(fb, REN_W - 90 + k * 24, 16, 18, 18, (k < keysFound) ? 0xFF00D7FF : 0xFF333333);
  drawRect(fb, REN_W / 2 - 2, REN_H / 2 - 2, 4, 4, 0xCCFFFFFF);
  if (hurtFlash > 0) for (int i = 0; i < REN_W * REN_H; i += 2) fb[i] = 0xFF0000AA;
  if (gameOver) drawRect(fb, REN_W/2 - 120, REN_H/2 - 30, 240, 60, 0xFF000099);
  if (escaped) drawRect(fb, REN_W/2 - 120, REN_H/2 - 30, 240, 60, 0xFF008800);
}
