#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include <float.h>
#include <switch.h>

#define SCREEN_W 1280
#define SCREEN_H 720

#define COL_BLACK   0xFF1C1C1E
#define COL_BLUE    0xFFFF7A00
#define COL_CYAN    0xFFE6B800
#define COL_RED     0xFF303BFF
#define COL_ORANGE  0xFF0095FF
#define COL_GREEN   0xFF59C734
#define COL_PURPLE  0xFFDE52AF
#define COL_PINK    0xFF552DFF

#define MAX_RAW_PTS  1024
#define NUM_POINTS   64
#define SQUARE_SIZE  250.0f
#define MAX_TEXT_LEN 27

typedef struct {
    float x;
    float y;
} Point2D;

typedef struct {
    char ch;
    Point2D pts[NUM_POINTS];
} GestureTemplate;

static u32 bgBuffer[SCREEN_W * SCREEN_H];
static u32 cachedScene[SCREEN_W * SCREEN_H];
static u32 canvas[SCREEN_W * SCREEN_H];
static bool uiDirty = true;

static char recognizedText[MAX_TEXT_LEN + 1] = {0};
static int textLen = 0;

static Point2D rawStroke[MAX_RAW_PTS];
static int rawCount = 0;

static const u32 PALETTE[8] = {
    COL_BLACK, COL_BLUE, COL_CYAN, COL_RED,
    COL_ORANGE, COL_GREEN, COL_PURPLE, COL_PINK
};
static int colorIdx = 0;
static bool useComicSans = true;
static float toggleAnim = 1.0f;

static int flashTimer = 0;
static u32 flashTint = COL_GREEN;

#define TOP_CAP_X 140
#define TOP_CAP_Y 22
#define TOP_CAP_W 960
#define TOP_CAP_H 74

#define SIDE_CAP_X 1170
#define SIDE_CAP_Y 230
#define SIDE_CAP_W 78
#define SIDE_CAP_H 240

static const u8 FONT_REGULAR[28][7] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, // A
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // B
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, // C
    {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}, // D
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, // E
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // F
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, // G
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // H
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, // I
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, // J
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, // K
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // L
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, // M
    {0x11,0x11,0x19,0x15,0x13,0x11,0x11}, // N
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, // O
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // P
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, // Q
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // R
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, // S
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // T
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, // U
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // V
    {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}, // W
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // X
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, // Y
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // Z
    {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}  // '_'
};

static const char* COMIC_STROKES[28] = {
    "", // ' '
    "19,40,89;36,76", // A
    "11,19,51,62,74,55,15;55,76,88,69,19", // B
    "82,71,40,12,15,18,49,78,87", // C
    "11,19,51,75,88,82,59,19", // D
    "81,11,19,79;15,65", // E
    "81,11,19;15,65", // F
    "82,71,40,12,15,18,59,89,85,55", // G
    "11,19;81,89;15,85", // H
    "31,71;51,59;39,79", // I
    "31,81;61,67,49,29,17", // J
    "11,19;81,15,89", // K
    "11,19,89", // L
    "19,11,55,81,89", // M
    "19,11,89,81", // N
    "51,22,15,28,59,88,85,82,51", // O
    "19,11,61,83,65,15", // P
    "51,22,15,28,59,88,85,82,51;67,99", // Q
    "19,11,61,83,65,15;55,89", // R
    "82,61,31,13,35,76,88,69,39,18", // S
    "11,81;51,59", // T
    "11,17,39,69,87,81", // U
    "11,49,81", // V
    "11,39,54,79,81", // W
    "11,89;81,19", // X
    "11,55,81;55,59", // Y
    "11,81,19,89", // Z
    "19,89" // '_'
};


int getGlyphIndex(char c) {
    if (c == ' ') return 0;
    if (c >= 'A' && c <= 'Z') return (c - 'A') + 1;
    if (c == '_') return 27;
    return 0;
}

