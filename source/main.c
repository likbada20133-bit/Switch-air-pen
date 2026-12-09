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
    float len = pathLength(src, srcCount);
    if (len < 1e-3f) {
        for (int i = 0; i < RESAMPLE_N; i++) dst[i] = *src;
        return;
    }
    float I = len / (RESAMPLE_N - 1);
    float D = 0.0f;
    *dst = *src;
    int dstIdx = 1;
    Point temp[MAX_POINTS * 4];
    int tempCount = srcCount;
    for (int i = 0; i < srcCount; i++) temp[i] = src[i];
    for (int i = 1; i < tempCount && dstIdx < RESAMPLE_N; i++) {
        float d = distance(temp[i - 1], temp[i]);
        if (d < 1e-4f) continue;
        if ((D + d) >= I && tempCount < MAX_POINTS * 4 - 1) {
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
    Point ptsO_CW[16];
    for (int i = 0; i < 16; i++) {
        float angle = -PI_VAL / 2.0f + (2.0f * PI_VAL * i) / 15.0f;
        ptsO_CW[i].x = cosf(angle) * 50.0f;
        ptsO_CW[i].y = sinf(angle) * 50.0f;
    }
    addTemplate('O', ptsO_CW, 16);
    Point ptsO_CCW[16];
    for (int i = 0; i < 16; i++) {
        float angle = -PI_VAL / 2.0f - (2.0f * PI_VAL * i) / 15.0f;
        ptsO_CCW[i].x = cosf(angle) * 50.0f;
        ptsO_CCW[i].y = sinf(angle) * 50.0f;
    }
    addTemplate('O', ptsO_CCW, 16);
}

char recognize(Point* rawPoints, int count, int* outScore) {
    *outScore = 0;
    if (count < 5) return '?';
    Point candidate[RESAMPLE_N];
    resample(rawPoints, count, candidate);
    normalizeGesture(candidate);
    float bestDist = 1e9f;
    char bestChar = '?';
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
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    HidSixAxisSensorHandle hHandheld[2];
    int cHandheld = hidGetSixAxisSensorHandles(hHandheld, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    HidSixAxisSensorHandle hDual[2];
    int cDual = hidGetSixAxisSensorHandles(hDual, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    HidSixAxisSensorHandle hRight[1];
    int cRight = hidGetSixAxisSensorHandles(hRight, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);

    for (int i = 0; i < cHandheld; i++) hidStartSixAxisSensor(hHandheld[i]);
    for (int i = 0; i < cDual; i++) hidStartSixAxisSensor(hDual[i]);
    for (int i = 0; i < cRight; i++) hidStartSixAxisSensor(hRight[i]);

    initDefaultTemplates();

    Point stroke[MAX_POINTS];
    int strokeLen = 0;
    float curX = 0.0f, curY = 0.0f;
    float smoothVx = 0.0f, smoothVy = 0.0f;
    int prevCursorX = BOX_X + BOX_W / 2;
    int prevCursorY = BOX_Y + BOX_H / 2;
    char textBuffer[MAX_TEXT_LEN] = "";
    int textLen = 0;

    printf("\x1b[1;1H=== Joy-Con Air Pen (60%% Match) ===");
    printf("\x1b[3;1H[Hold R]  : Draw in the air");
    printf("\x1b[4;1H[A]       : Space | [B] : Backspace");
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
        if (kDown & HidNpadButton_X) {
            FILE* f = fopen("sdmc:/air_notes.txt", "w");
            if (f) { fwrite(textBuffer, 1, textLen, f); fclose(f); printf("\x1b[31;1HSaved to sdmc:/air_notes.txt!   "); }
        }
        if (kDown & HidNpadButton_R) { strokeLen = 0; curX = 0.0f; curY = 0.0f; smoothVx = 0.0f; smoothVy = 0.0f; }

        HidSixAxisSensorHandle candidates[3];
        int candCount = 0;
        if (cHandheld >= 2) candidates[candCount++] = *(hHandheld + 1);
        if (cDual >= 2) candidates[candCount++] = *(hDual + 1);
        if (cRight >= 1) candidates[candCount++] = *hRight;

        float bestMag = 0.0f;
        float rawVx = 0.0f, rawVy = 0.0f;
        for (int i = 0; i < candCount; i++) {
            HidSixAxisSensorState st = {0};
            if (hidGetSixAxisSensorStates(candidates[i], &st, 1) > 0) {
                float mag = fabsf(st.angular_velocity.x) + fabsf(st.angular_velocity.y);
                if (mag > bestMag) {
                    bestMag = mag;
                    rawVx = -st.angular_velocity.y;
                    rawVy = -st.angular_velocity.x;
                }
            }
        }

        if (fabsf(rawVx) < 0.03f) rawVx = 0.0f;
        if (fabsf(rawVy) < 0.03f) rawVy = 0.0f;
        smoothVx = smoothVx * 0.7f + rawVx * 0.3f;
        smoothVy = smoothVy * 0.7f + rawVy * 0.3f;
        curX += smoothVx * 10.0f;
        curY += smoothVy * 10.0f;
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
        prevCursorX = cursorX;
        prevCursorY = cursorY;

        printf("\x1b[10;1HText: %s_                    ", textBuffer);
        consoleUpdate(NULL);
    }

    for (int i = 0; i < cHandheld; i++) hidStopSixAxisSensor(hHandheld[i]);
    for (int i = 0; i < cDual; i++) hidStopSixAxisSensor(hDual[i]);
    for (int i = 0; i < cRight; i++) hidStopSixAxisSensor(hRight[i]);
    consoleExit(NULL);
    return 0;
}

