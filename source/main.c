#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include <switch.h>

#define MAX_POINTS 512
#define RESAMPLE_N 32
#define SQUARE_SIZE 250.0f
#define MAX_TEXT_LEN 1024
#define BOX_X 20
#define BOX_Y 10
#define BOX_W 40
#define BOX_H 16

typedef struct { float x; float y; } Point;
typedef struct { char character; Point points[RESAMPLE_N]; } GestureTemplate;

float distance(Point p1, Point p2) {
    float dx = p2.x - p1.x, dy = p2.y - p1.y;
    return sqrtf(dx * dx + dy * dy);
}

float pathLength(Point* pts, int count) {
    float d = 0.0f;
    for (int i = 1; i < count; i++) d += distance(pts[i - 1], pts[i]);
    return d;
}

void resample(Point* src, int srcCount, Point* dst) {
    float len = pathLength(src, srcCount);
    if (len < 1e-3f) {
        for (int i = 0; i < RESAMPLE_N; i++) dst[i] = *src;
        return;
    }
    float I = len / (RESAMPLE_N - 1), D = 0.0f;
    *dst = *src;
    int dstIdx = 1, tempCount = srcCount;
    static Point temp[MAX_POINTS * 2];
    for (int i = 0; i < srcCount; i++) temp[i] = src[i];

    for (int i = 1; i < tempCount && dstIdx < RESAMPLE_N; i++) {
        float d = distance(temp[i - 1], temp[i]);
        if (d < 1e-4f) continue;
        if ((D + d) >= I && tempCount < MAX_POINTS * 2 - 1) {
            Point q = {
                temp[i - 1].x + ((I - D) / d) * (temp[i].x - temp[i - 1].x),
                temp[i - 1].y + ((I - D) / d) * (temp[i].y - temp[i - 1].y)
            };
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
    float scale = fmaxf(width, height);
    if (scale < 1e-3f) scale = 1.0f;

    float cx = 0.0f, cy = 0.0f;
    for (int i = 0; i < RESAMPLE_N; i++) {
        pts[i].x = (pts[i].x - minX) * (SQUARE_SIZE / scale);
        pts[i].y = (pts[i].y - minY) * (SQUARE_SIZE / scale);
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

GestureTemplate templates[16];
int templateCount = 0;

void addTemplate(char ch, Point* rawPoints, int count) {
    if (templateCount >= 16) return;
    templates[templateCount].character = ch;
    resample(rawPoints, count, templates[templateCount].points);
    normalizeGesture(templates[templateCount].points);
    templateCount++;
}

void initDefaultTemplates() {
    Point ptsS[] = {{85, 15}, {50, 0}, {15, 15}, {25, 40}, {50, 50}, {75, 60}, {85, 85}, {50, 100}, {15, 85}};
    addTemplate('S', ptsS, 9);

    Point ptsV[] = {{0, 0}, {25, 50}, {50, 100}, {75, 50}, {100, 0}};
    addTemplate('V', ptsV, 5);

    Point ptsO_CW[] = {{50, 0}, {85, 15}, {100, 50}, {85, 85}, {50, 100}, {15, 85}, {0, 50}, {15, 15}, {50, 0}};
    addTemplate('O', ptsO_CW, 9);

    Point ptsO_CCW[] = {{50, 0}, {15, 15}, {0, 50}, {15, 85}, {50, 100}, {85, 85}, {100, 50}, {85, 15}, {50, 0}};
    addTemplate('O', ptsO_CCW, 9);
}

char recognize(Point* rawPoints, int count, int* outScore) {
    *outScore = 0;
    if (count < 8 || pathLength(rawPoints, count) < 35.0f) return '?';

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

    float fullDiag = sqrtf(SQUARE_SIZE * SQUARE_SIZE + SQUARE_SIZE * SQUARE_SIZE);
    float score = (1.0f - (bestDist / fullDiag)) * 100.0f;
    if (score < 0.0f) score = 0.0f;
    if (score > 100.0f) score = 100.0f;
    *outScore = (int)score;

    return (*outScore < 60) ? '?' : bestChar;
}

void clearBox() {
    for (int y = 1; y <= BOX_H; y++) {
        printf("\x1b[%d;%dH%*s", BOX_Y + y, BOX_X + 1, BOX_W, "");
    }
}

int main(int argc, char* argv[]) {
    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    // Поиск гироскопа во всех режимах (Handheld, JoyDual, Pro Controller, одиночный правый Joy-Con)
    HidSixAxisSensorHandle handles[2];
    int handleCount = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    if (handleCount == 0) handleCount = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    if (handleCount == 0) handleCount = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);
    if (handleCount == 0) handleCount = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);
    for (int i = 0; i < handleCount; i++) hidStartSixAxisSensor(handles[i]);

    initDefaultTemplates();
    Point stroke[MAX_POINTS];
    int strokeLen = 0;
    int prevCursorX = BOX_X + BOX_W / 2;
    int prevCursorY = BOX_Y + BOX_H / 2;
    int textLen = 0;
    float curX = 0.0f, curY = 0.0f, smoothVx = 0.0f, smoothVy = 0.0f;
    char textBuffer[MAX_TEXT_LEN] = "";

    printf("\x1b[1;1H=== Air-pen (Sensors: %d) ===", handleCount);
    printf("\x1b[3;1H[Hold R]  : Draw in the air");
    printf("\x1b[4;1H[A]       : Space | [B] : Backspace | [Y] : Center");
    printf("\x1b[5;1H[X]       : Save to sdmc:/air_notes.txt");
    printf("\x1b[6;1H[Plus]    : Exit");
    printf("\x1b[8;1HLetters: S, V, O");

    // Отрисовка рамки
    for (int y = 0; y <= BOX_H + 1; y++) {
        for (int x = 0; x <= BOX_W + 1; x++) {
            if (y == 0 || y == BOX_H + 1 || x == 0 || x == BOX_W + 1) {
                printf("\x1b[%d;%dH#", BOX_Y + y, BOX_X + x);
            }
        }
    }

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);
        u64 kUp = padGetButtonsUp(&pad);

        if (kDown & HidNpadButton_Plus) break;

        if ((kDown & HidNpadButton_A) && textLen < MAX_TEXT_LEN - 1) {
            textBuffer[textLen++] = ' ';
            textBuffer[textLen] = '\0';
        }
        if ((kDown & HidNpadButton_B) && textLen > 0) {
            textBuffer[--textLen] = '\0';
        }
        if (kDown & HidNpadButton_Y) {
            curX = 0.0f; curY = 0.0f; smoothVx = 0.0f; smoothVy = 0.0f;
            clearBox();
        }
        if (kDown & HidNpadButton_X) {
            FILE* f = fopen("sdmc:/air_notes.txt", "w");
            if (f) {
                fwrite(textBuffer, 1, textLen, f);
                fclose(f);
                printf("\x1b[32;1HSaved to sdmc:/air_notes.txt!   ");
            }
        }
        if (kDown & HidNpadButton_R) {
            strokeLen = 0;
            curX = 0.0f; curY = 0.0f; smoothVx = 0.0f; smoothVy = 0.0f;
            clearBox();
        }

        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
        if (handleCount > 0) {
            HidSixAxisSensorState st = {0};
            int idx = (handleCount > 1) ? 1 : 0; // Берем правый Joy-Con, если их два
            if (hidGetSixAxisSensorStates(handles[idx], &st, 1) > 0) {
                gx = st.angular_velocity.x;
                gy = st.angular_velocity.y;
                gz = st.angular_velocity.z;
            }
        }

        float rawVx = -(gy + gz);
        float rawVy = -gx;
        if (fabsf(rawVx) < 0.02f) rawVx = 0.0f;
        if (fabsf(rawVy) < 0.02f) rawVy = 0.0f;

        smoothVx = smoothVx * 0.6f + rawVx * 0.4f;
        smoothVy = smoothVy * 0.6f + rawVy * 0.4f;
        curX += smoothVx * 22.0f;
        curY += smoothVy * 22.0f;

        if ((kHeld & HidNpadButton_R) && strokeLen < MAX_POINTS) {
            stroke[strokeLen].x = curX;
            stroke[strokeLen].y = curY;
            strokeLen++;
        }

        if (kUp & HidNpadButton_R) {
            int score = 0;
            char recognized = recognize(stroke, strokeLen, &score);
            if (recognized != '?' && textLen < MAX_TEXT_LEN - 1) {
                textBuffer[textLen++] = recognized;
                textBuffer[textLen] = '\0';
            }
            clearBox();
            printf("\x1b[30;1HPoints: %d | Match: %d%% | Result: %c      ", strokeLen, score, recognized);
        }

        // Если R зажата — оставляем след '.', если не зажата — стираем старый курсор
        printf("\x1b[%d;%dH%c", prevCursorY, prevCursorX, (kHeld & HidNpadButton_R) ? '.' : ' ');

        int cursorX = BOX_X + (BOX_W / 2) + (int)(curX * 0.15f);
        int cursorY = BOX_Y + (BOX_H / 2) + (int)(curY * 0.08f);
        if (cursorX < BOX_X + 1) cursorX = BOX_X + 1;
        if (cursorX > BOX_X + BOX_W) cursorX = BOX_X + BOX_W;
        if (cursorY < BOX_Y + 1) cursorY = BOX_Y + 1;
        if (cursorY > BOX_Y + BOX_H) cursorY = BOX_Y + BOX_H;

        printf("\x1b[%d;%dH%c", cursorY, cursorX, (kHeld & HidNpadButton_R) ? '*' : '+');
        prevCursorX = cursorX;
        prevCursorY = cursorY;

        printf("\x1b[28;1HText: %s_   ", textBuffer);

        consoleUpdate(NULL);
    }

    for (int i = 0; i < handleCount; i++) hidStopSixAxisSensor(handles[i]);
    consoleExit(NULL);
    return 0;
}