void drawSmoothCapLine(u32* buf, u32 stride, float x0, float y0, float x1, float y1, float r, u32 color) {
    int minX = (int)floorf((x0 < x1 ? x0 : x1) - r - 1);
    int maxX = (int)ceilf((x0 > x1 ? x0 : x1) + r + 1);
    int minY = (int)floorf((y0 < y1 ? y0 : y1) - r - 1);
    int maxY = (int)ceilf((y0 > y1 ? y0 : y1) + r + 1);
    if (minX < 0) minX = 0;
    if (minY < 0) minY = 0;
    if (maxX >= SCREEN_W) maxX = SCREEN_W - 1;
    if (maxY >= SCREEN_H) maxY = SCREEN_H - 1;

    float vx = x1 - x0, vy = y1 - y0;
    float lenSq = vx * vx + vy * vy;
    float rSq = r * r;

    for (int py = minY; py <= maxY; py++) {
        for (int px = minX; px <= maxX; px++) {
            float wx = (float)px - x0, wy = (float)py - y0;
            float t = (lenSq > 0.0001f) ? ((wx * vx + wy * vy) / lenSq) : 0.0f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            float dx = wx - t * vx;
            float dy = wy - t * vy;
            if (dx * dx + dy * dy <= rSq) {
                buf[py * stride + px] = color;
            }
        }
    }
}

void drawCharStyled(u32* buf, u32 stride, int x, int y, char c, int scale, u32 color, bool comic) {
    int idx = getGlyphIndex(c);
    if (!comic) {
        for (int r = 0; r < 7; r++) {
            u8 line = FONT_REGULAR[idx][r];
            for (int col = 0; col < 5; col++) {
                if (line & (1 << (4 - col))) {
                    for (int sy = 0; sy < scale; sy++) {
                        for (int sx = 0; sx < scale; sx++) {
                            int px = x + col * scale + sx;
                            int py = y + r * scale + sy;
                            if (px >= 0 && px < SCREEN_W && py >= 0 && py < SCREEN_H)
                                buf[py * stride + px] = color;
                        }
                    }
                }
            }
        }
    } else {
        const char* s = COMIC_STROKES[idx];
        if (!s || s[0] == '\0') return;
        float w = 5.6f * (float)scale;
        float h = 7.2f * (float)scale;
        float rad = 0.62f * (float)scale;

        bool hasPrev = false;
        float px = 0.0f, py = 0.0f;
        for (int i = 0; s[i] != '\0'; ) {
            if (s[i] == ';') {
                hasPrev = false;
                i++;
            } else if (s[i] == ',') {
                i++;
            } else if (s[i] >= '1' && s[i] <= '9' && s[i + 1] >= '1' && s[i + 1] <= '9') {
                float gx = (float)(s[i] - '1') / 8.0f;
                float gy = (float)(s[i + 1] - '1') / 8.0f;
                float cx = (float)x + gx * w - (gy - 0.5f) * (0.35f * (float)scale);
                float cy = (float)y + gy * h;
                if (hasPrev) {
                    drawSmoothCapLine(buf, stride, px, py, cx, cy, rad, color);
                } else {
                    drawSmoothCapLine(buf, stride, cx, cy, cx, cy, rad, color);
                }
                px = cx;
                py = cy;
                hasPrev = true;
                i += 2;
            } else {
                i++;
            }
        }
    }
}

void initGradientBackground(void) {
    for (int y = 0; y < SCREEN_H; y++) {
        float ny = (float)y / (float)SCREEN_H;
        for (int x = 0; x < SCREEN_W; x++) {
            float nx = (float)x / (float)SCREEN_W;
            float wave = 0.5f * (nx + ny) + 0.14f * sinf(nx * 4.5f) * cosf(ny * 3.5f);
            if (wave < 0.0f) wave = 0.0f;
            if (wave > 1.0f) wave = 1.0f;

            u8 r = (u8)(205 + wave * 48);
            u8 g = (u8)(232 + wave * 22);
            u8 b = (u8)(250 + wave * 5);
            bgBuffer[y * SCREEN_W + x] = (0xFF << 24) | (b << 16) | (g << 8) | r;
        }
    }
}

