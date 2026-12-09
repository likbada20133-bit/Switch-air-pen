#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <switch.h>

#define FB_WIDTH  1280
#define FB_HEIGHT 720

#define MAX_POINTS 1024
#define RESAMPLE_N 32
#define SQUARE_SIZE 250.0f
#define MAX_TEXT_LEN 64

typedef struct {
    float x;
    float y;
} Point;

typedef struct {
    char character;
    Point points[RESAMPLE_N];
} GestureTemplate;

// --- Рисование напрямую на экран Switch (1280x720) ---

void drawPixel(u32* fb, u32 stride, int x, int y, u32 color) {
    if (x >= 0 && x < FB_WIDTH && y >= 0 && y < FB_HEIGHT) {
        fb[y * (stride / 4) + x] = color;
    }
}

void drawThickPoint(u32* fb, u32 stride, int cx, int cy, int radius, u32 color) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx * dx + dy * dy <= radius * radius) {
                drawPixel(fb, stride, cx + dx, cy + dy, color);
            }
        }
    }
}

void drawLine(u32* fb, u32 stride, int x0, int y0, int x1, int y1, int radius, u32 color) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;

    while (1) {
        drawThickPoint(fb, stride, x0, y0, radius, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

// --- Математика распознавания ---

float distance(Point p1, Point p2) {
    float dx = p2.x - p1.x;
    float dy = p2.y - p1.y;
    return sqrtf(dx * dx + dy * dy);
}

float pathLength(Point* pts, int count) {
    float d = 0.0f;
    for (int i = 1; i < count; i++) d += distance(pts[i - 1], pts[i]);
    return d;
}

void resample(Point* src, int srcCount, Point* dst) {
    float I = pathLength(src, srcCount) / (RESAMPLE_N - 1);
    if (I < 1e-4f) I = 1e-4f;
    float D = 0.0f;
    dst[0] = src[0];
    int dstIdx = 1;

    Point temp[MAX_POINTS * 2];
    int tempCount = srcCount;
    for (int i = 0; i < srcCount; i++) temp[i] = src[i];

    for (int i = 1; i < tempCount && dstIdx < RESAMPLE_N; i++) {
        float d = distance(temp[i - 1], temp[i]);
        if (d < 1e-4f) continue;
        if ((D + d) >= I) {
            float qx = temp[i - 1].x + ((I - D) / d) * (temp[i].x - temp[i - 1].x);
            float qy = temp[i - 1].y + ((I - D) / d) * (temp[i].y - temp[i - 1].y);
            Point q = {qx, qy};
            dst[dstIdx++] = q;
            for (int j = tempCount; j > i; j--) temp[j] = temp[j - 1];
            temp[i] = q;
            tempCount++;
            D = 0.0f;
        } else {
            D += d;
        }
    }
    while (dstIdx < RESAMPLE_N) dst[dstIdx++] = temp[tempCount - 1];
}

void normalizeGesture(Point* pts) {
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    for (int i = 0; i < RESAMPLE_N; i++) {
        if (pts[i].x < minX) minX = pts[i].x;
        if (pts[i].x > maxX) maxX = pts[i].x;
        if (pts[i].y < minY) minY = pts[i].y;
        if (pts[i].y > maxY) maxY = pts[i].y;
    }
    float width = maxX - minX;
    float height = maxY - minY;
    if (width < 1e-3f) width = 1.0f;
    if (height < 1e-3f) height = 1.0f;

    float cx = 0.0f, cy = 0.0f;
    for (int i = 0; i < RESAMPLE_N; i++) {
        pts[i].x = (pts[i].x - minX) * (SQUARE_SIZE / width);
        pts[i].y = (pts[i].y - minY) * (SQUARE_SIZE / height);
        cx += pts[i].x;
        cy += pts[i].y;
    }
    cx /= RESAMPLE_N;
    cy /= RESAMPLE_N;
    for (int i = 0; i < RESAMPLE_N; i++) {
        pts[i].x -= cx;
        pts[i].y -= cy;
    }
}

float pathDistance(Point* a, Point* b) {
    float d = 0.0f;
    for (int i = 0; i < RESAMPLE_N; i++) d += distance(a[i], b[i]);
    return d / RESAMPLE_N;
}

GestureTemplate templates[10];
int templateCount = 0;

void addTemplate(char ch, Point* rawPoints, int count) {
    if (templateCount >= 10) return;
    templates[templateCount].character = ch;
    resample(rawPoints, count, templates[templateCount].points);
    normalizeGesture(templates[templateCount].points);
    templateCount++;
}

void initDefaultTemplates() {
    Point ptsL[] = {{0, 0}, {0, 50}, {0, 100}, {50, 100}, {100, 100}};
    addTemplate('L', ptsL, 5);

    Point ptsC[] = {{100, 0}, {30, 10}, {0, 50}, {30, 90}, {100, 100}};
    addTemplate('C', ptsC, 5);

    Point ptsV[] = {{0, 0}, {25, 50}, {50, 100}, {75, 50}, {100, 0}};
    addTemplate('V', ptsV, 5);

    Point ptsO[16];
    for (int i = 0; i < 16; i++) {
        float angle = (2.0f * M_PI * i) / 15.0f;
        ptsO[i].x = cosf(angle) * 50.0f;
        ptsO[i].y = sinf(angle) * 50.0f;
    }
    addTemplate('O', ptsO, 16);
}

char recognize(Point* rawPoints, int count) {
    if (count < 8) return '?';
    Point candidate[RESAMPLE_N];
    resample(rawPoints, count, candidate);
    normalizeGesture(candidate);

    float bestDist = 1e9f;
    char bestChar = '?';
    for (int i = 0; i < templateCount; i++) {
        float d = pathDistance(candidate, templates[i].points);
        if (d < bestDist) {
            bestDist = d;
            bestChar = templates[i].character;
        }
    }
    return bestChar;
}

// --- Главная функция с графическим холстом ---

int main(int argc, char* argv[]) {
    NWindow* win = nwindowGetDefault();
    Framebuffer fb;
    framebufferCreate(&fb, win, FB_WIDTH, FB_HEIGHT, PIXEL_FORMAT_RGBA_8888, 2);
    framebufferMakeLinear(&fb);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    // Запускаем гироскопы для ВСЕХ возможных режимов (Handheld, Dual, одиночный правый)
    HidSixAxisSensorHandle handles[4];
    int totalHandles = 0;
    totalHandles += hidGetSixAxisSensorHandles(&handles[totalHandles], 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    totalHandles += hidGetSixAxisSensorHandles(&handles[totalHandles], 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    totalHandles += hidGetSixAxisSensorHandles(&handles[totalHandles], 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);

    for (int i = 0; i < totalHandles; i++) {
        hidStartSixAxisSensor(handles[i]);
    }

    initDefaultTemplates();

    // Постоянный холст в памяти (белый фон)
    u32* canvas = (u32*)malloc(FB_WIDTH * FB_HEIGHT * sizeof(u32));
    memset(canvas, 0xFF, FB_WIDTH * FB_HEIGHT * sizeof(u32));

    Point stroke[MAX_POINTS];
    int strokeLen = 0;

    float cursorX = FB_WIDTH / 2.0f;
    float cursorY = FB_HEIGHT / 2.0f;
    float prevX = cursorX, prevY = cursorY;
    float smoothVx = 0.0f, smoothVy = 0.0f;

    u32 colors[] = {
        RGBA8_MAXALPHA(20, 20, 20),     // Чёрный
        RGBA8_MAXALPHA(220, 40, 40),    // Красный
        RGBA8_MAXALPHA(30, 100, 230),   // Синий
        RGBA8_MAXALPHA(30, 170, 70)     // Зелёный
    };
    int colorIdx = 0;

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);
        u64 kUp = padGetButtonsUp(&pad);

        if (kDown & HidNpadButton_Plus) break;

        // X — очистить весь лист
        if (kDown & HidNpadButton_X) {
            memset(canvas, 0xFF, FB_WIDTH * FB_HEIGHT * sizeof(u32));
        }

        // Y — вернуть курсор в центр экрана
        if (kDown & HidNpadButton_Y) {
            cursorX = FB_WIDTH / 2.0f;
            cursorY = FB_HEIGHT / 2.0f;
            prevX = cursorX;
            prevY = cursorY;
        }

        // A — сменить цвет кисти
        if (kDown & HidNpadButton_A) {
            colorIdx = (colorIdx + 1) % 4;
        }

        // Опрашиваем все активные гироскопы и берём тот, который сейчас двигается
        float rawVx = 0.0f, rawVy = 0.0f;
        for (int i = 0; i < totalHandles; i++) {
            HidSixAxisSensorState state;
            if (hidGetSixAxisSensorStates(handles[i], &state, 1) > 0) {
                // Суммируем, если датчик активен (у неактивного нули)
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
        if (cursorX > FB_WIDTH - 10) cursorX = FB_WIDTH - 10;
        if (cursorY < 10) cursorY = 10;
        if (cursorY > FB_HEIGHT - 10) cursorY = FB_HEIGHT - 10;

        if (kDown & HidNpadButton_R) {
            strokeLen = 0;
            prevX = cursorX;
            prevY = cursorY;
        }

        if (kHeld & HidNpadButton_R) {
            drawLine(canvas, FB_WIDTH * 4, (int)prevX, (int)prevY, (int)cursorX, (int)cursorY, 5, colors[colorIdx]);
            if (strokeLen < MAX_POINTS) {
                stroke[strokeLen].x = cursorX;
                stroke[strokeLen].y = cursorY;
                strokeLen++;
            }
        }

        if (kUp & HidNpadButton_R) {
            recognize(stroke, strokeLen);
        }

        prevX = cursorX;
        prevY = cursorY;

        // Копируем холст на экран и рисуем сверху курсор-прицел
        u32 stride;
        u32* framebuf = (u32*)framebufferBegin(&fb, &stride);
        memcpy(framebuf, canvas, FB_WIDTH * FB_HEIGHT * sizeof(u32));
        drawThickPoint(framebuf, stride, (int)cursorX, (int)cursorY, 8, colors[colorIdx]);
        framebufferEnd(&fb);
    }

    free(canvas);
    for (int i = 0; i < totalHandles; i++) {
        hidStopSixAxisSensor(handles[i]);
    }
    framebufferClose(&fb);
    return 0;
}

