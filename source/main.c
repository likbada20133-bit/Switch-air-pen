#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>
#include <switch.h>
#include <SDL.h>

#define SCREEN_W 1280
#define SCREEN_H 720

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
    SDL_Init(SDL_INIT_VIDEO);

    SDL_Window* window = SDL_CreateWindow("AirPen", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_W, SCREEN_H, 0);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    // Создаём текстуру-холст, чтобы рисунок сохранялся между кадрами
    SDL_Texture* canvas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, SCREEN_W, SCREEN_H);

    // Заливаем холст белым цветом
    SDL_SetRenderTarget(renderer, canvas);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderClear(renderer);
    SDL_SetRenderTarget(renderer, NULL);

    // Настройка кнопок и гироскопов Switch
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    HidSixAxisSensorHandle handles[4];
    int totalHandles = 0;
    totalHandles += hidGetSixAxisSensorHandles(&handles[totalHandles], 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    totalHandles += hidGetSixAxisSensorHandles(&handles[totalHandles], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    totalHandles += hidGetSixAxisSensorHandles(&handles[totalHandles], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);

    for (int i = 0; i < totalHandles; i++) {
        hidStartSixAxisSensor(handles[i]);
    }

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

        // X — очистить весь лист
        if (kDown & HidNpadButton_X) {
            SDL_SetRenderTarget(renderer, canvas);
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            SDL_RenderClear(renderer);
            SDL_SetRenderTarget(renderer, NULL);
        }

        // Y — вернуть курсор в центр
        if (kDown & HidNpadButton_Y) {
            cursorX = SCREEN_W / 2.0f;
            cursorY = SCREEN_H / 2.0f;
            prevX = cursorX;
            prevY = cursorY;
        }

        // A — сменить цвет кисти
        if (kDown & HidNpadButton_A) {
            colorIdx = (colorIdx + 1) % 4;
        }

        // Читаем гироскоп (берём правый сенсор, если их два в паре)
        float rawVx = 0.0f, rawVy = 0.0f;
        for (int i = 0; i < totalHandles; i++) {
            HidSixAxisSensorState state;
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

        // Если зажата R — рисуем прямо на текстуру холста
        if (kHeld & HidNpadButton_R) {
            SDL_SetRenderTarget(renderer, canvas);
            SDL_SetRenderDrawColor(renderer, colors[colorIdx].r, colors[colorIdx].g, colors[colorIdx].b, 255);
            drawThickLine(renderer, (int)prevX, (int)prevY, (int)cursorX, (int)cursorY, 4);
            SDL_SetRenderTarget(renderer, NULL);
        }

        prevX = cursorX;
        prevY = cursorY;

        // Выводим холст на экран + рисуем курсор поверх него
        SDL_RenderCopy(renderer, canvas, NULL, NULL);
        SDL_SetRenderDrawColor(renderer, colors[colorIdx].r, colors[colorIdx].g, colors[colorIdx].b, 255);
        SDL_Rect cursorRect = { (int)cursorX - 7, (int)cursorY - 7, 14, 14 };
        SDL_RenderFillRect(renderer, &cursorRect);

        SDL_RenderPresent(renderer);
    }

    for (int i = 0; i < totalHandles; i++) {
        hidStopSixAxisSensor(handles[i]);
    }
    SDL_DestroyTexture(canvas);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
