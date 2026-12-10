#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include <float.h>
#include <switch.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define COL_BLACK  0xFF1C1C1E
#define COL_RED    0xFF2125E5
#define COL_BROWN  0xFF374E6F
#define COL_GREEN  0xFF59C734
#define COL_ORANGE 0xFF0095FF

#define MAX_RAW_PTS 1024
#define NUM_POINTS  64
#define SQUARE_SIZE 250.0f
#define MAX_TEXT_LEN 27
#define STROKE_WAIT_FRAMES 45

typedef struct { float x, y; } Point2D;
typedef struct { char ch; int strokes; Point2D pts[NUM_POINTS]; } GestureTemplate;

static u32 bgBuffer[SCREEN_W * SCREEN_H], cachedScene[SCREEN_W * SCREEN_H];
static u32 canvas[SCREEN_W * SCREEN_H], undoCanvas[SCREEN_W * SCREEN_H];
static bool canUndo = false, uiDirty = true;

static char recognizedText[MAX_TEXT_LEN + 1] = {0};
static int textLen = 0;

static Point2D stroke1[MAX_RAW_PTS], stroke2[MAX_RAW_PTS];
static int count1 = 0, count2 = 0, strokeCount = 0, waitTimer = 0;

static const u32 PALETTE[3] = {COL_BLACK, COL_RED, COL_BROWN};
static int colorIdx = 0;
static bool isPaintMode = false, useComicSans = true;
static float modeAnim = 0.0f, fontAnim = 1.0f;
static int flashTimer = 0;
static u32 flashTint = COL_GREEN;

#define TOP_X 160
#define TOP_Y 22
#define TOP_W 960
#define TOP_H 74
#define LFT_X 32
#define LFT_Y 230
#define CAP_W 78
#define CAP_H 240
#define RGT_X 1170
#define RGT_Y 230