float sdCapsule(float px, float py, float x, float y, float w, float h) {
    float r = (w < h ? w : h) * 0.5f;
    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float hx = w * 0.5f - r;
    float hy = h * 0.5f - r;
    float dx = fabsf(px - cx) - hx;
    float dy = fabsf(py - cy) - hy;
    if (dx < 0.0f) dx = 0.0f;
    if (dy < 0.0f) dy = 0.0f;
    return sqrtf(dx * dx + dy * dy) - r;
}

u32 blendRGBA(u32 base, u8 tr, u8 tg, u8 tb, float alpha) {
    u8 br = base & 0xFF;
    u8 bg = (base >> 8) & 0xFF;
    u8 bb = (base >> 16) & 0xFF;
    u8 r = (u8)(br * (1.0f - alpha) + tr * alpha);
    u8 g = (u8)(bg * (1.0f - alpha) + tg * alpha);
    u8 b = (u8)(bb * (1.0f - alpha) + tb * alpha);
    return (0xFF << 24) | (b << 16) | (g << 8) | r;
}



void drawLiquidGlassOval(u32* buf, u32 stride, int x, int y, int w, int h, u32 tintColor, bool hasTint) {
    int pad = 10;
    int x0 = x - pad, y0 = y - pad;
    int x1 = x + w + pad, y1 = y + h + pad;
    if (x0 < 12) x0 = 12;
    if (y0 < 12) y0 = 12;
    if (x1 > SCREEN_W - 12) x1 = SCREEN_W - 12;
    if (y1 > SCREEN_H - 12) y1 = SCREEN_H - 12;

    u8 tintR = tintColor & 0xFF;
    u8 tintG = (tintColor >> 8) & 0xFF;
    u8 tintB = (tintColor >> 16) & 0xFF;

    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;

    for (int py = y0; py < y1; py++) {
        float relY = (float)(py - y) / (float)h;
        for (int px = x0; px < x1; px++) {
            float d = sdCapsule((float)px, (float)py, (float)x, (float)y, (float)w, (float)h);

            if (d <= 0.0f) {
                float lensFactor = (d > -14.0f) ? (1.0f - (-d / 14.0f)) : 0.0f;
                int rx = px + (int)((cx - px) * 0.12f * lensFactor);
                int ry = py + (int)((cy - py) * 0.18f * lensFactor);
                if (rx < 8) rx = 8;
                if (rx > SCREEN_W - 9) rx = SCREEN_W - 9;
                if (ry < 8) ry = 8;
                if (ry > SCREEN_H - 9) ry = SCREEN_H - 9;

                u32 pts[5] = {
                    buf[ry * stride + rx],
                    buf[(ry - 6) * stride + (rx - 6)],
                    buf[(ry + 6) * stride + (rx + 6)],
                    buf[(ry - 6) * stride + (rx + 6)],
                    buf[(ry + 6) * stride + (rx - 6)]
                };
                u32 sr = 0, sg = 0, sb = 0;
                for (int k = 0; k < 5; k++) {
                    sr += pts[k] & 0xFF;
                    sg += (pts[k] >> 8) & 0xFF;
                    sb += (pts[k] >> 16) & 0xFF;
                }
                u32 blurred = (0xFF << 24) | ((sb / 5) << 16) | ((sg / 5) << 8) | (sr / 5);

                u32 out = blendRGBA(blurred, 185, 215, 245, 0.34f);

                if (relY < 0.45f) {
                    float topGloss = (0.45f - relY) * 0.75f;
                    out = blendRGBA(out, 255, 255, 255, topGloss);
                }
                if (d > -7.0f && d <= -2.0f) {
                    float depth = (1.0f - fabsf(d + 4.5f) / 2.5f) * 0.28f;
                    out = blendRGBA(out, 90, 140, 195, depth);
                }
                if (d > -2.2f) {
                    float rim = (relY < 0.6f) ? 0.95f : 0.65f;
                    out = blendRGBA(out, 255, 255, 255, rim);
                }
                if (hasTint) {
                    out = blendRGBA(out, tintR, tintG, tintB, 0.28f);
                }
                buf[py * stride + px] = out;
            } else if (d < 8.0f) {
                float sh = (1.0f - d / 8.0f);
                sh = sh * sh * 0.22f;
                buf[py * stride + px] = blendRGBA(buf[py * stride + px], 50, 95, 145, sh);
            }
        }
    }
}

