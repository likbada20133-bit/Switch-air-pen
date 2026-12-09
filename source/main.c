#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <switch.h>

#define MAX_POINTS 512
#define RESAMPLE_N 32
#define SQUARE_SIZE 250.0f
#define MAX_TEXT_LEN 1024

typedef struct {
    float x;
    float y;
} Point;

typedef struct {
    char character;
    Point points[RESAMPLE_N];
} GestureTemplate;

float distance(Point p1, Point p2) {
    float dx = p2.x - p1.x;
    float dy = p2.y - p1.y;
    return sqrtf(dx * dx + dy * dy);
}

float pathLength(Point* pts, int count) {
    float d = 0.0f;
    for (int i = 1; i < count; i++) {
        d += distance(pts[i - 1], pts[i]);
    }
    return d;
}

void resample(Point* src, int srcCount, Point* dst) {
    float I = pathLength(src, srcCount) / (RESAMPLE_N - 1);
    float D = 0.0f;
    dst[0] = src[0];
    int dstIdx = 1;

    Point temp[MAX_POINTS * 2];
    int tempCount = srcCount;
    for (int i = 0; i < srcCount; i++) temp[i] = src[i];

    for (int i = 1; i < tempCount && dstIdx < RESAMPLE_N; i++) {
        float d = distance(temp[i - 1], temp[i]);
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
    while (dstIdx < RESAMPLE_N) {
        dst[dstIdx++] = temp[tempCount - 1];
    }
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
    for (int i = 0; i < RESAMPLE_N; i++) {
        d += distance(a[i], b[i]);
    }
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
    if (count < 5) return '?';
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

int main(int argc, char* argv[]) {
    consoleInit(NULL);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    HidSixAxisSensorHandle handles[2];
    int handleCount = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    if (handleCount == 0) {
        handleCount = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);
    }
    for (int i = 0; i < handleCount; i++) {
        hidStartSixAxisSensor(handles[i]);
    }

    initDefaultTemplates();

    Point stroke[MAX_POINTS];
    int strokeLen = 0;
    float curX = 0.0f, curY = 0.0f;
    float smoothVx = 0.0f, smoothVy = 0.0f;

    char textBuffer[MAX_TEXT_LEN] = "";
    int textLen = 0;

    printf("\x1b[1;1H=== Joy-Con Air Pen (Prototype) ===");
    printf("\x1b[3;1H[Hold R]  : Draw letter in the air (L, C, V, O)");
    printf("\x1b[4;1H[A]       : Space | [B] : Backspace");
    printf("\x1b[5;1H[X]       : Save to sdmc:/air_notes.txt");
    printf("\x1b[6;1H[Plus]    : Exit");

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

        if (kDown & HidNpadButton_X) {
            FILE* f = fopen("sdmc:/air_notes.txt", "w");
            if (f) {
                fwrite(textBuffer, 1, textLen, f);
                fclose(f);
                printf("\x1b[20;1HSaved to sdmc:/air_notes.txt!   ");
            }
        }

        if (kDown & HidNpadButton_R) {
            strokeLen = 0;
            curX = 0.0f;
            curY = 0.0f;
            smoothVx = 0.0f;
            smoothVy = 0.0f;
        }

        if ((kHeld & HidNpadButton_R) && handleCount > 0) {
            HidSixAxisSensorState state;
            int sensorIdx = (handleCount > 1) ? 1 : 0;
            hidGetSixAxisSensorStates(handles[sensorIdx], &state, 1);

            float rawVx = -state.angular_velocity.y;
            float rawVy = -state.angular_velocity.x;

            smoothVx = smoothVx * 0.7f + rawVx * 0.3f;
            smoothVy = smoothVy * 0.7f + rawVy * 0.3f;

            curX += smoothVx * 10.0f;
            curY += smoothVy * 10.0f;

            if (strokeLen < MAX_POINTS) {
                stroke[strokeLen].x = curX;
                stroke[strokeLen].y = curY;
                strokeLen++;
            }
        }

        if (kUp & HidNpadButton_R) {
            char recognized = recognize(stroke, strokeLen);
            if (recognized != '?' && textLen < MAX_TEXT_LEN - 1) {
                textBuffer[textLen++] = recognized;
                textBuffer[textLen] = '\0';
            }
            printf("\x1b[18;1HLast stroke points: %d | Recognized: %c   ", strokeLen, recognized);
        }

        printf("\x1b[9;1HText: %s_                    ", textBuffer);
        consoleUpdate(NULL);
    }

    for (int i = 0; i < handleCount; i++) {
        hidStopSixAxisSensor(handles[i]);
    }
    consoleExit(NULL);
    return 0;
}
