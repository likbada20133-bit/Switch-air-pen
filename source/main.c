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
#define PI_VAL 3.14159265f
#define BOX_X 20
#define BOX_Y 12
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
    if (len < 1e-3f) { for (int i = 0; i < RESAMPLE_N; i++) dst[i] = *src; return; }
    float I = len / (RESAMPLE_N - 1), D = 0.0f;
    *dst = *src;
    int dstIdx = 1, tempCount = srcCount;
    Point temp[MAX_POINTS * 4];
    for (int i = 0; i < srcCount; i++) temp[i] = src[i];
    for (int i = 1; i < tempCount && dstIdx < RESAMPLE_N; i++) {
        float d = distance(temp[i - 1], temp[i]);
        if (d < 1e-4f) continue;
        if ((D + d) >= I && tempCount < MAX_POINTS * 4 - 1) {
            Point q = { temp[i - 1].x + ((I - D) / d) * (temp[i].x - temp[i - 1].x), temp[i - 1].y + ((I - D) / d) * (temp[i].y - temp[i - 1].y) };
            dst[dstIdx++] = q;
            for (int j = tempCount; j > i; j--) temp[j] = temp[j - 1];
            temp[i] = q; tempCount++; D = 0.0f;
        } else { D += d; }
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
    float width = (maxX - minX < 1e-3f) ? 1.0f : (maxX - minX);
    float height = (maxY - minY < 1e-3f) ? 1.0f : (maxY - minY);
    float cx = 0.0f, cy = 0.0f;
    for (int i = 0; i < RESAMPLE_N; i++) {
        pts[i].x = (pts[i].x - minX) * (SQUARE_SIZE / width);
        pts[i].y = (pts[i].y - minY) * (SQUARE_SIZE / height);
        cx += pts[i].x; cy += pts[i].y;
    }
    cx /= RESAMPLE_N; cy /= RESAMPLE_N;
    for (int i = 0; i < RESAMPLE_N; i++) { pts[i].x -= cx; pts[i].y -= cy; }
}

float pathDistance(Point* a, Point* b) {
    float d = 0.0f;
    for (int i = 0; i < RESAMPLE_N; i++) d += distance(a[i], b[i]);
    return d / RESAMPLE_N;
}

GestureTemplate templates[6];
int templateCount = 0;

void addTemplate(char ch, Point* rawPoints, int count) {
    if (templateCount >= 6) return;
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
    Point ptsO_CW[16], ptsO_CCW[16];
    for (int i = 0; i < 16; i++) {
        float a1 = -PI_VAL / 2.0f + (2.0f * PI_VAL * i) / 15.0f;
        float a2 = -PI_VAL / 2.0f - (2.0f * PI_VAL * i) / 15.0f;
        ptsO_CW[i].x = cosf(a1) * 50.0f; ptsO_CW[i].y = sinf(a1) * 50.0f;
        ptsO_CCW[i].x = cosf(a2) * 50.0f; ptsO_CCW[i].y = sinf(a2) * 50.0f;
    }
    addTemplate('O', ptsO_CW, 16);
    addTemplate('O', ptsO_CCW, 16);
}

char recognize(Point* rawPoints, int count, int* outScore) {
    *outScore = 0;
    if (count < 8 || pathLength(rawPoints, count) < 35.0f) return '?';
    Point candidate[RESAMPLE_N];
    resample(rawPoints, count, candidate);
    normalizeGesture(candidate);
    float bestDist = 1e9f; char bestChar = '?';
    for (int i = 0; i < templateCount; i++) {
        float d = pathDistance(candidate, templates[i].points);
        if (d < bestDist) { bestDist = d; bestChar = templates[i].character; }
    }
    float fullDiag = sqrtf(SQUARE_SIZE * SQUARE_SIZE + SQUARE_SIZE * SQUARE_SIZE);
    float score = (1.0f - (bestDist / fullDiag)) * 100.0f;
    if (score < 0.0f) score = 0.0f;
    if (score > 100.0f) score = 100.0f;
    *outScore = (int)score;
    return (*outScore < 60) ? '?' : bestChar;
}

