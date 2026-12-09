#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include <switch.h>

#define SCREEN_W 1280
#define SCREEN_H 720

// Цвета RGBA8888 (little-endian: 0xAABBGGRR)
#define COLOR_WHITE 0xFFFFFFFF
#define COLOR_BLACK 0xFF000000
#define COLOR_RED   0xFF0000FF
#define COLOR_GREEN 0xFF00FF00
#define COLOR_GRAY  0xFFCCCCCC

static u32* canvas = NULL;

void clearCanvas(void) {
    if (!canvas) return;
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
    if (!canvas) return;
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

void saveBMP(const char* filename) {
    if (!canvas) return;
    FILE* f = fopen(filename, "wb");
    if (!f) return;

    u32 rowSize = SCREEN_W * 3;
    u32 dataSize = rowSize * SCREEN_H;
    u32 fileSize = 54 + dataSize;

    u8 header[54] = {
        'B','M',
        (u8)(fileSize), (u8)(fileSize >> 8), (u8)(fileSize >> 16), (u8)(fileSize >> 24),
        0,0, 0,0,
        54,0,0,0,
        40,0,0,0,
        (u8)(SCREEN_W), (u8)(SCREEN_W >> 8), 0, 0,
        (u8)(SCREEN_H), (u8)(SCREEN_H >> 8), 0, 0,
        1,0, 24,0,
        0,0,0,0,
        (u8)(dataSize), (u8)(dataSize >> 8), (u8)(dataSize >> 16), (u8)(dataSize >> 24),
        0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0
    };
    fwrite(header, 1, 54, f);

    u8* row = (u8*)malloc(rowSize);
    if (row) {
        for (int y = SCREEN_H - 1; y >= 0; y--) {
            for (int x = 0; x < SCREEN_W; x++) {
                u32 c = canvas[y * SCREEN_W + x];
                row[x * 3 + 0] = (u8)((c >> 16) & 0xFF);
                row[x * 3 + 1] = (u8)((c >> 8)  & 0xFF);
                row[x * 3 + 2] = (u8)(c & 0xFF);
            }
            fwrite(row, 1, rowSize, f);
        }
        free(row);
    }
    fclose(f);
}

int main(int argc, char* argv[]) {
    // Выделяем память под холст в куче (heap), а не в BSS-сегменте (важно для Applet Mode!)
    canvas = (u32*)malloc(SCREEN_W * SCREEN_H * sizeof(u32));
    if (!canvas) return 0;

    NWindow* win = nwindowGetDefault();
    Framebuffer fb;
    Result rc = framebufferCreate(&fb, win, SCREEN_W, SCREEN_H, PIXEL_FORMAT_RGBA_8888, 2);
    if (R_FAILED(rc)) {
        free(canvas);
        return 0;
    }
    rc = framebufferMakeLinear(&fb);
    if (R_FAILED(rc)) {
        framebufferClose(&fb);
        free(canvas);
        return 0;
    }

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    // Инициализируем датчики один раз при старте без перезапуска в цикле (причина краша!)
    HidSixAxisSensorHandle handles[4];
    int handleCount = 0;
    handleCount += hidGetSixAxisSensorHandles(&handles[handleCount], 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    if (handleCount == 0) {
        handleCount += hidGetSixAxisSensorHandles(&handles[handleCount], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    }
    if (handleCount == 0) {
        handleCount += hidGetSixAxisSensorHandles(&handles[handleCount], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);
    }
    if (handleCount == 0) {
        handleCount += hidGetSixAxisSensorHandles(&handles[handleCount], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);
    }
    for (int i = 0; i < handleCount; i++) {
        hidStartSixAxisSensor(handles[i]);
    }

    clearCanvas();

    float curX = SCREEN_W / 2.0f;
    float curY = SCREEN_H / 2.0f;
    float smoothVx = 0.0f, smoothVy = 0.0f;
    int prevDrawX = (int)curX;
    int prevDrawY = (int)curY;

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);

        if (kDown & HidNpadButton_Plus) break;
        if (kDown & HidNpadButton_B) clearCanvas();
        if (kDown & HidNpadButton_Y) {
            curX = SCREEN_W / 2.0f;
            curY = SCREEN_H / 2.0f;
            smoothVx = 0.0f;
            smoothVy = 0.0f;
        }
        if (kDown & HidNpadButton_X) {
            saveBMP("sdmc:/air_paint.bmp");
        }

        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
        bool sensorActive = false;

        for (int i = handleCount - 1; i >= 0; i--) {
            HidSixAxisSensorState st = {0};
            if (hidGetSixAxisSensorStates(handles[i], &st, 1) > 0) {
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

        // Управление правым стиком тоже работает
        HidAnalogStickState rStick = padGetStickPos(&pad, 1);
        if (abs(rStick.x) > 3000) curX += (rStick.x / 32767.0f) * 8.0f;
        if (abs(rStick.y) > 3000) curY -= (rStick.y / 32767.0f) * 8.0f;

        if (curX < 15.0f) curX = 15.0f;
        if (curX > (float)(SCREEN_W - 15)) curX = (float)(SCREEN_W - 15);
        if (curY < 15.0f) curY = 15.0f;
        if (curY > (float)(SCREEN_H - 15)) curY = (float)(SCREEN_H - 15);

        int ix = (int)curX;
        int iy = (int)curY;

        if (kDown & HidNpadButton_R) {
            prevDrawX = ix;
            prevDrawY = iy;
        }

        if (kHeld & HidNpadButton_R) {
            drawLine(prevDrawX, prevDrawY, ix, iy, 4, COLOR_BLACK);
            prevDrawX = ix;
            prevDrawY = iy;
        }

        u32 stride = 0;
        u32* framebuf = (u32*)framebufferBegin(&fb, &stride);
        if (framebuf && stride > 0) {
            u32 stridePixels = stride / sizeof(u32);
            for (int y = 0; y < SCREEN_H; y++) {
                memcpy(&framebuf[y * stridePixels], &canvas[y * SCREEN_W], SCREEN_W * sizeof(u32));
            }

            // Индикатор датчика (Зелёный = ок, Красный = не найден)
            u32 statusColor = sensorActive ? COLOR_GREEN : COLOR_RED;
            for (int sy = 20; sy < 40; sy++) {
                for (int sx = 20; sx < 40; sx++) {
                    framebuf[sy * stridePixels + sx] = statusColor;
                }
            }

            // Красный прицел-курсор
            for (int d = -10; d <= 10; d++) {
                framebuf[iy * stridePixels + (ix + d)] = COLOR_RED;
                framebuf[(iy + d) * stridePixels + ix] = COLOR_RED;
            }
        }
        framebufferEnd(&fb);
    }

    for (int i = 0; i < handleCount; i++) hidStopSixAxisSensor(handles[i]);
    framebufferClose(&fb);
    free(canvas);
    return 0;
}