void rebuildCachedScene(void) {
    memcpy(cachedScene, bgBuffer, sizeof(bgBuffer));

    drawLiquidGlassOval(cachedScene, SCREEN_W, TOP_CAP_X, TOP_CAP_Y, TOP_CAP_W, TOP_CAP_H, flashTint, (flashTimer > 0));

    int startX = TOP_CAP_X + 34;
    int startY = useComicSans ? (TOP_CAP_Y + 21) : (TOP_CAP_Y + 23);
    int scale  = 4;
    int adv    = useComicSans ? (8 * scale) : (6 * scale);

    for (int i = 0; i < textLen; i++) {
        drawCharStyled(cachedScene, SCREEN_W, startX + i * adv, startY, recognizedText[i], scale, PALETTE[colorIdx], useComicSans);
    }
    if (textLen < MAX_TEXT_LEN) {
        drawCharStyled(cachedScene, SCREEN_W, startX + textLen * adv, startY, '_', scale, PALETTE[colorIdx], useComicSans);
    }

    drawLiquidGlassOval(cachedScene, SCREEN_W, SIDE_CAP_X, SIDE_CAP_Y, SIDE_CAP_W, SIDE_CAP_H, 0, false);
}

void drawAnimatedToggle(u32* buf, u32 stride) {
    float motion = sinf(toggleAnim * 3.1415926f);
    float stretchH = motion * 26.0f;
    float squeezeW = motion * 6.0f;

    float basePillH = 102.0f;
    float pillH = basePillH + stretchH;
    float pillW = (float)(SIDE_CAP_W - 16) - squeezeW;
    float pillX = (float)(SIDE_CAP_X + 8) + squeezeW * 0.5f;

    float topY = (float)(SIDE_CAP_Y + 10);
    float botY = (float)(SIDE_CAP_Y + SIDE_CAP_H - basePillH - 10);
    float pillY = topY + (botY - topY) * toggleAnim - stretchH * 0.5f;

    int x0 = (int)pillX - 2, x1 = (int)(pillX + pillW) + 2;
    int y0 = (int)pillY - 2, y1 = (int)(pillY + pillH) + 2;

    for (int py = y0; py <= y1; py++) {
        for (int px = x0; px <= x1; px++) {
            float d = sdCapsule((float)px, (float)py, pillX, pillY, pillW, pillH);
            if (d <= 0.0f) {
                u32 c = blendRGBA(buf[py * stride + px], 255, 255, 255, 0.78f);
                if (d > -2.2f) c = blendRGBA(c, 255, 255, 255, 0.96f);
                buf[py * stride + px] = c;
            }
        }
    }

    u32 colReg = (toggleAnim < 0.5f) ? PALETTE[colorIdx] : 0xFF6B7785;
    drawCharStyled(buf, stride, SIDE_CAP_X + 27, SIDE_CAP_Y + 46, 'A', 5, colReg, false);

    u32 colCom = (toggleAnim >= 0.5f) ? PALETTE[colorIdx] : 0xFF6B7785;
    drawCharStyled(buf, stride, SIDE_CAP_X + 26, SIDE_CAP_Y + 158, 'A', 5, colCom, true);
}


float dist2D(Point2D a, Point2D b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return sqrtf(dx * dx + dy * dy);
}

float pathLength(const Point2D* pts, int n) {
    float d = 0.0f;
    for (int i = 1; i < n; i++) d += dist2D(pts[i - 1], pts[i]);
    return d;
}

void resamplePoints(const Point2D* src, int srcCount, Point2D* dst) {
    float I = pathLength(src, srcCount) / (float)(NUM_POINTS - 1);
    float D = 0.0f;
    Point2D work[MAX_RAW_PTS + NUM_POINTS];
    int workCount = (srcCount > MAX_RAW_PTS) ? MAX_RAW_PTS : srcCount;
    for (int i = 0; i < workCount; i++) work[i] = src[i];

    dst[0] = work[0];
    int dstCount = 1;

    for (int i = 1; i < workCount && dstCount < NUM_POINTS; i++) {
        float d = dist2D(work[i - 1], work[i]);
        if ((D + d) >= I && d > 0.0001f) {
            float t = (I - D) / d;
            Point2D q = {
                work[i - 1].x + t * (work[i].x - work[i - 1].x),
                work[i - 1].y + t * (work[i].y - work[i - 1].y)
            };
            dst[dstCount++] = q;
            work[i - 1] = q;
            i--;
            D = 0.0f;
        } else {
            D += d;
        }
    }
    while (dstCount < NUM_POINTS) dst[dstCount++] = work[workCount - 1];
}

