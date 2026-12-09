#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include <switch.h>

#define SCREEN_W 1280
#define SCREEN_H 720

// Цвета RGBA8888 (little-endian: 0xAABBGGRR)
#define COLOR_WHITE  0xFFFFFFFF
#define COLOR_BLACK  0xFF000000
#define COLOR_RED    0xFF0000FF
#define COLOR_GREEN  0xFF00AA00
#define COLOR_BLUE   0xFFFF3300
#define COLOR_YELLOW 0xFF00DDFF
#define COLOR_PURPLE 0xFFCC0099
#define COLOR_GRAY   0xFFCCCCCC

const u32 PALETTE[] = {
    COLOR_BLACK,
    COLOR_RED,
    COLOR_BLUE,
    COLOR_GREEN,
    COLOR_YELLOW,
    COLOR_PURPLE,
    COLOR_WHITE // Ластик
};
#define PALETTE_COUNT 7

#define MAX_STROKES 256
#define MAX_PTS_PER_STROKE 256

typedef struct {
    s16 x;
    s16 y;
} Pt;

typedef struct {
    Pt pts[MAX_PTS_PER_STROKE];
    int count;
    u32 color;
    int radius;
} Stroke;

static Stroke strokes[MAX_STROKES];
static int strokeCount = 0;

void drawBrushToBuf(u32* buf, u32 stridePixels, int cx, int cy, int radius, u32 color) {
    for (int dy = -radius; dy <= radius; dy++) {
        int py = cy + dy;
        if (py < 1 || py >= SCREEN_H - 1) continue;
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx * dx + dy * dy <= radius * radius) {
                int px = cx + dx;
                if (px >= 1 && px < SCREEN_W - 1) {
                    buf[py * stridePixels + px] = color;
                }
            }
        }
    }
}