static const u8 FONT_REG[28][7] = {
    {0,0,0,0,0,0,0},{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {28,18,17,17,17,18,28},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},
    {17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},
    {16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,17,25,21,19,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},
    {31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},
    {17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{0,0,0,0,0,0,31}
};

static const char* COMIC_STR[28] = {
    "","19,40,89;36,76","11,19,51,62,74,55,15;55,76,88,69,19","82,71,40,12,15,18,49,78,87",
    "11,19,51,75,88,82,59,19","81,11,19,79;15,65","81,11,19;15,65","82,71,40,12,15,18,59,89,85,55",
    "11,19;81,89;15,85","31,71;51,59;39,79","31,81;61,67,49,29,17","11,19;81,15,89",
    "11,19,89","19,11,55,81,89","19,11,89,81","51,22,15,28,59,88,85,82,51",
    "19,11,61,83,65,15","51,22,15,28,59,88,85,82,51;67,99","19,11,61,83,65,15;55,89",
    "82,61,31,13,35,76,88,69,39,18","11,81;51,59","11,17,39,69,87,81","11,49,81",
    "11,39,54,79,81","11,89;81,19","11,55,81;55,59","11,81,19,89","19,89"
};

int glyphIdx(char c) {
    if (c >= 'A' && c <= 'Z') return (c - 'A') + 1;
    return (c == '_') ? 27 : 0;
}

void drawCapLine(u32* buf, u32 st, float x0, float y0, float x1, float y1, float r, u32 col) {
    int xA = (int)floorf((x0 < x1 ? x0 : x1) - r - 1), xB = (int)ceilf((x0 > x1 ? x0 : x1) + r + 1);
    int yA = (int)floorf((y0 < y1 ? y0 : y1) - r - 1), yB = (int)ceilf((y0 > y1 ? y0 : y1) + r + 1);
    if (xA < 0) xA = 0; if (yA < 0) yA = 0; if (xB >= SCREEN_W) xB = SCREEN_W - 1; if (yB >= SCREEN_H) yB = SCREEN_H - 1;
    float vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy, r2 = r * r;
    for (int py = yA; py <= yB; py++) {
        for (int px = xA; px <= xB; px++) {
            float wx = px - x0, wy = py - y0;
            float t = (l2 > 0.0001f) ? ((wx * vx + wy * vy) / l2) : 0.0f;
            if (t < 0.0f) t = 0.0f; else if (t > 1.0f) t = 1.0f;
            float dx = wx - t * vx, dy = wy - t * vy;
            if (dx * dx + dy * dy <= r2) buf[py * st + px] = col;
        }
    }
}

void drawChar(u32* buf, u32 st, int x, int y, char c, int sc, u32 col, bool comic) {
    int idx = glyphIdx(c);
    if (!comic) {
        for (int r = 0; r < 7; r++)
            for (int colIdx2 = 0; colIdx2 < 5; colIdx2++)
                if (FONT_REG[idx][r] & (1 << (4 - colIdx2)))
                    for (int sy = 0; sy < sc; sy++)
                        for (int sx = 0; sx < sc; sx++) {
                            int px = x + colIdx2 * sc + sx, py = y + r * sc + sy;
                            if (px >= 0 && px < SCREEN_W && py >= 0 && py < SCREEN_H) buf[py * st + px] = col;
                        }
    } else {
        const char* s = COMIC_STR[idx];
        float w = 5.6f * sc, h = 7.2f * sc, rad = 0.62f * sc, px = 0, py = 0;
        bool prev = false;
        for (int i = 0; s[i]; ) {
            if (s[i] == ';') { prev = false; i++; }
            else if (s[i] >= '1' && s[i] <= '9' && s[i+1] >= '1' && s[i+1] <= '9') {
                float gx = (s[i] - '1') / 8.0f, gy = (s[i+1] - '1') / 8.0f;
                float cx = x + gx * w - (gy - 0.5f) * (0.35f * sc), cy = y + gy * h;
                drawCapLine(buf, st, prev ? px : cx, prev ? py : cy, cx, cy, rad, col);
                px = cx; py = cy; prev = true; i += 2;
            } else i++;
        }
    }
}


float sdCap(float px, float py, float x, float y, float w, float h) {
    float r = (w < h ? w : h) * 0.5f;
    float dx = fabsf(px - (x + w * 0.5f)) - (w * 0.5f - r);
    float dy = fabsf(py - (y + h * 0.5f)) - (h * 0.5f - r);
    if (dx < 0.0f) dx = 0.0f; if (dy < 0.0f) dy = 0.0f;
    return sqrtf(dx * dx + dy * dy) - r;
}

u32 blend(u32 b, u8 tr, u8 tg, u8 tb, float a) {
    u8 r = (u8)((b & 0xFF) * (1.0f - a) + tr * a);
    u8 g = (u8)(((b >> 8) & 0xFF) * (1.0f - a) + tg * a);
    u8 bl = (u8)(((b >> 16) & 0xFF) * (1.0f - a) + tb * a);
    return (0xFF << 24) | (bl << 16) | (g << 8) | r;
}

void drawGlassOval(u32* buf, u32 st, int x, int y, int w, int h, u32 tint, bool hasTint) {
    int x0 = (x - 10 < 12) ? 12 : x - 10, y0 = (y - 10 < 12) ? 12 : y - 10;
    int x1 = (x + w + 10 > SCREEN_W - 12) ? SCREEN_W - 12 : x + w + 10;
    int y1 = (y + h + 10 > SCREEN_H - 12) ? SCREEN_H - 12 : y + h + 10;
    float cx = x + w * 0.5f, cy = y + h * 0.5f;
    for (int py = y0; py < y1; py++) {
        float relY = (float)(py - y) / h;
        for (int px = x0; px < x1; px++) {
            float d = sdCap(px, py, x, y, w, h);
            if (d <= 0.0f) {
                float lf = (d > -14.0f) ? (1.0f + d / 14.0f) : 0.0f;
                int rx = px + (int)((cx - px) * 0.12f * lf), ry = py + (int)((cy - py) * 0.18f * lf);
                if (rx < 8) rx = 8; else if (rx > SCREEN_W - 9) rx = SCREEN_W - 9;
                if (ry < 8) ry = 8; else if (ry > SCREEN_H - 9) ry = SCREEN_H - 9;
                u32 c0 = buf[ry*st+rx], c1 = buf[(ry-6)*st+(rx-6)], c2 = buf[(ry+6)*st+(rx+6)], c3 = buf[(ry-6)*st+(rx+6)], c4 = buf[(ry+6)*st+(rx-6)];
                u32 sr = ((c0&255)+(c1&255)+(c2&255)+(c3&255)+(c4&255))/5;
                u32 sg = (((c0>>8)&255)+((c1>>8)&255)+((c2>>8)&255)+((c3>>8)&255)+((c4>>8)&255))/5;
                u32 sb = (((c0>>16)&255)+((c1>>16)&255)+((c2>>16)&255)+((c3>>16)&255)+((c4>>16)&255))/5;
                u32 out = blend((0xFF<<24)|(sb<<16)|(sg<<8)|sr, 185, 215, 245, 0.34f);
                if (relY < 0.45f) out = blend(out, 255, 255, 255, (0.45f - relY) * 0.75f);
                if (d > -7.0f && d <= -2.0f) out = blend(out, 90, 140, 195, (1.0f - fabsf(d + 4.5f) / 2.5f) * 0.28f);
                if (d > -2.2f) out = blend(out, 255, 255, 255, (relY < 0.6f) ? 0.95f : 0.65f);
                if (hasTint) out = blend(out, tint & 255, (tint >> 8) & 255, (tint >> 16) & 255, 0.28f);
                buf[py * st + px] = out;
            } else if (d < 8.0f) {
                float sh = (1.0f - d / 8.0f);
                buf[py * st + px] = blend(buf[py * st + px], 50, 95, 145, sh * sh * 0.22f);
            }
        }
    }
}

void drawDrop(u32* buf, u32 st, int cx, int cy, int cw, int ch, float anim) {
    float m = sinf(anim * 3.1415926f), sh = m * 26.0f, sw = m * 6.0f;
    float ph = 102.0f + sh, pw = (cw - 16.0f) - sw, px = cx + 8.0f + sw * 0.5f;
    float py = (cy + 10.0f) + ((cy + ch - 112.0f) - (cy + 10.0f)) * anim - sh * 0.5f;
    for (int y = (int)py - 2; y <= (int)(py + ph) + 2; y++)
        for (int x = (int)px - 2; x <= (int)(px + pw) + 2; x++) {
            float d = sdCap(x, y, px, py, pw, ph);
            if (d <= 0.0f) buf[y * st + x] = blend(buf[y * st + x], 255, 255, 255, (d > -2.2f) ? 0.96f : 0.78f);
        }
}

void rebuildScene(void) {
    memcpy(cachedScene, bgBuffer, sizeof(bgBuffer));
    if (!isPaintMode) {
        drawGlassOval(cachedScene, SCREEN_W, TOP_X, TOP_Y, TOP_W, TOP_H, flashTint, flashTimer > 0);
        int sx = TOP_X + 34, sy = useComicSans ? (TOP_Y + 21) : (TOP_Y + 23), adv = useComicSans ? 32 : 24;
        for (int i = 0; i < textLen; i++) drawChar(cachedScene, SCREEN_W, sx + i * adv, sy, recognizedText[i], 4, PALETTE[colorIdx], useComicSans);
        if (textLen < MAX_TEXT_LEN) drawChar(cachedScene, SCREEN_W, sx + textLen * adv, sy, '_', 4, PALETTE[colorIdx], useComicSans);
    }
    drawGlassOval(cachedScene, SCREEN_W, LFT_X, LFT_Y, CAP_W, CAP_H, 0, false);
    drawGlassOval(cachedScene, SCREEN_W, RGT_X, RGT_Y, CAP_W, CAP_H, 0, false);
}

static GestureTemplate templates[40];
static int templateCount = 0;

float dist2D(Point2D a, Point2D b) { return hypotf(a.x - b.x, a.y - b.y); }
float pathLen(const Point2D* p, int n) { float d = 0; for (int i = 1; i < n; i++) d += dist2D(p[i-1], p[i]); return d; }

void resample(const Point2D* src, int n, Point2D* dst) {
    float I = pathLen(src, n) / (NUM_POINTS - 1), D = 0;
    Point2D w[MAX_RAW_PTS + NUM_POINTS];
    int wc = (n > MAX_RAW_PTS) ? MAX_RAW_PTS : n;
    memcpy(w, src, wc * sizeof(Point2D));
    dst[0] = w[0]; int dc = 1;
    for (int i = 1; i < wc && dc < NUM_POINTS; i++) {
        float d = dist2D(w[i-1], w[i]);
        if (D + d >= I && d > 0.0001f) {
            float t = (I - D) / d;
            Point2D q = {w[i-1].x + t * (w[i].x - w[i-1].x), w[i-1].y + t * (w[i].y - w[i-1].y)};
            dst[dc++] = q; w[i-1] = q; i--; D = 0;
        } else D += d;
    }
    while (dc < NUM_POINTS) dst[dc++] = w[wc - 1];
}

void normalize(Point2D* p) {
    float x0 = FLT_MAX, x1 = -FLT_MAX, y0 = FLT_MAX, y1 = -FLT_MAX, cx = 0, cy = 0;
    for (int i = 0; i < NUM_POINTS; i++) {
        if (p[i].x < x0) x0 = p[i].x; if (p[i].x > x1) x1 = p[i].x;
        if (p[i].y < y0) y0 = p[i].y; if (p[i].y > y1) y1 = p[i].y;
    }
    float sx = (x1 - x0 < 15.0f) ? 1.0f : SQUARE_SIZE / (x1 - x0);
    float sy = (y1 - y0 < 15.0f) ? 1.0f : SQUARE_SIZE / (y1 - y0);
    float s = (sx < sy) ? sx : sy;
    for (int i = 0; i < NUM_POINTS; i++) { p[i].x *= s; p[i].y *= s; cx += p[i].x; cy += p[i].y; }
    cx /= NUM_POINTS; cy /= NUM_POINTS;
    for (int i = 0; i < NUM_POINTS; i++) { p[i].x -= cx; p[i].y -= cy; }
}

void addT(char ch, int st, const char* coords) {
    if (templateCount >= 40) return;
    Point2D nodes[32]; int n = 0;
    for (int i = 0; coords[i]; ) {
        if (coords[i] >= '0' && coords[i] <= '9') {
            nodes[n].x = (coords[i] - '0') * 12.0f;
            nodes[n].y = (coords[i+1] - '0') * 12.0f;
            n++; i += 2;
        } else i++;
    }
    templates[templateCount].ch = ch;
    templates[templateCount].strokes = st;
    resample(nodes, n, templates[templateCount].pts);
    normalize(templates[templateCount].pts);
    templateCount++;
}

void initTemplates(void) {
    templateCount = 0;
    addT('A',1,"09,40,89"); addT('B',1,"00,09,49,67,44,04,44,62,40,00"); addT('C',1,"81,50,11,04,18,59,87");
    addT('D',1,"00,09,58,84,50,00"); addT('E',1,"81,20,02,34,74,34,06,29,88"); addT('G',1,"81,40,11,04,18,49,88,85,45");
    addT('H',1,"00,09,04,74,70,79"); addT('I',1,"40,49"); addT('J',1,"70,77,59,28,16");
    addT('K',1,"00,09,04,70,04,79"); addT('L',1,"00,09,79"); addT('M',1,"09,00,45,80,89");
    addT('N',1,"09,00,89,80"); addT('O',1,"40,11,04,18,49,88,94,81,40"); addT('P',1,"09,00,50,72,54,04");
    addT('R',1,"09,00,50,72,54,04,79"); addT('S',1,"71,40,11,23,75,78,49,18"); addT('U',1,"00,07,29,69,87,80");
    addT('V',1,"00,49,80"); addT('W',1,"00,29,43,69,80"); addT('Z',1,"00,80,09,89");
    addT(' ',1,"04,94"); addT('<',1,"94,04");
    addT('F',2,"70,00,09,04,64"); addT('Q',2,"40,11,04,18,49,88,94,81,40,56,99");
    addT('T',2,"00,80,40,49"); addT('T',2,"40,49,00,80"); addT('X',2,"00,89,80,09");
    addT('Y',2,"00,44,80,44,49"); addT('Y',2,"80,44,09,00,44"); addT('A',2,"09,40,89,25,65");
}


char recognize(void) {
    if (strokeCount == 0 || count1 < 5 || pathLen(stroke1, count1) < 40.0f) return 0;
    Point2D comb[MAX_RAW_PTS], cand[NUM_POINTS]; int tot = 0;
    for (int i = 0; i < count1 && tot < MAX_RAW_PTS; i++) comb[tot++] = stroke1[i];
    if (strokeCount == 2 && count2 >= 3)
        for (int i = 0; i < count2 && tot < MAX_RAW_PTS; i++) comb[tot++] = stroke2[i];
    resample(comb, tot, cand); normalize(cand);
    float best = FLT_MAX; char ch = 0;
    for (int i = 0; i < templateCount; i++) {
        if (templates[i].strokes == strokeCount) {
            float d = 0; for (int k = 0; k < NUM_POINTS; k++) d += dist2D(cand[k], templates[i].pts[k]);
            d /= NUM_POINTS;
            if (d < best) { best = d; ch = templates[i].ch; }
        }
    }
    return (1.0f - best / (0.5f * SQUARE_SIZE * 1.4142f) >= 0.62f) ? ch : 0;
}

void drawLine(int x0, int y0, int x1, int y1, u32 col) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    while (true) {
        for (int oy = -5; oy <= 5; oy++)
            for (int ox = -5; ox <= 5; ox++)
                if (ox*ox + oy*oy <= 25 && x0+ox >= 1 && x0+ox < SCREEN_W-1 && y0+oy >= 1 && y0+oy < SCREEN_H-1)
                    canvas[(y0+oy)*SCREEN_W + x0+ox] = col;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int setupSensors(u32 st, HidSixAxisSensorHandle* h) {
    int cnt = 0; Result rc = 1;
    if (st & HidNpadStyleTag_NpadHandheld) { cnt = 1; rc = hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld); }
    else if (st & HidNpadStyleTag_NpadJoyDual) { cnt = 2; rc = hidGetSixAxisSensorHandles(h, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual); }
    else if (st & HidNpadStyleTag_NpadFullKey) { cnt = 1; rc = hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey); }
    else if (st & HidNpadStyleTag_NpadJoyRight) { cnt = 1; rc = hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight); }
    else if (st & HidNpadStyleTag_NpadJoyLeft) { cnt = 1; rc = hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyLeft); }
    if (R_FAILED(rc)) return 0;
    int v = 0;
    for (int i = 0; i < cnt; i++) if (R_SUCCEEDED(hidStartSixAxisSensor(h[i]))) h[v++] = h[i];
    return v;
}