void normalizeGesture(Point2D* pts) {
    float minX = FLT_MAX, maxX = -FLT_MAX, minY = FLT_MAX, maxY = -FLT_MAX;
    for (int i = 0; i < NUM_POINTS; i++) {
        if (pts[i].x < minX) minX = pts[i].x;
        if (pts[i].x > maxX) maxX = pts[i].x;
        if (pts[i].y < minY) minY = pts[i].y;
        if (pts[i].y > maxY) maxY = pts[i].y;
    }
    float w = maxX - minX, h = maxY - minY;
    float scaleX = (w < 15.0f) ? 1.0f : (SQUARE_SIZE / w);
    float scaleY = (h < 15.0f) ? 1.0f : (SQUARE_SIZE / h);
    float scale = (scaleX < scaleY) ? scaleX : scaleY;

    float cx = 0.0f, cy = 0.0f;
    for (int i = 0; i < NUM_POINTS; i++) {
        pts[i].x *= scale;
        pts[i].y *= scale;
        cx += pts[i].x;
        cy += pts[i].y;
    }
    cx /= NUM_POINTS;
    cy /= NUM_POINTS;
    for (int i = 0; i < NUM_POINTS; i++) {
        pts[i].x -= cx;
        pts[i].y -= cy;
    }
}

float pathDistance(const Point2D* a, const Point2D* b) {
    float d = 0.0f;
    for (int i = 0; i < NUM_POINTS; i++) d += dist2D(a[i], b[i]);
    return d / (float)NUM_POINTS;
}

void buildTemplateFromNodes(GestureTemplate* tmpl, char ch, const float* coords, int numNodes) {
    tmpl->ch = ch;
    Point2D nodes[32];
    for (int i = 0; i < numNodes; i++) {
        nodes[i].x = coords[i * 2];
        nodes[i].y = coords[i * 2 + 1];
    }
    resamplePoints(nodes, numNodes, tmpl->pts);
    normalizeGesture(tmpl->pts);
}

#define MAX_TEMPLATES 32
static GestureTemplate templates[MAX_TEMPLATES];
static int templateCount = 0;

void addTemplate(char ch, const float* coords, int numNodes) {
    if (templateCount < MAX_TEMPLATES) {
        buildTemplateFromNodes(&templates[templateCount++], ch, coords, numNodes);
    }
}

