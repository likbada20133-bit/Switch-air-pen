#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>
#include <switch.h>
#include <SDL.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define MAX_SEGMENTS 30000

typedef struct {
    int x0, y0, x1, y1;
    u8 r, g, b;
    int radius;
} LineSegment;

void drawThickLine(SDL_Renderer* renderer, int x0, int y0, int x1, int y1, int radius) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;

    while (1) {
        SDL_Rect rect = { x0 - radius, y0 - radius, radius * 2, radius * 2 };
        SDL_RenderFillRect(renderer, &rect);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int main(int argc, char* argv[]) {
    // 1. Настройка кнопок и гироскопов Switch
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    HidSixAxisSensorHandle handles[4];
    int totalHandles = 0;
    totalHandles += hidGetSixAxisSensorHandles(&handles[totalHandles], 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    totalHandles += hidGetSixAxisSensorHandles(&handles[totalHandles], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);

    for (int i = 0; i < totalHandles; i++) {
        hidStartSixAxisSensor(handles[i]);
    }

    // 2. Инициализируем видео строго через программный рендер (без GPU/EGL крашей)
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        return 0;
    }

    SDL_Window* window = SDL_CreateWindow("AirPen", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_W, SCREEN_H, 0);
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

    LineSegment* segments = (LineSegment*)malloc(sizeof(LineSegment) * MAX_SEGMENTS);
    if (!segments) {
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }
    int segmentCount = 0;

    float cursorX = SCREEN_W / 2.0f;
    float cursorY = SCREEN_H / 2.0f;
    float prevX = cursorX, prevY = cursorY;
    float smoothVx = 0.0f, smoothVy = 0.0f;

    SDL_Color colors[] = {
        {20, 20, 20, 255},     // Чёрный
        {220, 40, 40, 255},    // Красный
        {30, 100, 230, 255},   // Синий
        {30, 170, 70, 255}     // Зелёный
    };
    int colorIdx = 0;

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);

        if (kDown & HidNpadButton_Plus) break;

        // X — очистить лист
        if (kDown & HidNpadButton_X) {
            segmentCount = 0;
        }

        // B — стереть линию назад
        if ((kHeld & HidNpadButton_B) && segmentCount > 0) {
            segmentCount -= 3;
            if (segmentCount < 0) segmentCount = 0;
        }

        // Y — вернуть курсор в центр
        if (kDown & HidNpadButton_Y) {
            cursorX = SCREEN_W / 2.0f;
            cursorY = SCREEN_H / 2.0f;
            prevX = cursorX;
            prevY = cursorY;
        }

        // A — сменить цвет
        if (kDown & HidNpadButton_A) {
            colorIdx = (colorIdx + 1) % 4;
        }

        // Читаем гироскоп с обнулённой структурой
        float rawVx = 0.0f, rawVy = 0.0f;
        for (int i = 0; i < totalHandles; i++) {
            HidSixAxisSensorState state = {0};
            if (hidGetSixAxisSensorStates(handles[i], &state, 1) > 0) {
                if (fabsf(state.angular_velocity.y) > 0.001f || fabsf(state.angular_velocity.x) > 0.001f) {
                    rawVx = -state.angular_velocity.y;
                    rawVy = -state.angular_velocity.x;
                }
            }
        }

        smoothVx = smoothVx * 0.65f + rawVx * 0.35f;
        smoothVy = smoothVy * 0.65f + rawVy * 0.35f;

        cursorX += smoothVx * 18.0f;
        cursorY += smoothVy * 18.0f;

        if (cursorX < 10) cursorX = 10;
        if (cursorX > SCREEN_W - 10) cursorX = SCREEN_W - 10;
        if (cursorY < 10) cursorY = 10;
        if (cursorY > SCREEN_H - 10) cursorY = SCREEN_H - 10;

        if (kDown & HidNpadButton_R) {
            prevX = cursorX;
            prevY = cursorY;
        }

        if ((kHeld & HidNpadButton_R) && segmentCount < MAX_SEGMENTS) {
            int ix0 = (int)prevX, iy0 = (int)prevY;
            int ix1 = (int)cursorX, iy1 = (int)cursorY;
            if (ix0 != ix1 || iy0 != iy1) {
                segments[segmentCount].x0 = ix0;
                segments[segmentCount].y0 = iy0;
                segments[segmentCount].x1 = ix1;
                segments[segmentCount].y1 = iy1;
                segments[segmentCount].r = colors[colorIdx].r;
                segments[segmentCount].g = colors[colorIdx].g;
                segments[segmentCount].b = colors[colorIdx].b;
                segments[segmentCount].radius = 4;
                segmentCount++;
            }
        }

        prevX = cursorX;
        prevY = cursorY;

        // Белый фон
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderClear(renderer);

        // Все линии рисунка
        for (int i = 0; i < segmentCount; i++) {
            SDL_SetRenderDrawColor(renderer, segments[i].r, segments[i].g, segments[i].b, 255);
            drawThickLine(renderer, segments[i].x0, segments[i].y0, segments[i].x1, segments[i].y1, segments[i].radius);
        }

        // Курсор-прицел
        SDL_SetRenderDrawColor(renderer, colors[colorIdx].r, colors[colorIdx].g, colors[colorIdx].b, 255);
        SDL_Rect cursorRect = { (int)cursorX - 7, (int)cursorY - 7, 14, 14 };
        SDL_RenderFillRect(renderer, &cursorRect);

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    free(segments);
    for (int i = 0; i < totalHandles; i++) {
        hidStopSixAxisSensor(handles[i]);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
