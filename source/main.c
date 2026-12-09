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
#define COLOR_GREEN 0xFF00FF00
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

void saveBMP(const char* filename) {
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

int initSensors(HidSixAxisSensorHandle* handles, u32 styleSet) {
    int count = 0;
    if (styleSet & HidNpadStyleTag_NpadHandheld) {
        count = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    } else if (styleSet & HidNpadStyleTag_NpadJoyDual) {
        count = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    } else if (styleSet & HidNpadStyleTag_NpadFullKey) {
        count = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);
    } else if (styleSet & HidNpadStyleTag_NpadJoyRight) {
        count = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);
    } else if (styleSet & HidNpadStyleTag_NpadJoyLeft) {
        count = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyLeft);
    }

    // Запасной перебор, если styleSet ещё не определился
    if (count == 0) count = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    if (count == 0) count = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    if (count == 0) count = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);
    if (count == 0) count = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);

    for (int i = 0; i < count; i++) {
        hidStartSixAxisSensor(handles[i]);
    }
    return count;
}

int main(int argc, char* argv[]) {
    NWindow* win = nwindowGetDefault();
    Framebuffer fb;
    framebufferCreate(&fb, win, SCREEN_W, SCREEN_H, PIXEL_FORMAT_RGBA_8888, 2);
    framebufferMakeLinear(&fb);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    // Первый опрос геймпада ДО инициализации датчиков, чтобы система увидела контроллер
    padUpdate(&pad);
    u32 currentStyle = padGetStyleSet(&pad);

    HidSixAxisSensorHandle handles[2];
    int handleCount = initSensors(handles, currentStyle);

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
        u32 newStyle = padGetStyleSet(&pad);

        // Если режим контроллера изменился (например, отстегнули Joy-Con) — перезапускаем датчики
        if (newStyle != currentStyle || handleCount == 0) {
            for (int i = 0; i < handleCount; i++) hidStopSixAxisSensor(handles[i]);
            currentStyle = newStyle;
            handleCount = initSensors(handles, currentStyle);
        }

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

        if (handleCount > 0) {
            HidSixAxisSensorState st = {0};
            // Пробуем сначала правый контроллер (индекс 1), если данных нет — берём 0
            int idx = (handleCount > 1) ? 1 : 0;
            if (hidGetSixAxisSensorStates(handles[idx], &st, 1) > 0) {
                gx = st.angular_velocity.x;
                gy = st.angular_velocity.y;
                gz = st.angular_velocity.z;
                sensorActive = true;
            } else if (idx == 1 && hidGetSixAxisSensorStates(handles[0], &st, 1) > 0) {
                gx = st.angular_velocity.x;
                gy = st.angular_velocity.y;
                gz = st.angular_velocity.z;
                sensorActive = true;
            }
        }

        // Учитываем все оси (и в вертикальном хвате, и в горизонтальном/портативном)
        float rawVx = -(gz + gy * 0.5f);
        float rawVy = -gx;

        if (fabsf(rawVx) < 0.015f) rawVx = 0.0f;
        if (fabsf(rawVy) < 0.015f) rawVy = 0.0f;

        smoothVx = smoothVx * 0.5f + rawVx * 0.5f;
        smoothVy = smoothVy * 0.5f + rawVy * 0.5f;

        curX += smoothVx * 40.0f;
        curY += smoothVy * 40.0f;

        // Запасное управление правым стиком (если гироскопа нет или для точной доводки)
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

        u32 stride;
        u32* framebuf = (u32*)framebufferBegin(&fb, &stride);
        u32 stridePixels = stride / sizeof(u32);

        for (int y = 0; y < SCREEN_H; y++) {
            memcpy(&framebuf[y * stridePixels], &canvas[y * SCREEN_W], SCREEN_W * sizeof(u32));
        }

        // Индикатор датчика в левом верхнем углу (Зелёный = гироскоп работает, Красный = не найден)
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

        framebufferEnd(&fb);
    }

    for (int i = 0; i < handleCount; i++) hidStopSixAxisSensor(handles[i]);
    framebufferClose(&fb);
    return 0;
}