void initTemplates(void) {
    templateCount = 0;
    const float tA[] = {0,100, 50,0, 100,100}; addTemplate('A', tA, 3);
    const float tB[] = {0,0, 0,100, 50,100, 70,85, 50,50, 0,50, 50,50, 70,25, 50,0, 0,0}; addTemplate('B', tB, 10);
    const float tC[] = {100,20, 60,0, 20,10, 0,50, 20,90, 60,100, 100,80}; addTemplate('C', tC, 7);
    const float tD[] = {0,0, 0,100, 60,95, 95,50, 60,5, 0,0}; addTemplate('D', tD, 6);
    const float tE[] = {90,10, 30,0, 10,25, 40,50, 80,50, 40,50, 10,75, 30,100, 90,90}; addTemplate('E', tE, 9);
    const float tG[] = {90,20, 50,0, 10,20, 0,50, 10,85, 50,100, 95,85, 95,55, 55,55}; addTemplate('G', tG, 9);
    const float tH[] = {0,0, 0,100, 0,50, 80,50, 80,0, 80,100}; addTemplate('H', tH, 6);
    const float tI[] = {50,0, 50,100}; addTemplate('I', tI, 2);
    const float tJ[] = {80,0, 80,80, 55,100, 25,95, 10,75}; addTemplate('J', tJ, 5);
    const float tK[] = {0,0, 0,100, 0,50, 80,0, 0,50, 80,100}; addTemplate('K', tK, 6);
    const float tL[] = {0,0, 0,100, 80,100}; addTemplate('L', tL, 3);
    const float tM[] = {0,100, 0,0, 50,60, 100,0, 100,100}; addTemplate('M', tM, 5);
    const float tN[] = {0,100, 0,0, 90,100, 90,0}; addTemplate('N', tN, 4);
    const float tO[] = {50,0, 10,20, 0,50, 10,80, 50,100, 90,80, 100,50, 90,20, 50,0}; addTemplate('O', tO, 9);
    const float tP[] = {0,100, 0,0, 60,0, 85,25, 60,50, 0,50}; addTemplate('P', tP, 6);
    const float tR[] = {0,100, 0,0, 60,0, 85,25, 60,50, 0,50, 85,100}; addTemplate('R', tR, 7);
    const float tS[] = {85,15, 50,0, 15,15, 20,40, 80,60, 85,85, 50,100, 15,85}; addTemplate('S', tS, 8);
    const float tU[] = {0,0, 0,80, 25,100, 65,100, 90,80, 90,0}; addTemplate('U', tU, 6);
    const float tV[] = {0,0, 50,100, 100,0}; addTemplate('V', tV, 3);
    const float tW[] = {0,0, 25,100, 50,40, 75,100, 100,0}; addTemplate('W', tW, 5);
    const float tZ[] = {0,0, 100,0, 0,100, 100,100}; addTemplate('Z', tZ, 4);
    const float tSpace[] = {0,50, 120,50}; addTemplate(' ', tSpace, 2);
    const float tBack[]  = {120,50, 0,50}; addTemplate('<', tBack, 2);
}

char recognizeStroke(const Point2D* raw, int count) {
    if (count < 5 || pathLength(raw, count) < 40.0f) return 0;

    Point2D candidate[NUM_POINTS];
    resamplePoints(raw, count, candidate);
    normalizeGesture(candidate);

    float bestDist = FLT_MAX;
    char bestChar = 0;

    for (int i = 0; i < templateCount; i++) {
        float d = pathDistance(candidate, templates[i].pts);
        if (d < bestDist) {
            bestDist = d;
            bestChar = templates[i].ch;
        }
    }

    float halfDiag = 0.5f * sqrtf(SQUARE_SIZE * SQUARE_SIZE + SQUARE_SIZE * SQUARE_SIZE);
    float score = 1.0f - (bestDist / halfDiag);
    return (score >= 0.65f) ? bestChar : 0;
}


void clearCanvas(void) {
    memset(canvas, 0, sizeof(canvas));
}

void drawBrush(int cx, int cy, int radius, u32 color) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx * dx + dy * dy <= radius * radius) {
                int px = cx + dx;
                int py = cy + dy;
                if (px >= 1 && px < SCREEN_W - 1 && py >= 1 && py < SCREEN_H - 1) {
                    canvas[py * SCREEN_W + px] = color;
                }
            }
        }
    }
}