int main(int argc, char* argv[]) {
    consoleInit(NULL);
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Vertical);
    padConfigureInput(2, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeAny(&pad);

    // Собираем ТОЛЬКО правые датчики из всех возможных режимов
    HidSixAxisSensorHandle hHand[2], hDual[2], hRight1[1], hRight2[1], hFull[1];
    int cHand = hidGetSixAxisSensorHandles(hHand, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    int cDual = hidGetSixAxisSensorHandles(hDual, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    int cRight1 = hidGetSixAxisSensorHandles(hRight1, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);
    int cRight2 = hidGetSixAxisSensorHandles(hRight2, 1, HidNpadIdType_No2, HidNpadStyleTag_NpadJoyRight);
    int cFull = hidGetSixAxisSensorHandles(hFull, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);

    for (int i = 0; i < cHand; i++) hidStartSixAxisSensor(*(hHand + i));
    for (int i = 0; i < cDual; i++) hidStartSixAxisSensor(*(hDual + i));
    for (int i = 0; i < cRight1; i++) hidStartSixAxisSensor(*(hRight1 + i));
    for (int i = 0; i < cRight2; i++) hidStartSixAxisSensor(*(hRight2 + i));
    for (int i = 0; i < cFull; i++) hidStartSixAxisSensor(*(hFull + i));

    HidSixAxisSensorHandle rightSensors[6];
    int totalRight = 0;
    if (cHand >= 2) rightSensors[totalRight++] = *(hHand + 1);
    if (cDual >= 2) rightSensors[totalRight++] = *(hDual + 1);
    if (cRight1 >= 1) rightSensors[totalRight++] = *hRight1;
    if (cRight2 >= 1) rightSensors[totalRight++] = *hRight2;
    if (cFull >= 1) rightSensors[totalRight++] = *hFull;

    initDefaultTemplates();
    Point stroke[MAX_POINTS];
    int strokeLen = 0, prevCursorX = BOX_X + BOX_W / 2, prevCursorY = BOX_Y + BOX_H / 2, textLen = 0;
    float curX = 0.0f, curY = 0.0f, smoothVx = 0.0f, smoothVy = 0.0f;
    char textBuffer[MAX_TEXT_LEN] = "";

    printf("\x1b[1;1H=== Air-pen: Air will (Right Sensors: %d) ===", totalRight);
    printf("\x1b[3;1H[Hold R]  : Draw in the air");
    printf("\x1b[4;1H[A]       : Space | [B] : Backspace | [Y] : Center");
    printf("\x1b[5;1H[X]       : Save to sdmc:/air_notes.txt");
    printf("\x1b[6;1H[Plus]    : Exit");
    printf("\x1b[8;1HLetters: S, V, O");

    for (int y = 0; y <= BOX_H + 1; y++) {
        for (int x = 0; x <= BOX_W + 1; x++) {
            if (y == 0 || y == BOX_H + 1 || x == 0 || x == BOX_W + 1) printf("\x1b[%d;%dH#", BOX_Y + y, BOX_X + x);
        }
    }

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);
        u64 kUp = padGetButtonsUp(&pad);

        if (kDown & HidNpadButton_Plus) break;
        if ((kDown & HidNpadButton_A) && textLen < MAX_TEXT_LEN - 1) { textBuffer[textLen++] = ' '; textBuffer[textLen] = '\0'; }
        if ((kDown & HidNpadButton_B) && textLen > 0) { textBuffer[--textLen] = '\0'; }
        if (kDown & HidNpadButton_Y) { curX = 0.0f; curY = 0.0f; smoothVx = 0.0f; smoothVy = 0.0f; }
        if (kDown & HidNpadButton_X) {
            FILE* f = fopen("sdmc:/air_notes.txt", "w");
            if (f) { fwrite(textBuffer, 1, textLen, f); fclose(f); printf("\x1b[32;1HSaved to sdmc:/air_notes.txt!   "); }
        }
        if (kDown & HidNpadButton_R) { strokeLen = 0; curX = 0.0f; curY = 0.0f; smoothVx = 0.0f; smoothVy = 0.0f; }

        float bestMag = 0.0f, gx = 0.0f, gy = 0.0f, gz = 0.0f;
        for (int i = 0; i < totalRight; i++) {
            HidSixAxisSensorState st = {0};
            if (hidGetSixAxisSensorStates(*(rightSensors + i), &st, 1) > 0) {
                float mag = fabsf(st.angular_velocity.x) + fabsf(st.angular_velocity.y) + fabsf(st.angular_velocity.z);
                if (mag > bestMag) { bestMag = mag; gx = st.angular_velocity.x; gy = st.angular_velocity.y; gz = st.angular_velocity.z; }
            }
        }

        float rawVx = -(gy + gz), rawVy = -gx;
        if (fabsf(rawVx) < 0.02f) rawVx = 0.0f;
        if (fabsf(rawVy) < 0.02f) rawVy = 0.0f;
        smoothVx = smoothVx * 0.6f + rawVx * 0.4f;
        smoothVy = smoothVy * 0.6f + rawVy * 0.4f;
        curX += smoothVx * 22.0f;
        curY += smoothVy * 22.0f;
        if ((kHeld & HidNpadButton_R) && strokeLen < MAX_POINTS) { stroke[strokeLen].x = curX; stroke[strokeLen].y = curY; strokeLen++; }

        if (kUp & HidNpadButton_R) {
            int score = 0;
            char recognized = recognize(stroke, strokeLen, &score);
            if (recognized != '?' && textLen < MAX_TEXT_LEN - 1) { textBuffer[textLen++] = recognized; textBuffer[textLen] = '\0'; }
            printf("\x1b[30;1HPoints: %d | Match: %d%% | Result: %c      ", strokeLen, score, recognized);
        }

        printf("\x1b[%d;%dH ", prevCursorY, prevCursorX);
        int cursorX = BOX_X + (BOX_W / 2) + (int)(curX * 0.15f);
        int cursorY = BOX_Y + (BOX_H / 2) + (int)(curY * 0.08f);
        if (cursorX < BOX_X + 1) cursorX = BOX_X + 1;
        if (cursorX > BOX_X + BOX_W) cursorX = BOX_X + BOX_W;
        if (cursorY < BOX_Y + 1) cursorY = BOX_Y + 1;
        if (cursorY > BOX_Y + BOX_H) cursorY = BOX_Y + BOX_H;
        printf("\x1b[%d;%dH+", cursorY, cursorX);
        prevCursorX = cursorX; prevCursorY = cursorY;

        printf("\x1b[10;1HText: %s_                    ", textBuffer);
