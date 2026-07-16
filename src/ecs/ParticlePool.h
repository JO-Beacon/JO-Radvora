#pragma once
// JO-Radvora 引擎 - 粒子特效 SoA 池

#include "../core/World.h"
#include "../math/FixedPoint.h"
#include <cstdint>

namespace jo {

struct ParticlePool {
    float posX[MAX_PARTICLES];      // 粒子用 float（非确定性，纯视觉）
    float posY[MAX_PARTICLES];
    float velX[MAX_PARTICLES];
    float velY[MAX_PARTICLES];
    float scale[MAX_PARTICLES];
    float alpha[MAX_PARTICLES];     // 0~1 透明度
    int32_t lifetime[MAX_PARTICLES]; // 剩余帧数
    uint8_t colorR[MAX_PARTICLES];
    uint8_t colorG[MAX_PARTICLES];
    uint8_t colorB[MAX_PARTICLES];

    int activeCount = 0;

    void Clear() { activeCount = 0; }

    int Spawn(float x, float y, float vx, float vy,
              float s, int life, uint8_t r, uint8_t g, uint8_t b) {
        if (activeCount >= MAX_PARTICLES) return -1;
        int i = activeCount++;
        posX[i] = x;
        posY[i] = y;
        velX[i] = vx;
        velY[i] = vy;
        scale[i] = s;
        alpha[i] = 1.0f;
        lifetime[i] = life;
        colorR[i] = r;
        colorG[i] = g;
        colorB[i] = b;
        return i;
    }

    void SwapBack(int idx) {
        int last = activeCount - 1;
        if (idx != last) {
            posX[idx] = posX[last];
            posY[idx] = posY[last];
            velX[idx] = velX[last];
            velY[idx] = velY[last];
            scale[idx] = scale[last];
            alpha[idx] = alpha[last];
            lifetime[idx] = lifetime[last];
            colorR[idx] = colorR[last];
            colorG[idx] = colorG[last];
            colorB[idx] = colorB[last];
        }
        activeCount--;
    }
};

} // namespace jo
