#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include <float.h>
#include <switch.h>

#define W 1280
#define H 720
#define NP 64
#define MR 1024

typedef struct { float x, y; } Pt;
typedef struct { char c; int s; Pt p[NP]; } Tmpl;

static u32 bg[W*H], sc[W*H], cv[W*H];
static bool dirty = 1, comic = 1, paintMode = 0, eraser = 0;
static char txt[32] = {0};
static int tLen = 0, c1 = 0, c2 = 0, sCnt = 0, wTmr = 0, cIdx = 0, pCol = 0, brushR = 5, fTmr = 0, tCnt = 0;
static Pt s1[MR], s2[MR];

static const u32 PAL[3] = {0xFF1C1C1E, 0xFF2125E5, 0xFF374E6F};
static const u32 PPAL[8] = {
    0xFF1C1C1E, // 1. Графитовый (чёрный)
    0xFF303BFF, // 2. Красный
    0xFFFF7A00, // 3. Синий
    0xFF59C734, // 4. Зелёный
    0xFF0095FF, // 5. Оранжевый
    0xFF00CCFF, // 6. Жёлтый
    0xFFDE52AF, // 7. Фиолетовый
    0xFFFFFFFF  // 8. Белый
};

static float fAnim = 1.0f, mAnim = 0.0f;
static u32 fTint = 0xFF34C759;
static Tmpl tmpl[40];

static HidVibrationDeviceHandle vibH[2] = {0};
static int vibCnt = 0, vibSeq = 0, vibTmr = 0;

