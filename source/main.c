#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include <switch.h>

#define SCREEN_W 1280
#define SCREEN_H 720

// Цвета в формате RGBA8888 (little-endian: 0xAABBGGRR)
#define COLOR_WHITE 0xFFFFFFFF
#define COLOR_BLACK 0xFF000000
#define COLOR_RED   0xFF0000FF
#define COLOR_GRAY  0xFFCCCCCC

static u32 canvas[SCREEN_W * SCREEN_H];

void clearCanvas(void) {
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        canvas[i] = COLOR_WHITE;
    }
    for (int x = 0; x < SCREEN_W; x++) {
        canvas[x] = COLOR_GRAY;
        canvas[(SCREEN_H - 1) * SCREEN_W + x] = COLOR_GRAY;
    }
    for (int y = 0; y < SCREEN_H; y++) {
        canvas[y * SCREEN_W] = COLOR_GRAY;
        canvas[y * SCREEN_W + (SCREEN_W - 1)] = COLOR_GRAY;
    }
}

void drawBrush(int cx, int cy, int radius, u32 color) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx * dx + dy * dy <= radius * radius) {
                int px = cx + dx;
                int py = cy + dy;
                if (px >= 1 && px < SCREEN_W - 1 && py >= 1 && py < SCREEN_H - 1) {
                    canvas[py * SCREEN_W + px] = color;
                }
            }
        }
    }
}

void drawLine(int x0, int y0, int x1, int y1, int radius, u32 color) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;

    while (true) {
        drawBrush(x0, y0, radius, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int setupSensors(HidSixAxisSensorHandle* handles) {
    int handleCount = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    if (handleCount == 0) handleCount = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    if (handleCount == 0) handleCount = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);
    if (handleCount == 0) handleCount = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);
    if (handleCount == 0) handleCount = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyLeft);

    int validCount = 0;
    for (int i = 0; i < handleCount; i++) {
        if (R_SUCCEEDED(hidStartSixAxisSensor(handles[i]))) {
            handles[validCount++] = handles[i];
        }
    }
    return validCount;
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

    HidSixAxisSensorHandle handles[2];
    u32 lastStyle = padGetStyleSet(&pad);
    int validCount = setupSensors(handles);

    clearCanvas();

    float curX = SCREEN_W / 2.0f;
    float curY = SCREEN_H / 2.0f;
    float smoothVx = 0.0f, smoothVy = 0.0f;
    int prevDrawX = (int)curX;
    int prevDrawY = (int)curY;

    while (appletMainLoop()) {
        padUpdate(&pad);

        u32 curStyle = padGetStyleSet(&pad);
        if (curStyle != lastStyle) {
            for (int i = 0; i < validCount; i++) hidStopSixAxisSensor(handles[i]);
            lastStyle = curStyle;
            validCount = setupSensors(handles);
        }

        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);

        if (kDown & HidNpadButton_Plus) break;

        if (kDown & HidNpadButton_B) {
            clearCanvas();
        }
        if (kDown & HidNpadButton_Y) {
            curX = SCREEN_W / 2.0f;
            curY = SCREEN_H / 2.0f;
            smoothVx = 0.0f;
            smoothVy = 0.0f;
        }

        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
        if (validCount > 0) {
            HidSixAxisSensorState st = {0};
            int idx = (validCount > 1) ? 1 : 0;
            if (hidGetSixAxisSensorStates(handles[idx], &st, 1) > 0) {
                gx = st.angular_velocity.x;
                gy = st.angular_velocity.y;
                gz = st.angular_velocity.z;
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

        // Правый стик тоже двигает курсор (на случай если джойкон без гироскопа)
        HidAnalogStickState rStick = padGetStickPos(&pad, 1);
        if (abs(rStick.x) > 3000) curX += (rStick.x / 32767.0f) * 8.0f;
        if (abs(rStick.y) > 3000) curY -= (rStick.y / 32767.0f) * 8.0f;

        if (curX < 15.0f) curX = 15.0f;
        if (curX > (float)(SCREEN_W - 15)) curX = (float)(SCREEN_W - 15);
        if (curY < 15.0f) curY = 15.0f;
        if (curY > (float)(SCREEN_H - 15)) curY = (float)(SCREEN_H - 15);

        int ix = (int)curX;
        int iy = (int)curY;

        u64 drawBtn = HidNpadButton_R | HidNpadButton_ZR | HidNpadButton_A;
        if (kDown & drawBtn) {
            prevDrawX = ix;
            prevDrawY = iy;
        }

        if (kHeld & drawBtn) {
            drawLine(prevDrawX, prevDrawY, ix, iy, 4, COLOR_BLACK);
            prevDrawX = ix;
            prevDrawY = iy;
        }

        u32 stride;
        u32* framebuf = (u32*)framebufferBegin(&fb, &stride);
        u32 stridePixels = stride / sizeof(u32);

        for (int y = 0; y < SCREEN_H; y++) {
            memcpy(&framebuf[y * stridePixels], &canvas[y * SCREEN_W], SCREEN_W * sizeof(u32));
        }

        for (int d = -10; d <= 10; d++) {
            framebuf[iy * stridePixels + (ix + d)] = COLOR_RED;
            framebuf[(iy + d) * stridePixels + ix] = COLOR_RED;
        }

        framebufferEnd(&fb);
    }

    for (int i = 0; i < validCount; i++) hidStopSixAxisSensor(handles[i]);
    framebufferClose(&fb);
    return 0;
}