void drawLineToBuf(u32* buf, u32 stridePixels, int x0, int y0, int x1, int y1, int radius, u32 color) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;

    while (true) {
        drawBrushToBuf(buf, stridePixels, x0, y0, radius, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int main(int argc, char* argv[]) {
    NWindow* win = nwindowGetDefault();
    Framebuffer fb;
    framebufferCreate(&fb, win, SCREEN_W, SCREEN_H, PIXEL_FORMAT_RGBA_8888, 2);
    framebufferMakeLinear(&fb);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    padUpdate(&pad);

    // Безопасный сбор ТОЛЬКО валидных хэндлов гироскопа (защита от 2202-0709)
    HidSixAxisSensorHandle rawHandles[2];
    HidSixAxisSensorHandle validHandles[4];
    int validCount = 0;

    HidNpadIdType ids[] = { HidNpadIdType_Handheld, HidNpadIdType_No1 };
    HidNpadStyleTag tags[] = {
        HidNpadStyleTag_NpadHandheld,
        HidNpadStyleTag_NpadJoyDual,
        HidNpadStyleTag_NpadFullKey,
        HidNpadStyleTag_NpadJoyRight
    };

    for (int idIdx = 0; idIdx < 2; idIdx++) {
        for (int tagIdx = 0; tagIdx < 4; tagIdx++) {
            int maxH = (tags[tagIdx] == HidNpadStyleTag_NpadHandheld || tags[tagIdx] == HidNpadStyleTag_NpadJoyDual) ? 2 : 1;
            int found = hidGetSixAxisSensorHandles(rawHandles, maxH, ids[idIdx], tags[tagIdx]);
            for (int i = 0; i < found; i++) {
                if (validCount < 4 && R_SUCCEEDED(hidStartSixAxisSensor(rawHandles[i]))) {
                    validHandles[validCount++] = rawHandles[i];
                }
            }
            if (validCount > 0) break;
        }
        if (validCount > 0) break;
    }

    float curX = SCREEN_W / 2.0f;
    float curY = SCREEN_H / 2.0f;
    float smoothVx = 0.0f, smoothVy = 0.0f;

    int colorIdx = 0;
    int brushRadius = 4;

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);

        if (kDown & HidNpadButton_Plus) break;

        if (kDown & HidNpadButton_Right) colorIdx = (colorIdx + 1) % PALETTE_COUNT;
        if (kDown & HidNpadButton_Left) colorIdx = (colorIdx - 1 + PALETTE_COUNT) % PALETTE_COUNT;

        if (kDown & HidNpadButton_Up && brushRadius < 20) brushRadius += 2;
        if (kDown & HidNpadButton_Down && brushRadius > 2) brushRadius -= 2;

        if ((kDown & HidNpadButton_L) && strokeCount > 0) strokeCount--;
        if (kDown & HidNpadButton_B) strokeCount = 0;

        if (kDown & HidNpadButton_Y) {
            curX = SCREEN_W / 2.0f;
            curY = SCREEN_H / 2.0f;
            smoothVx = 0.0f;
            smoothVy = 0.0f;
        }

        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
        bool sensorActive = false;

        // Читаем только гарантированно запущенные датчики
        for (int i = validCount - 1; i >= 0; i--) {
            HidSixAxisSensorState st = {0};
            if (hidGetSixAxisSensorStates(validHandles[i], &st, 1) > 0) {
                gx = st.angular_velocity.x;
                gy = st.angular_velocity.y;
                gz = st.angular_velocity.z;
                sensorActive = true;
                break;
            }
        }

        float rawVx = -(gz + gy * 0.5f);
        float rawVy = -gx;

        if (fabsf(rawVx) < 0.02f) rawVx = 0.0f;
        if (fabsf(rawVy) < 0.02f) rawVy = 0.0f;

        smoothVx = smoothVx * 0.5f + rawVx * 0.5f;
        smoothVy = smoothVy * 0.5f + rawVy * 0.5f;

        curX += smoothVx * 40.0f;
        curY += smoothVy * 40.0f;

        HidAnalogStickState rStick = padGetStickPos(&pad, 1);
        if (abs(rStick.x) > 3000) curX += (rStick.x / 32767.0f) * 8.0f;
        if (abs(rStick.y) > 3000) curY -= (rStick.y / 32767.0f) * 8.0f;

        if (curX < 15.0f) curX = 15.0f;
        if (curX > (float)(SCREEN_W - 15)) curX = (float)(SCREEN_W - 15);
        if (curY < 15.0f) curY = 15.0f;
        if (curY > (float)(SCREEN_H - 15)) curY = (float)(SCREEN_H - 15);

        s16 ix = (s16)curX;
        s16 iy = (s16)curY;

        if ((kDown & HidNpadButton_R) && strokeCount < MAX_STROKES) {
            strokes[strokeCount].count = 0;
            strokes[strokeCount].color = PALETTE[colorIdx];
            strokes[strokeCount].radius = brushRadius;
            strokes[strokeCount].pts[0] = (Pt){ix, iy};
            strokes[strokeCount].count = 1;
            strokeCount++;
        }

        if ((kHeld & HidNpadButton_R) && strokeCount > 0) {
            Stroke* curStroke = &strokes[strokeCount - 1];
            if (curStroke->count < MAX_PTS_PER_STROKE) {
                Pt last = curStroke->pts[curStroke->count - 1];
                if (abs(ix - last.x) > 1 || abs(iy - last.y) > 1) {
                    curStroke->pts[curStroke->count] = (Pt){ix, iy};
                    curStroke->count++;
                }
            }
        }

        u32 stride = 0;
        u32* framebuf = (u32*)framebufferBegin(&fb, &stride);
        if (framebuf && stride > 0) {
            u32 stridePixels = stride / sizeof(u32);

            for (int y = 0; y < SCREEN_H; y++) {
                u32* row = &framebuf[y * stridePixels];
                for (int x = 0; x < SCREEN_W; x++) {
                    row[x] = COLOR_WHITE;
                }
            }

            for (int s = 0; s < strokeCount; s++) {
                Stroke* st = &strokes[s];
                if (st->count == 1) {
                    drawBrushToBuf(framebuf, stridePixels, st->pts[0].x, st->pts[0].y, st->radius, st->color);
                } else {
                    for (int p = 1; p < st->count; p++) {
                        drawLineToBuf(framebuf, stridePixels,
                                      st->pts[p - 1].x, st->pts[p - 1].y,
                                      st->pts[p].x, st->pts[p].y,
                                      st->radius, st->color);
                    }
                }
            }

            for (int p = 0; p < PALETTE_COUNT; p++) {
                int boxX = 20 + p * 36;
                int boxY = 15;
                int size = (p == colorIdx) ? 28 : 20;
                u32 col = PALETTE[p];

                for (int dy = -2; dy <= size + 1; dy++) {
                    for (int dx = -2; dx <= size + 1; dx++) {
                        framebuf[(boxY + dy) * stridePixels + (boxX + dx)] = COLOR_BLACK;
                    }
                }
                for (int dy = 0; dy < size; dy++) {
                    for (int dx = 0; dx < size; dx++) {
                        framebuf[(boxY + dy) * stridePixels + (boxX + dx)] = col;
                    }
                }
            }

            int sizeCenterX = 20 + PALETTE_COUNT * 36 + 25;
            int sizeCenterY = 28;
            u32 previewCol = (colorIdx == 6) ? COLOR_GRAY : PALETTE[colorIdx];
            drawBrushToBuf(framebuf, stridePixels, sizeCenterX, sizeCenterY, brushRadius, previewCol);

            u32 statusColor = sensorActive ? COLOR_GREEN : COLOR_RED;
            for (int sy = 15; sy < 35; sy++) {
                for (int sx = SCREEN_W - 40; sx < SCREEN_W - 20; sx++) {
                    framebuf[sy * stridePixels + sx] = statusColor;
                }
            }

            int crossLen = brushRadius + 6;
            if (crossLen > 14) crossLen = 14;
            for (int d = -crossLen; d <= crossLen; d++) {
                framebuf[iy * stridePixels + (ix + d)] = previewCol;
                framebuf[(iy + d) * stridePixels + ix] = previewCol;
            }
        }
        framebufferEnd(&fb);
    }

    for (int i = 0; i < validCount; i++) hidStopSixAxisSensor(validHandles[i]);
    framebufferClose(&fb);
    return 0;
}