void drawLine(int x0, int y0, int x1, int y1, int radius, u32 color) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;

    while (true) {
        drawBrush(x0, y0, radius, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int setupSensors(u32 styleSet, HidSixAxisSensorHandle* handles) {
    int expectedCount = 0;
    Result rc = MAKERESULT(Module_Libnx, LibnxError_NotFound);

    if (styleSet & HidNpadStyleTag_NpadHandheld) {
        expectedCount = 1;
        rc = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
    } else if (styleSet & HidNpadStyleTag_NpadJoyDual) {
        expectedCount = 2;
        rc = hidGetSixAxisSensorHandles(handles, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
    } else if (styleSet & HidNpadStyleTag_NpadFullKey) {
        expectedCount = 1;
        rc = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);
    } else if (styleSet & HidNpadStyleTag_NpadJoyRight) {
        expectedCount = 1;
        rc = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyRight);
    } else if (styleSet & HidNpadStyleTag_NpadJoyLeft) {
        expectedCount = 1;
        rc = hidGetSixAxisSensorHandles(handles, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyLeft);
    }

    if (R_FAILED(rc)) return 0;

    int validCount = 0;
    for (int i = 0; i < expectedCount; i++) {
        if (R_SUCCEEDED(hidStartSixAxisSensor(handles[i]))) {
            handles[validCount++] = handles[i];
        }
    }
    return validCount;
}

int main(int argc, char* argv[]) {
    NWindow* win = nwindowGetDefault();
    Framebuffer fb;
    framebufferCreate(&fb, win, SCREEN_W, SCREEN_H, PIXEL_FORMAT_RGBA_8888, 2);
    framebufferMakeLinear(&fb);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    padUpdate(&pad);

    HidSixAxisSensorHandle handles[2] = {0};
    u32 lastStyle = padGetStyleSet(&pad);
    int validCount = setupSensors(lastStyle, handles);

    initGradientBackground();
    initTemplates();
    clearCanvas();
    rebuildCachedScene();
    uiDirty = false;

    float curX = SCREEN_W / 2.0f;
    float curY = SCREEN_H / 2.0f;
    float smoothVx = 0.0f, smoothVy = 0.0f;
    float gyroSens = 52.0f;
    int prevDrawX = (int)curX;
    int prevDrawY = (int)curY;
    bool isDrawingStroke = false;

    while (appletMainLoop()) {
        padUpdate(&pad);

        if (flashTimer > 0) {
            flashTimer--;
            if (flashTimer == 0) uiDirty = true;
        }

        float targetAnim = useComicSans ? 1.0f : 0.0f;
        if (fabsf(toggleAnim - targetAnim) > 0.005f) {
            toggleAnim += (targetAnim - toggleAnim) * 0.22f;
        } else {
            toggleAnim = targetAnim;
        }

        u32 curStyle = padGetStyleSet(&pad);
        if (curStyle != lastStyle) {
            for (int i = 0; i < validCount; i++) hidStopSixAxisSensor(handles[i]);
            lastStyle = curStyle;
            validCount = setupSensors(lastStyle, handles);
        }

        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);
        u64 kUp   = padGetButtonsUp(&pad);

        if (kDown & HidNpadButton_Plus) break;

        if (kDown & HidNpadButton_Up) {
            gyroSens += 8.0f;
            if (gyroSens > 120.0f) gyroSens = 120.0f;
        }
        if (kDown & HidNpadButton_Down) {
            gyroSens -= 8.0f;
            if (gyroSens < 25.0f) gyroSens = 25.0f;
        }
        if (kDown & HidNpadButton_Right) {
            colorIdx = (colorIdx + 1) % 8;
            uiDirty = true;
        }
        if (kDown & HidNpadButton_Left) {
            colorIdx = (colorIdx + 7) % 8;
            uiDirty = true;
        }

        if (kDown & HidNpadButton_B) {
            clearCanvas();
            textLen = 0;
            recognizedText[0] = '\0';
            uiDirty = true;
        }
        if (kDown & HidNpadButton_X) {
            if (textLen > 0) {
                recognizedText[--textLen] = '\0';
                uiDirty = true;
            }
        }
        if (kDown & HidNpadButton_Y) {
            curX = SCREEN_W / 2.0f;
            curY = SCREEN_H / 2.0f;
            smoothVx = 0.0f;
            smoothVy = 0.0f;
        }

        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
        if (validCount > 0) {
            HidSixAxisSensorState st = {0};
            int idx = (validCount > 1) ? 1 : 0;
            if (hidGetSixAxisSensorStates(handles[idx], &st, 1) > 0) {
                gx = st.angular_velocity.x;
                gy = st.angular_velocity.y;
                gz = st.angular_velocity.z;
            }
        }

        float rawVx = -(gz + gy * 0.5f);
        float rawVy = -gx;

        if (fabsf(rawVx) < 0.005f) rawVx = 0.0f;
        if (fabsf(rawVy) < 0.005f) rawVy = 0.0f;

        smoothVx = smoothVx * 0.65f + rawVx * 0.35f;
        smoothVy = smoothVy * 0.65f + rawVy * 0.35f;

        curX += smoothVx * gyroSens;
        curY += smoothVy * gyroSens;

        HidAnalogStickState rStick = padGetStickPos(&pad, 1);
        if (abs(rStick.x) > 3000) curX += (rStick.x / 32767.0f) * 9.0f;
        if (abs(rStick.y) > 3000) curY -= (rStick.y / 32767.0f) * 9.0f;

        if (curX < 15.0f) curX = 15.0f;
        if (curX > (float)(SCREEN_W - 15)) curX = (float)(SCREEN_W - 15);
        if (curY < 15.0f) curY = 15.0f;
        if (curY > (float)(SCREEN_H - 15)) curY = (float)(SCREEN_H - 15);

        int ix = (int)curX;
        int iy = (int)curY;

        u64 drawBtn = HidNpadButton_R | HidNpadButton_ZR | HidNpadButton_A;
        if (kDown & drawBtn) {
            if (sdCapsule(curX, curY, (float)SIDE_CAP_X, (float)SIDE_CAP_Y, (float)SIDE_CAP_W, (float)SIDE_CAP_H) <= 6.0f) {
                if (curY < SIDE_CAP_Y + SIDE_CAP_H * 0.5f) {
                    useComicSans = false;
                } else {
                    useComicSans = true;
                }
                uiDirty = true;
                isDrawingStroke = false;
            } else {
                isDrawingStroke = true;
                prevDrawX = ix;
                prevDrawY = iy;
                rawCount = 0;
                rawStroke[rawCount++] = (Point2D){curX, curY};
            }
        }

        if ((kHeld & drawBtn) && isDrawingStroke) {
            drawLine(prevDrawX, prevDrawY, ix, iy, 5, PALETTE[colorIdx]);
            if (rawCount < MAX_RAW_PTS && (ix != prevDrawX || iy != prevDrawY)) {
                rawStroke[rawCount++] = (Point2D){curX, curY};
            }
            prevDrawX = ix;
            prevDrawY = iy;
        }

        if ((kUp & drawBtn) && !(kHeld & drawBtn) && isDrawingStroke) {
            char ch = recognizeStroke(rawStroke, rawCount);
            if (ch == '<') {
                if (textLen > 0) recognizedText[--textLen] = '\0';
                flashTint = COL_ORANGE;
                flashTimer = 14;
                uiDirty = true;
            } else if (ch != 0 && textLen < MAX_TEXT_LEN) {
                recognizedText[textLen++] = ch;
                recognizedText[textLen] = '\0';
                flashTint = COL_GREEN;
                flashTimer = 14;
                uiDirty = true;
            } else if (rawCount > 5) {
                flashTint = COL_RED;
                flashTimer = 14;
                uiDirty = true;
            }
            clearCanvas();
            rawCount = 0;
            isDrawingStroke = false;
        }

        if (uiDirty) {
            rebuildCachedScene();
            uiDirty = false;
        }

        u32 stride;
        u32* framebuf = (u32*)framebufferBegin(&fb, &stride);
        u32 stridePixels = stride / sizeof(u32);

        for (int y = 0; y < SCREEN_H; y++) {
            u32* dstRow = &framebuf[y * stridePixels];
            const u32* scRow = &cachedScene[y * SCREEN_W];
            const u32* cvRow = &canvas[y * SCREEN_W];
            memcpy(dstRow, scRow, SCREEN_W * sizeof(u32));
            for (int x = 0; x < SCREEN_W; x++) {
                if (cvRow[x] != 0) dstRow[x] = cvRow[x];
            }
        }

        drawAnimatedToggle(framebuf, stridePixels);

        u32 curCol = PALETTE[colorIdx];
        for (int d = -12; d <= 12; d++) {
            if (abs(d) > 2) {
                framebuf[iy * stridePixels + (ix + d)] = curCol;
                framebuf[(iy + d) * stridePixels + ix] = curCol;
            }
        }

        framebufferEnd(&fb);
    }

    for (int i = 0; i < validCount; i++) hidStopSixAxisSensor(handles[i]);
    framebufferClose(&fb);
    return 0;
}