static const u8 FREG[28][7] = {
    {0,0,0,0,0,0,0},{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{28,18,17,17,17,18,28},
    {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,17,25,21,19,17,17},
    {14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},
    {31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{0,0,0,0,0,0,31}
};

static const char* FCOM[28] = {
    "","19,40,89;36,76","11,19,51,62,74,55,15;55,76,88,69,19","82,71,40,12,15,18,49,78,87","11,19,51,75,88,82,59,19",
    "81,11,19,79;15,65","81,11,19;15,65","82,71,40,12,15,18,59,89,85,55","11,19;81,89;15,85","31,71;51,59;39,79",
    "31,81;61,67,49,29,17","11,19;81,15,89","11,19,89","19,11,55,81,89","19,11,89,81","51,22,15,28,59,88,85,82,51",
    "19,11,61,83,65,15","51,22,15,28,59,88,85,82,51;67,99","19,11,61,83,65,15;55,89","82,61,31,13,35,76,88,69,39,18",
    "11,81;51,59","11,17,39,69,87,81","11,49,81","11,39,54,79,81","11,89;81,19","11,55,81;55,59","11,81,19,89","19,89"
};

void setVib(float amp, float freq) {
    if (vibCnt <= 0) return;
    HidVibrationValue v = {0};
    v.amp_low = amp; v.freq_low = freq;
    v.amp_high = amp * 0.7f; v.freq_high = freq * 2.0f;
    HidVibrationValue vals[2] = {v, v};
    hidSendVibrationValues(vibH, vals, vibCnt);
}

void triggerVib(int type) {
    if (type == 1) { vibSeq = 1; vibTmr = 4; setVib(0.45f, 160.0f); }
    else if (type == 2) { vibSeq = 3; vibTmr = 4; setVib(0.60f, 120.0f); }
}

void updateVib(void) {
    if (vibTmr <= 0) return;
    if (--vibTmr == 0) {
        if (vibSeq == 1) { setVib(0.0f, 160.0f); vibSeq = 0; }
        else if (vibSeq == 3) { setVib(0.0f, 120.0f); vibSeq = 2; vibTmr = 3; }
        else if (vibSeq == 2) { setVib(0.60f, 120.0f); vibSeq = 1; vibTmr = 4; }
    }
}

void capLine(u32* b, u32 st, float x0, float y0, float x1, float y1, float r, u32 col) {
    int xA = (int)fmaxf(0, floorf(fminf(x0,x1)-r-1)), xB = (int)fminf(W-1, ceilf(fmaxf(x0,x1)+r+1));
    int yA = (int)fmaxf(0, floorf(fminf(y0,y1)-r-1)), yB = (int)fminf(H-1, ceilf(fmaxf(y0,y1)+r+1));
    float vx = x1-x0, vy = y1-y0, l2 = vx*vx+vy*vy, r2 = r*r;
    for (int y = yA; y <= yB; y++) for (int x = xA; x <= xB; x++) {
        float wx = x-x0, wy = y-y0, t = l2 > 1e-4f ? fminf(1, fmaxf(0, (wx*vx+wy*vy)/l2)) : 0;
        float dx = wx-t*vx, dy = wy-t*vy;
        if (dx*dx+dy*dy <= r2) b[y*st+x] = col;
    }
}

void drawCh(u32* b, u32 st, int x, int y, char c, int s, u32 col, bool cm) {
    int idx = (c >= 'A' && c <= 'Z') ? c-'A'+1 : (c == '_' ? 27 : 0);
    if (!cm) {
        for (int r = 0; r < 7; r++) for (int k = 0; k < 5; k++) if (FREG[idx][r] & (1<<(4-k)))
            for (int sy = 0; sy < s; sy++) for (int sx = 0; sx < s; sx++)
                if (x+k*s+sx >= 0 && x+k*s+sx < W && y+r*s+sy >= 0 && y+r*s+sy < H) b[(y+r*s+sy)*st+x+k*s+sx] = col;
    } else {
        const char* p = FCOM[idx]; float w = 5.6f*s, h = 7.2f*s, rad = 0.62f*s, px = 0, py = 0; bool pr = 0;
        for (int i = 0; p[i]; ) {
            if (p[i] == ';') { pr = 0; i++; }
            else if (p[i] >= '1' && p[i] <= '9') {
                float gx = (p[i]-'1')/8.0f, gy = (p[i+1]-'1')/8.0f, cx = x+gx*w-(gy-0.5f)*0.35f*s, cy = y+gy*h;
                capLine(b, st, pr?px:cx, pr?py:cy, cx, cy, rad, col); px = cx; py = cy; pr = 1; i += 2;
            } else i++;
        }
    }
}


float sdCap(float px, float py, float x, float y, float w, float h) {
    float r = fminf(w,h)*0.5f, dx = fmaxf(0, fabsf(px-(x+w*0.5f))-(w*0.5f-r)), dy = fmaxf(0, fabsf(py-(y+h*0.5f))-(h*0.5f-r));
    return hypotf(dx,dy) - r;
}

u32 mixC(u32 b, u8 r, u8 g, u8 bl, float a) {
    return (0xFF<<24)|((u8)(((b>>16)&255)*(1-a)+bl*a)<<16)|((u8)(((b>>8)&255)*(1-a)+g*a)<<8)|(u8)((b&255)*(1-a)+r*a);
}

void glassOval(u32* b, u32 st, int x, int y, int w, int h, u32 tint, bool ht) {
    int x0 = (int)fmaxf(12, x-10), y0 = (int)fmaxf(12, y-10), x1 = (int)fminf(W-12, x+w+10), y1 = (int)fminf(H-12, y+h+10);
    float cx = x+w*0.5f, cy = y+h*0.5f;
    for (int py = y0; py < y1; py++) {
        float ry0 = (float)(py-y)/h;
        for (int px = x0; px < x1; px++) {
            float d = sdCap(px, py, x, y, w, h);
            if (d <= 0) {
                float lf = d > -14 ? 1+d/14 : 0;
                int rx = (int)fminf(W-9, fmaxf(8, px+(cx-px)*0.12f*lf)), ry = (int)fminf(H-9, fmaxf(8, py+(cy-py)*0.18f*lf));
                u32 q[5] = {b[ry*st+rx], b[(ry-6)*st+rx-6], b[(ry+6)*st+rx+6], b[(ry-6)*st+rx+6], b[(ry+6)*st+rx-6]};
                u32 sr=0, sg=0, sb=0; for(int k=0;k<5;k++){sr+=q[k]&255; sg+=(q[k]>>8)&255; sb+=(q[k]>>16)&255;}
                u32 o = mixC((0xFF<<24)|((sb/5)<<16)|((sg/5)<<8)|(sr/5), 185, 215, 245, 0.34f);
                if (ry0 < 0.45f) o = mixC(o, 255, 255, 255, (0.45f-ry0)*0.75f);
                if (d > -7 && d <= -2) o = mixC(o, 90, 140, 195, (1-fabsf(d+4.5f)/2.5f)*0.28f);
                if (d > -2.2f) o = mixC(o, 255, 255, 255, ry0 < 0.6f ? 0.95f : 0.65f);
                if (ht) o = mixC(o, tint&255, (tint>>8)&255, (tint>>16)&255, 0.28f);
                b[py*st+px] = o;
            } else if (d < 8) { float sh = 1-d/8; b[py*st+px] = mixC(b[py*st+px], 50, 95, 145, sh*sh*0.22f); }
        }
    }
}

void drawPill(u32* b, u32 st, float px, float py, float pw, float ph) {
    for (int y = (int)py-2; y <= (int)(py+ph)+2; y++) for (int x = (int)px-2; x <= (int)(px+pw)+2; x++) {
        float d = sdCap(x, y, px, py, pw, ph);
        if (d <= 0) b[y*st+x] = mixC(b[y*st+x], 255, 255, 255, d > -2.2f ? 0.96f : 0.78f);
    }
}

void drawSwatch(u32* b, u32 st, int x, int y, int w, int h, u32 col, bool sel, bool isEraser) {
    if (sel) {
        for (int py = y - 4; py < y + h + 4; py++)
            for (int px = x - 4; px < x + w + 4; px++)
                b[py*st + px] = 0xFFFFFFFF;
        for (int py = y - 2; py < y + h + 2; py++)
            for (int px = x - 2; px < x + w + 2; px++)
                b[py*st + px] = 0xFF1C1C1E;
    }
    for (int py = y; py < y + h; py++) {
        for (int px = x; px < x + w; px++) {
            if (!isEraser) {
                b[py*st + px] = col;
            } else {
                bool chk = (((px - x) / 8) + ((py - y) / 8)) % 2 == 0;
                b[py*st + px] = chk ? 0xFFF4F6F9 : 0xFFD5DCE4;
            }
        }
    }
    if (isEraser) {
        capLine(b, st, x + 16, y + 10, x + w - 16, y + h - 10, 2.5f, 0xFF303BFF);
        capLine(b, st, x + w - 16, y + 10, x + 16, y + h - 10, 2.5f, 0xFF303BFF);
    }
}

void rebuild(void) {
    memcpy(sc, bg, sizeof(bg));
    glassOval(sc, W, 160, 22, 960, 74, fTint, !paintMode && fTmr > 0);
    if (!paintMode) {
        int adv = comic ? 32 : 24, sy = comic ? 43 : 45;
        for (int i = 0; i < tLen; i++) drawCh(sc, W, 194+i*adv, sy, txt[i], 4, PAL[cIdx], comic);
        if (tLen < 27) drawCh(sc, W, 194+tLen*adv, sy, '_', 4, PAL[cIdx], comic);
        glassOval(sc, W, 1170, 230, 78, 240, 0, 0);
    } else {
        for (int i = 0; i < 9; i++) {
            int sx = 192 + i * 100;
            bool sel = (i < 8) ? (!eraser && pCol == i) : eraser;
            drawSwatch(sc, W, sx, 38, 86, 42, (i < 8) ? PPAL[i] : 0, sel, i == 8);
        }
    }
    glassOval(sc, W, 32, 230, 78, 240, 0, 0);
}

float pLen(const Pt* p, int n) { float d = 0; for (int i = 1; i < n; i++) d += hypotf(p[i].x-p[i-1].x, p[i].y-p[i-1].y); return d; }

void normResample(const Pt* src, int n, Pt* dst) {
    float I = pLen(src, n)/(NP-1), D = 0, x0 = FLT_MAX, x1 = -FLT_MAX, y0 = FLT_MAX, y1 = -FLT_MAX, cx = 0, cy = 0;
    Pt w[MR+NP]; int wc = n > MR ? MR : n; memcpy(w, src, wc*sizeof(Pt)); dst[0] = w[0]; int dc = 1;
    for (int i = 1; i < wc && dc < NP; i++) {
        float d = hypotf(w[i].x-w[i-1].x, w[i].y-w[i-1].y);
        if (D+d >= I && d > 1e-4f) { float t = (I-D)/d; Pt q = {w[i-1].x+t*(w[i].x-w[i-1].x), w[i-1].y+t*(w[i].y-w[i-1].y)}; dst[dc++] = q; w[i-1] = q; i--; D = 0; }
        else D += d;
    }
    while (dc < NP) dst[dc++] = w[wc-1];
    for (int i = 0; i < NP; i++) { x0 = fminf(x0,dst[i].x); x1 = fmaxf(x1,dst[i].x); y0 = fminf(y0,dst[i].y); y1 = fmaxf(y1,dst[i].y); }
    float s = fminf(x1-x0 < 15 ? 1 : 250.0f/(x1-x0), y1-y0 < 15 ? 1 : 250.0f/(y1-y0));
    for (int i = 0; i < NP; i++) { dst[i].x *= s; dst[i].y *= s; cx += dst[i].x; cy += dst[i].y; }
    for (int i = 0; i < NP; i++) { dst[i].x -= cx/NP; dst[i].y -= cy/NP; }
}

void addT(char c, int st, const char* s) {
    Pt nd[32]; int n = 0;
    for (int i = 0; s[i]; ) { if (s[i] >= '0' && s[i] <= '9') { nd[n++] = (Pt){(s[i]-'0')*12.0f, (s[i+1]-'0')*12.0f}; i += 2; } else i++; }
    tmpl[tCnt].c = c; tmpl[tCnt].s = st; normResample(nd, n, tmpl[tCnt++].p);
}

void drawLn(int x0, int y0, int x1, int y1, u32 col, int rad) {
    int dx = abs(x1-x0), sx = x0<x1?1:-1, dy = -abs(y1-y0), sy = y0<y1?1:-1, err = dx+dy, r2 = rad*rad;
    while (1) {
        for (int oy = -rad; oy <= rad; oy++) for (int ox = -rad; ox <= rad; ox++)
            if (ox*ox+oy*oy <= r2 && x0+ox >= 1 && x0+ox < W-1 && y0+oy >= 1 && y0+oy < H-1) cv[(y0+oy)*W+x0+ox] = col;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2*err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int initSens(u32 st, HidSixAxisSensorHandle* h) {
    int cnt = 0; Result rc = 1;
    if (st & HidNpadStyleTag_NpadHandheld) { cnt = 1; rc = hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld); }
    else if (st & HidNpadStyleTag_NpadJoyDual) { cnt = 2; rc = hidGetSixAxisSensorHandles(h, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual); }
    else if (st & HidNpadStyleTag_NpadFullKey) { cnt = 1; rc = hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey); }
    else if (st & HidNpadStyleTag_NpadJoyRight) { cnt = 1; rc = hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight); }
    else if (st & HidNpadStyleTag_NpadJoyLeft) { cnt = 1; rc = hidGetSixAxisSensorHandles(h, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyLeft); }
    if (R_FAILED(rc)) return 0;
    int v = 0; for (int i = 0; i < cnt; i++) if (R_SUCCEEDED(hidStartSixAxisSensor(h[i]))) h[v++] = h[i]; return v;
}

int initVib(u32 st, HidVibrationDeviceHandle* vh) {
    int cnt = 0; Result rc = 1;
    if (st & HidNpadStyleTag_NpadHandheld) { cnt = 2; rc = hidInitializeVibrationDevices(vh, 2, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld); }
    else if (st & HidNpadStyleTag_NpadJoyDual) { cnt = 2; rc = hidInitializeVibrationDevices(vh, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual); }
    else if (st & HidNpadStyleTag_NpadFullKey) { cnt = 2; rc = hidInitializeVibrationDevices(vh, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey); }
    else if (st & HidNpadStyleTag_NpadJoyRight) { cnt = 1; rc = hidInitializeVibrationDevices(vh, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight); }
    else if (st & HidNpadStyleTag_NpadJoyLeft) { cnt = 1; rc = hidInitializeVibrationDevices(vh, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyLeft); }
    return R_SUCCEEDED(rc) ? cnt : 0;
}


int main(int argc, char* argv[]) {
    Framebuffer fb; framebufferCreate(&fb, nwindowGetDefault(), W, H, PIXEL_FORMAT_RGBA_8888, 2); framebufferMakeLinear(&fb);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard); PadState pad; padInitializeDefault(&pad); padUpdate(&pad);
    HidSixAxisSensorHandle h[2] = {0}; u32 lSt = padGetStyleSet(&pad); int vCnt = initSens(lSt, h);
    vibCnt = initVib(lSt, vibH);

    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float w = fminf(1, fmaxf(0, 0.5f*((float)x/W+(float)y/H)+0.14f*sinf(x*0.0035f)*cosf(y*0.0048f)));
        bg[y*W+x] = (0xFF<<24)|((u8)(250+w*5)<<16)|((u8)(232+w*22)<<8)|(u8)(205+w*48);
    }

    const char* TD[] = {
        "A109,40,89","B100,09,49,67,44,04,44,62,40,00","C181,50,11,04,18,59,87","D100,09,58,84,50,00",
        "E181,20,02,34,74,34,06,29,88","G181,40,11,04,18,49,88,85,45","H100,09,04,74,70,79","I140,49",
        "J170,77,59,28,16","K100,09,04,70,04,79","L100,09,79","M109,00,45,80,89","N109,00,89,80",
        "O140,11,04,18,49,88,94,81,40","P109,00,50,72,54,04","R109,00,50,72,54,04,79","S171,40,11,23,75,78,49,18",
        "U100,07,29,69,87,80","V100,49,80","W100,29,43,69,80","Z100,80,09,89"," 104,94","<194,04",
        "F270,00,09,04,64","Q240,11,04,18,49,88,94,81,40,56,99","T200,80,40,49","T240,49,00,80",
        "X200,89,80,09","Y200,44,80,44,49","Y280,44,09,00,44","A209,40,89,25,65"
    };
    for (int i = 0; i < 31; i++) addT(TD[i][0], TD[i][1] - '0', TD[i] + 2);
    rebuild(); dirty = 0;

    float cx = 640, cy = 360, svx = 0, svy = 0, sens = 52; int px = 640, py = 360; bool drw = 0;
    while (appletMainLoop()) {
        padUpdate(&pad);
        updateVib();
        if (!paintMode && fTmr > 0 && --fTmr == 0) dirty = 1;
        if (!paintMode && !drw && wTmr > 0 && --wTmr == 0) {
            char ch = 0;
            if (sCnt > 0 && c1 >= 5 && pLen(s1, c1) >= 40) {
                Pt cb[MR], cd[NP]; int tot = c1 > MR ? MR : c1; memcpy(cb, s1, tot*sizeof(Pt));
                if (sCnt == 2 && c2 >= 3) for (int i = 0; i < c2 && tot < MR; i++) cb[tot++] = s2[i];
                normResample(cb, tot, cd); float best = FLT_MAX;
                for (int i = 0; i < tCnt; i++) if (tmpl[i].s == sCnt) {
                    float d = 0; for (int k = 0; k < NP; k++) d += hypotf(cd[k].x-tmpl[i].p[k].x, cd[k].y-tmpl[i].p[k].y);
                    if (d/NP < best) { best = d/NP; ch = tmpl[i].c; }
                }
                if (1.0f - best/(125.0f*1.4142f) < 0.62f) ch = 0;
            }
            if (ch == '<') {
                if (tLen > 0) txt[--tLen] = 0;
                fTint = 0xFF0095FF; fTmr = 14; dirty = 1; triggerVib(1);
            } else if (ch && tLen < 27) {
                txt[tLen++] = ch; txt[tLen] = 0;
                fTint = 0xFF34C759; fTmr = 14; dirty = 1; triggerVib(1);
            } else if (c1 > 5) {
                fTint = 0xFF2125E5; fTmr = 14; dirty = 1; triggerVib(2);
            }
            memset(cv, 0, sizeof(cv)); c1 = c2 = sCnt = wTmr = 0;
        }

        float tf = comic ? 1.0f : 0.0f;
        fAnim = fabsf(fAnim-tf)>0.005f ? fAnim+(tf-fAnim)*0.22f : tf;
        float mfTarget = paintMode ? 1.0f : 0.0f;
        mAnim = fabsf(mAnim-mfTarget)>0.005f ? mAnim+(mfTarget-mAnim)*0.22f : mfTarget;

        u32 st = padGetStyleSet(&pad);
        if (st != lSt) {
            for (int i = 0; i < vCnt; i++) hidStopSixAxisSensor(h[i]);
            setVib(0, 160); lSt = st; vCnt = initSens(lSt, h); vibCnt = initVib(lSt, vibH);
        }
        u64 kD = padGetButtonsDown(&pad), kH = padGetButtons(&pad), kU = padGetButtonsUp(&pad);
        if (kD & HidNpadButton_Plus) break;
        if (kD & HidNpadButton_Up) sens = fminf(120, sens+8);
        if (kD & HidNpadButton_Down) sens = fmaxf(25, sens-8);
        if (kD & HidNpadButton_Right) {
            if (!paintMode) { cIdx = (cIdx+1)%3; dirty = 1; }
            else { brushR = brushR < 24 ? brushR + 3 : 24; triggerVib(1); }
        }
        if (kD & HidNpadButton_Left) {
            if (!paintMode) { cIdx = (cIdx+2)%3; dirty = 1; }
            else { brushR = brushR > 2 ? brushR - 3 : 2; triggerVib(1); }
        }
        if (kD & (HidNpadButton_L | HidNpadButton_ZL)) {
            paintMode = !paintMode; memset(cv, 0, sizeof(cv)); c1 = c2 = sCnt = wTmr = 0; drw = 0; dirty = 1; triggerVib(1);
        }
        if (kD & HidNpadButton_B) {
            memset(cv,0,sizeof(cv)); c1=c2=sCnt=wTmr=0;
            if (!paintMode) { tLen=0; txt[0]=0; }
            dirty=1; triggerVib(1);
        }
        if (!paintMode && (kD & HidNpadButton_X)) { if (tLen > 0) { txt[--tLen] = 0; dirty = 1; triggerVib(1); } }
        if (kD & HidNpadButton_Y) { cx = 640; cy = 360; svx = svy = 0; }

        float gx=0, gy=0, gz=0;
        if (vCnt > 0) { HidSixAxisSensorState s={0}; if (hidGetSixAxisSensorStates(h[vCnt>1?1:0],&s,1)>0) { gx=s.angular_velocity.x; gy=s.angular_velocity.y; gz=s.angular_velocity.z; } }
        float rvx = -(gz+gy*0.5f), rvy = -gx;
        if (fabsf(rvx)<0.005f) rvx=0; if (fabsf(rvy)<0.005f) rvy=0;
        svx = svx*0.65f + rvx*0.35f; svy = svy*0.65f + rvy*0.35f; cx += svx*sens; cy += svy*sens;
        HidAnalogStickState rs = padGetStickPos(&pad, 1);
        if(abs(rs.x)>3000) cx+=(rs.x/32767.0f)*9; if(abs(rs.y)>3000) cy-=(rs.y/32767.0f)*9;
        cx = fminf(W-15, fmaxf(15, cx)); cy = fminf(H-15, fmaxf(15, cy));

        int ix = (int)cx, iy = (int)cy;
        u64 btn = HidNpadButton_R|HidNpadButton_ZR|HidNpadButton_A;
        if (kD & btn) {
            if (sdCap(cx, cy, 32, 230, 78, 240) <= 6) {
                paintMode = cy >= 350; memset(cv, 0, sizeof(cv)); c1 = c2 = sCnt = wTmr = 0; drw = 0; dirty = 1; triggerVib(1);
            } else if (!paintMode && sdCap(cx, cy, 1170, 230, 78, 240) <= 6) {
                comic = cy >= 350; dirty = 1; drw = 0; triggerVib(1);
            } else if (paintMode && sdCap(cx, cy, 160, 22, 960, 74) <= 6) {
                int idx = (int)((cx - 185) / 100);
                if (idx >= 0 && idx < 8) { pCol = idx; eraser = 0; dirty = 1; triggerVib(1); }
                else if (idx == 8) { eraser = 1; dirty = 1; triggerVib(1); }
                drw = 0;
            } else {
                drw = 1; px = ix; py = iy;
                if (!paintMode) {
                    if(sCnt==0){c1=0; s1[c1++]=(Pt){cx,cy}; sCnt=1;}
                    else if(sCnt==1){c2=0; s2[c2++]=(Pt){cx,cy}; sCnt=2;}
                }
            }
        }
        if ((kH & btn) && drw) {
            if (!paintMode) {
                drawLn(px, py, ix, iy, PAL[cIdx], 5);
                if (ix!=px || iy!=py) { if(sCnt==1 && c1<MR) s1[c1++]=(Pt){cx,cy}; else if(sCnt==2 && c2<MR) s2[c2++]=(Pt){cx,cy}; }
            } else {
                u32 col = eraser ? 0 : PPAL[pCol];
                int rad = eraser ? brushR + 8 : brushR;
                drawLn(px, py, ix, iy, col, rad);
            }
            px = ix; py = iy;
        }
        if ((kU & btn) && !(kH & btn) && drw) {
            drw = 0;
            if (!paintMode) { if(sCnt==1) wTmr = 45; else if(sCnt==2) wTmr = 1; }
        }

        if (dirty) { rebuild(); dirty = 0; }
        u32 stride; u32* fbP = (u32*)framebufferBegin(&fb, &stride); u32 sp = stride/4;
        for (int y = 0; y < H; y++) { memcpy(&fbP[y*sp], &sc[y*W], W*4); for (int x = 0; x < W; x++) if (cv[y*W+x]) fbP[y*sp+x] = cv[y*W+x]; }

        float mm = sinf(mAnim*3.14159f);
        drawPill(fbP, sp, 40+mm*3, 240+118*mAnim-mm*13, 62-mm*6, 102+mm*26);
        drawCh(fbP, sp, 59, 276, 'T', 5, mAnim<0.5f ? 0xFF1C1C1E : 0xFF6B7785, 0);
        drawCh(fbP, sp, 59, 388, 'P', 5, mAnim>=0.5f ? 0xFF1C1C1E : 0xFF6B7785, 0);

        if (!paintMode) {
            float mf = sinf(fAnim*3.14159f);
            drawPill(fbP, sp, 1178+mf*3, 240+118*fAnim-mf*13, 62-mf*6, 102+mf*26);
            drawCh(fbP, sp, 1197, 276, 'A', 5, fAnim<0.5f ? PAL[cIdx] : 0xFF6B7785, 0);
            drawCh(fbP, sp, 1196, 388, 'A', 5, fAnim>=0.5f ? PAL[cIdx] : 0xFF6B7785, 1);
        }

        u32 curCol = paintMode ? (eraser ? 0xFF303BFF : PPAL[pCol]) : PAL[cIdx];
        for (int d = -12; d <= 12; d++) if (abs(d) > 2) { fbP[iy*sp+ix+d] = curCol; fbP[(iy+d)*sp+ix] = curCol; }
        framebufferEnd(&fb);
    }
    setVib(0, 160);
    for (int i = 0; i < vCnt; i++) hidStopSixAxisSensor(h[i]);
    framebufferClose(&fb); return 0;
}