void finalizeChar(void) {
    char c = recognize();
    if (c == '<') { if (textLen > 0) recognizedText[--textLen] = 0; flashTint = COL_ORANGE; flashTimer = 14; uiDirty = true; }
    else if (c && textLen < MAX_TEXT_LEN) { recognizedText[textLen++] = c; recognizedText[textLen] = 0; flashTint = COL_GREEN; flashTimer = 14; uiDirty = true; }
    else if (count1 > 5) { flashTint = COL_RED; flashTimer = 14; uiDirty = true; }
    memset(canvas, 0, sizeof(canvas)); canUndo = false; count1 = count2 = strokeCount = waitTimer = 0;
}

int main(int argc, char* argv[]) {
    Framebuffer fb; framebufferCreate(&fb, nwindowGetDefault(), SCREEN_W, SCREEN_H, PIXEL_FORMAT_RGBA_8888, 2); framebufferMakeLinear(&fb);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard); PadState pad; padInitializeDefault(&pad); padUpdate(&pad);
    HidSixAxisSensorHandle h[2] = {0}; u32 lastSt = padGetStyleSet(&pad); int vCnt = setupSensors(lastSt, h);

    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++) {
            float w = 0.5f * ((float)x/SCREEN_W + (float)y/SCREEN_H) + 0.14f * sinf(x*0.0035f) * cosf(y*0.0048f);
            w = w < 0 ? 0 : (w > 1 ? 1 : w);
            bgBuffer[y*SCREEN_W+x] = (0xFF<<24) | ((u8)(250+w*5)<<16) | ((u8)(232+w*22)<<8) | (u8)(205+w*48);
        }
    initTemplates(); memset(canvas, 0, sizeof(canvas)); rebuildScene(); uiDirty = false;

    float curX = 640, curY = 360, svx = 0, svy = 0, sens = 52;
    int px = 640, py = 360; bool drawing = false;

    while (appletMainLoop()) {
        padUpdate(&pad);
        if (flashTimer > 0 && --flashTimer == 0) uiDirty = true;
        if (!isPaintMode && !drawing && waitTimer > 0 && --waitTimer == 0) finalizeChar();

        float tm = isPaintMode ? 1.0f : 0.0f, tf = useComicSans ? 1.0f : 0.0f;
        modeAnim = (fabsf(modeAnim - tm) > 0.005f) ? modeAnim + (tm - modeAnim) * 0.22f : tm;
        fontAnim = (fabsf(fontAnim - tf) > 0.005f) ? fontAnim + (tf - fontAnim) * 0.22f : tf;

        u32 st = padGetStyleSet(&pad);
        if (st != lastSt) { for (int i = 0; i < vCnt; i++) hidStopSixAxisSensor(h[i]); lastSt = st; vCnt = setupSensors(lastSt, h); }

        u64 kD = padGetButtonsDown(&pad), kH = padGetButtons(&pad), kU = padGetButtonsUp(&pad);
        if (kD & HidNpadButton_Plus) break;
        if (kD & HidNpadButton_Up) { sens += 8; if (sens > 120) sens = 120; }
        if (kD & HidNpadButton_Down) { sens -= 8; if (sens < 25) sens = 25; }
        if (kD & HidNpadButton_Right) { colorIdx = (colorIdx + 1) % 3; uiDirty = true; }
        if (kD & HidNpadButton_Left) { colorIdx = (colorIdx + 2) % 3; uiDirty = true; }

        if (kD & HidNpadButton_B) {
            memset(canvas, 0, sizeof(canvas)); canUndo = false; count1 = count2 = strokeCount = waitTimer = 0;
            if (!isPaintMode) { textLen = 0; recognizedText[0] = 0; }
            uiDirty = true;
        }
        if (kD & HidNpadButton_X) {
            if (isPaintMode && canUndo) { memcpy(canvas, undoCanvas, sizeof(canvas)); canUndo = false; }
            else if (!isPaintMode && textLen > 0) { recognizedText[--textLen] = 0; uiDirty = true; }
        }
        if (kD & HidNpadButton_Y) { curX = 640; curY = 360; svx = svy = 0; }

        float gx = 0, gy = 0, gz = 0;
        if (vCnt > 0) { HidSixAxisSensorState s = {0}; if (hidGetSixAxisSensorStates(h[vCnt > 1 ? 1 : 0], &s, 1) > 0) { gx = s.angular_velocity.x; gy = s.angular_velocity.y; gz = s.angular_velocity.z; } }
        float rvx = -(gz + gy * 0.5f), rvy = -gx;
        if (fabsf(rvx) < 0.005f) rvx = 0; if (fabsf(rvy) < 0.005f) rvy = 0;
        svx = svx * 0.65f + rvx * 0.35f; svy = svy * 0.65f + rvy * 0.35f;
        curX += svx * sens; curY += svy * sens;

        HidAnalogStickState rs = padGetStickPos(&pad, 1);
        if (abs(rs.x) > 3000) curX += (rs.x / 32767.0f) * 9.0f;
        if (abs(rs.y) > 3000) curY -= (rs.y / 32767.0f) * 9.0f;
        if (curX < 15) curX = 15; else if (curX > SCREEN_W - 15) curX = SCREEN_W - 15;
        if (curY < 15) curY = 15; else if (curY > SCREEN_H - 15) curY = SCREEN_H - 15;

        int ix = (int)curX, iy = (int)curY;
        u64 btn = HidNpadButton_R | HidNpadButton_ZR | HidNpadButton_A;
        if (kD & btn) {
            if (sdCap(curX, curY, LFT_X, LFT_Y, CAP_W, CAP_H) <= 6.0f) {
                bool np = (curY >= LFT_Y + CAP_H * 0.5f);
                if (np != isPaintMode) { isPaintMode = np; memset(canvas, 0, sizeof(canvas)); canUndo = false; count1 = count2 = strokeCount = waitTimer = 0; uiDirty = true; }
                drawing = false;
            } else if (sdCap(curX, curY, RGT_X, RGT_Y, CAP_W, CAP_H) <= 6.0f) {
                useComicSans = (curY >= RGT_Y + CAP_H * 0.5f); uiDirty = true; drawing = false;
            } else {
                if (isPaintMode) { memcpy(undoCanvas, canvas, sizeof(canvas)); canUndo = true; }
                drawing = true; px = ix; py = iy;
                if (!isPaintMode) {
                    if (strokeCount == 0) { count1 = 0; stroke1[count1++] = (Point2D){curX, curY}; strokeCount = 1; }
                    else if (strokeCount == 1) { count2 = 0; stroke2[count2++] = (Point2D){curX, curY}; strokeCount = 2; }
                }
            }
        }
        if ((kH & btn) && drawing) {
            drawLine(px, py, ix, iy, PALETTE[colorIdx]);
            if (!isPaintMode) {
                if (strokeCount == 1 && count1 < MAX_RAW_PTS && (ix != px || iy != py)) stroke1[count1++] = (Point2D){curX, curY};
                else if (strokeCount == 2 && count2 < MAX_RAW_PTS && (ix != px || iy != py)) stroke2[count2++] = (Point2D){curX, curY};
            }
            px = ix; py = iy;
        }
        if ((kU & btn) && !(kH & btn) && drawing) {
            drawing = false;
            if (!isPaintMode) { if (strokeCount == 1) waitTimer = STROKE_WAIT_FRAMES; else if (strokeCount == 2) finalizeChar(); }
        }

        if (uiDirty) { rebuildScene(); uiDirty = false; }
        u32 stride; u32* fbPtr = (u32*)framebufferBegin(&fb, &stride); u32 sp = stride / 4;
        for (int y = 0; y < SCREEN_H; y++) {
            u32* d = &fbPtr[y * sp]; const u32* s = &cachedScene[y * SCREEN_W]; const u32* c = &canvas[y * SCREEN_W];
            memcpy(d, s, SCREEN_W * 4);
            for (int x = 0; x < SCREEN_W; x++) if (c[x]) d[x] = c[x];
        }

        drawDrop(fbPtr, sp, LFT_X, LFT_Y, CAP_W, CAP_H, modeAnim);
        drawChar(fbPtr, sp, LFT_X + 27, LFT_Y + 46, 'T', 5, (modeAnim < 0.5f) ? PALETTE[colorIdx] : 0xFF6B7785, false);
        drawCapLine(fbPtr, sp, LFT_X + 29, LFT_Y + 188, LFT_X + 48, LFT_Y + 169, 3.6f, (modeAnim >= 0.5f) ? PALETTE[colorIdx] : 0xFF6B7785);
        drawCapLine(fbPtr, sp, LFT_X + 26, LFT_Y + 191, LFT_X + 30, LFT_Y + 187, 2.2f, (modeAnim >= 0.5f) ? PALETTE[colorIdx] : 0xFF6B7785);

        drawDrop(fbPtr, sp, RGT_X, RGT_Y, CAP_W, CAP_H, fontAnim);
        drawChar(fbPtr, sp, RGT_X + 27, RGT_Y + 46, 'A', 5, (fontAnim < 0.5f) ? PALETTE[colorIdx] : 0xFF6B7785, false);
        drawChar(fbPtr, sp, RGT_X + 26, RGT_Y + 158, 'A', 5, (fontAnim >= 0.5f) ? PALETTE[colorIdx] : 0xFF6B7785, true);

        u32 cc = PALETTE[colorIdx];
        for (int d = -12; d <= 12; d++) if (abs(d) > 2) { fbPtr[iy * sp + ix + d] = cc; fbPtr[(iy + d) * sp + ix] = cc; }
        framebufferEnd(&fb);
    }
    for (int i = 0; i < vCnt; i++) hidStopSixAxisSensor(h[i]);
    framebufferClose(&fb); return 0;
}
