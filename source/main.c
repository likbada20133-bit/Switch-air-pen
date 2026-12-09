#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include <switch.h>

#define CON_W 80
#define CON_H 45

int main(int argc, char* argv[]) {
    consoleInit(NULL);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    padUpdate(&pad);

    HidSixAxisSensorHandle rawHandles[2];
    HidSixAxisSensorHandle validHandles[2];
    int validCount = 0;

    int found = hidGetSixAxisSensorHandles(rawHandles, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    if (found == 0) found = hidGetSixAxisSensorHandles(rawHandles, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    if (found == 0) found = hidGetSixAxisSensorHandles(rawHandles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);
    if (found == 0) found = hidGetSixAxisSensorHandles(rawHandles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);

    for (int i = 0; i < found && validCount < 2; i++) {
        if (R_SUCCEEDED(hidStartSixAxisSensor(rawHandles[i]))) {
            validHandles[validCount++] = rawHandles[i];
        }
    }

    bool canvas[CON_H + 1][CON_W + 1];
    memset(canvas, 0, sizeof(canvas));

    float curX = CON_W / 2.0f;
    float curY = CON_H / 2.0f;
    float smoothVx = 0.0f, smoothVy = 0.0f;

    int prevX = (int)curX;
    int prevY = (int)curY;

    printf("\x1b[47m\x1b[30m\x1b[2J");
    printf("\x1b[1;2H[AirPen] Sensors: %d | [R] Draw | [B] Clear | [Y] Center | [+] Exit", validCount);

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);

        if (kDown & HidNpadButton_Plus) break;

        if (kDown & HidNpadButton_B) {
            memset(canvas, 0, sizeof(canvas));
            printf("\x1b[47m\x1b[30m\x1b[2J");
            printf("\x1b[1;2H[AirPen] Sensors: %d | [R] Draw | [B] Clear | [Y] Center | [+] Exit", validCount);
        }

        if (kDown & HidNpadButton_Y) {
            curX = CON_W / 2.0f;
            curY = CON_H / 2.0f;
            smoothVx = 0.0f;
            smoothVy = 0.0f;
        }

        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
        for (int i = validCount - 1; i >= 0; i--) {
            HidSixAxisSensorState st = {0};
            if (hidGetSixAxisSensorStates(validHandles[i], &st, 1) > 0) {
                gx = st.angular_velocity.x;
                gy = st.angular_velocity.y;
                gz = st.angular_velocity.z;
                break;
            }
        }

        float rawVx = -(gz + gy * 0.5f);
        float rawVy = -gx;

        if (fabsf(rawVx) < 0.02f) rawVx = 0.0f;
        if (fabsf(rawVy) < 0.02f) rawVy = 0.0f;

        smoothVx = smoothVx * 0.5f + rawVx * 0.5f;
        smoothVy = smoothVy * 0.5f + rawVy * 0.5f;

        curX += smoothVx * 2.5f;
        curY += smoothVy * 1.3f;

        HidAnalogStickState rStick = padGetStickPos(&pad, 1);
        if (abs(rStick.x) > 3000) curX += (rStick.x / 32767.0f) * 0.6f;
        if (abs(rStick.y) > 3000) curY -= (rStick.y / 32767.0f) * 0.35f;

        if (curX < 1.0f) curX = 1.0f;
        if (curX > (float)CON_W) curX = (float)CON_W;
        if (curY < 2.0f) curY = 2.0f;
        if (curY > (float)CON_H) curY = (float)CON_H;

        int ix = (int)curX;
        int iy = (int)curY;

        if (canvas[prevY][prevX]) {
            printf("\x1b[%d;%dH\x1b[40m \x1b[47m", prevY, prevX);
        } else {
            printf("\x1b[%d;%dH\x1b[47m ", prevY, prevX);
        }

        if (kHeld & HidNpadButton_R) {
            canvas[iy][ix] = true;
            printf("\x1b[%d;%dH\x1b[40m \x1b[47m", iy, ix);
        }

        printf("\x1b[%d;%dH\x1b[31m+\x1b[30m", iy, ix);

        prevX = ix;
        prevY = iy;

        consoleUpdate(NULL);
    }

    for (int i = 0; i < validCount; i++) hidStopSixAxisSensor(validHandles[i]);
    consoleExit(NULL);
    return 0;
}
