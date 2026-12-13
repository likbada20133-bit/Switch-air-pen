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

static u32 bg[W*H], sc[W*H], cv[W*H], un[W*H];
static bool canU = 0, dirty = 1, paint = 0, comic = 1;
static char txt[32] = {0};
static int tLen = 0, c1 = 0, c2 = 0, sCnt = 0, wTmr = 0, cIdx = 0, fTmr = 0, tCnt = 0;
static Pt s1[MR], s2[MR];
static const u32 PAL[9] = {0xFF1C1C1E,0xFF2125E5,0xFF0095FF,0xFF00D6FF,0xFF34C759,0xFFFF7A00,0xFFAF52DE,0xFF374E6F,0xFF9E9EFF};
static float mAnim = 0, fAnim = 1, cAnim = 0;
static u32 fTint = 0xFF34C759;
static Tmpl tmpl[40];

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

void rebuild(void) {
    memcpy(sc, bg, sizeof(bg));
    glassOval(sc, W, 160, 22, 960, 74, fTint, !paint && fTmr > 0);
    if (!paint) {
        int adv = comic ? 32 : 24, sy = comic ? 43 : 45;
        for (int i = 0; i < tLen; i++) drawCh(sc, W, 194+i*adv, sy, txt[i], 4, PAL[cIdx], comic);
        if (tLen < 27) drawCh(sc, W, 194+tLen*adv, sy, '_', 4, PAL[cIdx], comic);
    }
    glassOval(sc, W, 32, 230, 78, 240, 0, 0); glassOval(sc, W, 1170, 230, 78, 240, 0, 0);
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

void drawLn(int x0, int y0, int x1, int y1, u32 col, int r) {
    int dx = abs(x1-x0), sx = x0<x1?1:-1, dy = -abs(y1-y0), sy = y0<y1?1:-1, err = dx+dy;
    while (1) {
        for (int oy = -r; oy <= r; oy++) for (int ox = -r; ox <= r; ox++)
            if (ox*ox+oy*oy <= r*r && x0+ox >= 1 && x0+ox < W-1 && y0+oy >= 1 && y0+oy < H-1) cv[(y0+oy)*W+x0+ox] = col;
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


int main(int argc, char* argv[]) {
    Framebuffer fb; framebufferCreate(&fb, nwindowGetDefault(), W, H, PIXEL_FORMAT_RGBA_8888, 2); framebufferMakeLinear(&fb);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard); PadState pad; padInitializeDefault(&pad); padUpdate(&pad);
    HidSixAxisSensorHandle h[2] = {0}; u32 lSt = padGetStyleSet(&pad); int vCnt = initSens(lSt, h);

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
        if (fTmr > 0 && --fTmr == 0) dirty = 1;
        if (!paint && !drw && wTmr > 0 && --wTmr == 0) {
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
            if (ch == '<') { if (tLen > 0) txt[--tLen] = 0; fTint = 0xFF0095FF; fTmr = 14; dirty = 1; }
            else if (ch && tLen < 27) { txt[tLen++] = ch; txt[tLen] = 0; fTint = 0xFF34C759; fTmr = 14; dirty = 1; }
            else if (c1 > 5) { fTint = 0xFF2125E5; fTmr = 14; dirty = 1; }
            memset(cv, 0, sizeof(cv)); canU = 0; c1 = c2 = sCnt = wTmr = 0;
        }

        float tm = paint?1:0, tf = comic?1:0, tc = (float)cIdx;
        mAnim = fabsf(mAnim-tm)>0.005f ? mAnim+(tm-mAnim)*0.22f : tm;
        fAnim = fabsf(fAnim-tf)>0.005f ? fAnim+(tf-fAnim)*0.22f : tf;
        cAnim = fabsf(cAnim-tc)>0.005f ? cAnim+(tc-cAnim)*0.25f : tc;

        u32 st = padGetStyleSet(&pad);
        if (st != lSt) { for (int i = 0; i < vCnt; i++) hidStopSixAxisSensor(h[i]); lSt = st; vCnt = initSens(lSt, h); }
        u64 kD = padGetButtonsDown(&pad), kH = padGetButtons(&pad), kU = padGetButtonsUp(&pad);
        if (kD & HidNpadButton_Plus) break;
        if (kD & HidNpadButton_Up) sens = fminf(120, sens+8);
        if (kD & HidNpadButton_Down) sens = fmaxf(25, sens-8);
        int mc = paint ? 9 : 8;
        if (kD & HidNpadButton_Right) { cIdx = (cIdx+1)%mc; dirty = 1; }
        if (kD & HidNpadButton_Left) { cIdx = (cIdx+mc-1)%mc; dirty = 1; }
        if (kD & HidNpadButton_B) { memset(cv,0,sizeof(cv)); canU=0; c1=c2=sCnt=wTmr=0; if(!paint){tLen=0; txt[0]=0;} dirty=1; }
        if (kD & HidNpadButton_X) { if(paint && canU){memcpy(cv,un,sizeof(cv)); canU=0;} else if(!paint && tLen>0){txt[--tLen]=0; dirty=1;} }
        if (kD & HidNpadButton_Y) { cx = 640; cy = 360; svx = svy = 0; }

        float gx=0, gy=0, gz=0, ax=0, ay=0, az=0;
        if (vCnt > 0) {
            HidSixAxisSensorState s={0};
            if (hidGetSixAxisSensorStates(h[vCnt>1?1:0],&s,1)>0) {
                gx=s.angular_velocity.x; gy=s.angular_velocity.y; gz=s.angular_velocity.z;
                ax=s.acceleration.x; ay=s.acceleration.y; az=s.acceleration.z;
            }
        }
        bool stk = (kH & HidNpadButton_StickR) != 0;
        bool desk = stk || (fabsf(az)>0.72f && fabsf(ax)<0.45f && fabsf(ay)<0.45f);
        float rvx = desk ? -gx*1.15f : -(gz+gy*0.5f), rvy = desk ? -gz*1.15f : -gx;
        if (fabsf(rvx)<0.005f) rvx=0; if (fabsf(rvy)<0.005f) rvy=0;
        svx = svx*0.65f + rvx*0.35f; svy = svy*0.65f + rvy*0.35f; cx += svx*sens; cy += svy*sens;
        if (!stk) {
            HidAnalogStickState rs = padGetStickPos(&pad, 1);
            if(abs(rs.x)>3000) cx+=(rs.x/32767.0f)*9;
            if(abs(rs.y)>3000) cy-=(rs.y/32767.0f)*9;
        }
        cx = fminf(W-15, fmaxf(15, cx)); cy = fminf(H-15, fmaxf(15, cy));

        int ix = (int)cx, iy = (int)cy;
        u64 btn = HidNpadButton_R|HidNpadButton_ZR|HidNpadButton_A|HidNpadButton_StickR|HidNpadButton_AnySL|HidNpadButton_AnySR;
        if (kD & btn) {
            if (sdCap(cx, cy, 32, 230, 78, 240) <= 6) {
                bool np = cy >= 350;
                if (np != paint) { paint=np; if(!paint && cIdx==8) cIdx=0; memset(cv,0,sizeof(cv)); canU=0; c1=c2=sCnt=wTmr=0; dirty=1; }
                drw=0;
            } else if (sdCap(cx, cy, 1170, 230, 78, 240) <= 6) { comic = cy >= 350; dirty = 1; drw = 0; }
            else if (paint && sdCap(cx, cy, 160, 22, 960, 74) <= 6) { cIdx = (int)fminf(8, fmaxf(0, (cx-190)/100.0f)); drw = 0; }
            else {
                if (paint) { memcpy(un, cv, sizeof(cv)); canU = 1; }
                drw = 1; px = ix; py = iy;
                if (!paint) {
                    if(sCnt==0){c1=0; s1[c1++]=(Pt){cx,cy}; sCnt=1;}
                    else if(sCnt==1){c2=0; s2[c2++]=(Pt){cx,cy}; sCnt=2;}
                }
            }
        }
        if ((kH & btn) && drw) {
            bool er = paint && cIdx == 8; drawLn(px, py, ix, iy, er?0:PAL[cIdx], er?16:5);
            if (!paint && (ix!=px || iy!=py)) { if(sCnt==1 && c1<MR) s1[c1++]=(Pt){cx,cy}; else if(sCnt==2 && c2<MR) s2[c2++]=(Pt){cx,cy}; }
            px = ix; py = iy;
        }
        if ((kU & btn) && !(kH & btn) && drw) { drw = 0; if (!paint) { if(sCnt==1) wTmr = 45; else if(sCnt==2) wTmr = 1; } }

        if (dirty) { rebuild(); dirty = 0; }
        u32 stride; u32* fbP = (u32*)framebufferBegin(&fb, &stride); u32 sp = stride/4;
        for (int y = 0; y < H; y++) { memcpy(&fbP[y*sp], &sc[y*W], W*4); for (int x = 0; x < W; x++) if (cv[y*W+x]) fbP[y*sp+x] = cv[y*W+x]; }

        if (paint) {
            float vel = fminf(1, fabsf(cIdx - cAnim)), pw = 76 + vel*24, ph = 56 - vel*5;
            drawPill(fbP, sp, 190 + (cAnim+0.5f)*100 - pw*0.5f, 22 + (74-ph)*0.5f, pw, ph);
            for (int i = 0; i < 9; i++) {
                int x = (int)(190 + (i+0.5f)*100);
                if (i < 8) { capLine(fbP, sp, x, 59, x, 59, 17, 0xFFFFFFFF); capLine(fbP, sp, x, 59, x, 59, 14.5f, PAL[i]); }
                else { capLine(fbP, sp, x-8, 65, x+8, 53, 10, 0xFF7B85FF); capLine(fbP, sp, x-8, 65, x, 59, 9, 0xFFF5F5FF); }
            }
        }

        float mm = sinf(mAnim*3.14159f), mf = sinf(fAnim*3.14159f);
        drawPill(fbP, sp, 40+mm*3, 240+118*mAnim-mm*13, 62-mm*6, 102+mm*26);
        drawPill(fbP, sp, 1178+mf*3, 240+118*fAnim-mf*13, 62-mf*6, 102+mf*26);

        u32 ac = PAL[cIdx==8?0:cIdx];
        drawCh(fbP, sp, 59, 276, 'T', 5, mAnim<0.5f ? ac : 0xFF6B7785, 0);
        capLine(fbP, sp, 61, 418, 80, 399, 3.6f, mAnim>=0.5f ? ac : 0xFF6B7785);
        capLine(fbP, sp, 58, 421, 62, 417, 2.2f, mAnim>=0.5f ? ac : 0xFF6B7785);
        drawCh(fbP, sp, 1197, 276, 'A', 5, fAnim<0.5f ? ac : 0xFF6B7785, 0);
        drawCh(fbP, sp, 1196, 388, 'A', 5, fAnim>=0.5f ? ac : 0xFF6B7785, 1);

        for (int d = -12; d <= 12; d++) if (abs(d) > 2) { fbP[iy*sp+ix+d] = PAL[cIdx]; fbP[(iy+d)*sp+ix] = PAL[cIdx]; }
        framebufferEnd(&fb);
    }
    for (int i = 0; i < vCnt; i++) hidStopSixAxisSensor(h[i]);
    framebufferClose(&fb); return 0;
}
