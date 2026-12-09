#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>
#include <switch.h>
#include <SDL2/SDL.h>

#define SCREEN_W 1280
#define SCREEN_H 720

typedef struct {
    u8 r, g, b;
} ColorRGB;

const ColorRGB PALETTE[] = {
    {0, 0, 0},       // Чёрный
    {220, 30, 30},   // Красный
    {30, 90, 230},   // Синий
    {20, 170, 50},   // Зелёный
    {240, 200, 0},   // Жёлтый
    {170, 40, 200},  // Фиолетовый
    {255, 255, 255}  // Ластик (белый)
};
#define PALETTE_COUNT 7

#define MAX_STROKES 300
#define MAX_PTS_PER_STROKE 256

typedef struct {
    s16 x;
    s16 y;
} Pt;

typedef struct {
    Pt pts[MAX_PTS_PER_STROKE];
    int count;
    int colorIdx;
    int radius;
} Stroke;

static Stroke strokes[MAX_STROKES];
static int strokeCount = 0;

void drawCircle(SDL_Renderer* ren, int cx, int cy, int radius) {
    for (int dy = -radius; dy <= radius; dy++) {
        int dx = (int)sqrtf((float)(radius * radius - dy * dy));
        SDL_RenderDrawLine(ren, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

void drawThickLine(SDL_Renderer* ren, int x0, int y0, int x1, int y1, int radius) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;

    while (true) {
        drawCircle(ren, x0, y0, radius);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int main(int argc, char* argv[]) {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) return 0;

    SDL_Window* window = SDL_CreateWindow("AirPen", 0, 0, SCREEN_W, SCREEN_H, 0);
    if (!window) {
        SDL_Quit();
        return 0;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    padUpdate(&pad);

    // Безопасная инициализация гироскопа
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
    int brushRadius = 5;

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);

        if (kDown & HidNpadButton_Plus) break;

        if (kDown & HidNpadButton_Right) colorIdx = (colorIdx + 1) % PALETTE_COUNT;
        if (kDown & HidNpadButton_Left) colorIdx = (colorIdx - 1 + PALETTE_COUNT) % PALETTE_COUNT;

        if ((kDown & HidNpadButton_Up) && brushRadius < 22) brushRadius += 2;
        if ((kDown & HidNpadButton_Down) && brushRadius > 2) brushRadius -= 2;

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
            strokes[strokeCount].colorIdx = colorIdx;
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

        // Белый фон
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderClear(renderer);

        // Отрисовка всех линий
        for (int s = 0; s < strokeCount; s++) {
            Stroke* st = &strokes[s];
            ColorRGB c = PALETTE[st->colorIdx];
            SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, 255);

            if (st->count == 1) {
                drawCircle(renderer, st->pts[0].x, st->pts[0].y, st->radius);
            } else {
                for (int p = 1; p < st->count; p++) {
                    drawThickLine(renderer,
                                  st->pts[p - 1].x, st->pts[p - 1].y,
                                  st->pts[p].x, st->pts[p].y,
                                  st->radius);
                }
            }
        }

        // Палитра вверху слева
        for (int p = 0; p < PALETTE_COUNT; p++) {
            int boxX = 20 + p * 38;
            int boxY = 15;
            int size = (p == colorIdx) ? 30 : 22;

            SDL_Rect border = { boxX - 2, boxY - 2, size + 4, size + 4 };
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderFillRect(renderer, &border);

            SDL_Rect fill = { boxX, boxY, size, size };
            SDL_SetRenderDrawColor(renderer, PALETTE[p].r, PALETTE[p].g, PALETTE[p].b, 255);
            SDL_RenderFillRect(renderer, &fill);
        }

        // Кружок размера кисти
        ColorRGB curCol = (colorIdx == 6) ? (ColorRGB){150, 150, 150} : PALETTE[colorIdx];
        SDL_SetRenderDrawColor(renderer, curCol.r, curCol.g, curCol.b, 255);
        drawCircle(renderer, 20 + PALETTE_COUNT * 38 + 25, 30, brushRadius);

        // Индикатор гироскопа справа вверху
        if (sensorActive) SDL_SetRenderDrawColor(renderer, 0, 200, 0, 255);
        else SDL_SetRenderDrawColor(renderer, 220, 0, 0, 255);
        SDL_Rect statusRect = { SCREEN_W - 40, 15, 22, 22 };
        SDL_RenderFillRect(renderer, &statusRect);

        // Прицел-курсор
        SDL_SetRenderDrawColor(renderer, curCol.r, curCol.g, curCol.b, 255);
        int crossLen = brushRadius + 6;
        if (crossLen > 15) crossLen = 15;
        SDL_RenderDrawLine(renderer, ix - crossLen, iy, ix + crossLen, iy);
        SDL_RenderDrawLine(renderer, ix, iy - crossLen, ix, iy + crossLen);

        SDL_RenderPresent(renderer);
    }

    for (int i = 0; i < validCount; i++) hidStopSixAxisSensor(validHandles[i]);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
