// Cọ vẽ (theo khoảng cách tới đoạn thẳng, có khử răng cưa) và sticker.
#include "app.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static u8 smask[PW * PH];                    // độ phủ của nét đang vẽ (lấy max nên không bị chồng đậm)
static struct
{
    int brush, R;                            // R: bán kính ngoài (điểm ảnh)
    u32 col; u8 prof[257];
    float px, py, mx, my; bool moved;        // điểm trước & trung điểm trước để làm trơn
    float hue; Rect all, tick;
} st;
static u32 rng = 0x1234567;
static inline u32 rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

static u32 hueColor(float h)
{
    int k = (int)h % 768, s = k & 255;
    int r = k < 256 ? 255 - s : k < 512 ? 0 : s, g = k < 256 ? s : k < 512 ? 255 - s : 0, b = k < 256 ? 0 : k < 512 ? s : 255 - s;
    r += (255 - r) / 5; g += (255 - g) / 5; b += (255 - b) / 5;
    int m = r > g ? r : g; if (b > m) m = b;
    return (r * 255 / m) | (g * 255 / m) << 8 | (b * 255 / m) << 16;
}

static inline u32 premul(u32 rgb, u32 a) { return a >= 255 ? (rgb & 0xFFFFFF) | 0xFF000000u : (scale32(rgb & 0xFFFFFF, a + (a >> 7)) & 0xFFFFFF) | a << 24; }

static u32 strokePixel(u32 prev, int m)
{
    switch (st.brush)
    {
    case BR_ERASER: return scale32(prev, 256 - m - (m >> 7));
    case BR_MARK:   return over32(premul(st.col, m * 130 >> 8), prev);
    case BR_NEON:
    {   // m cao = lõi trắng, m thấp = quầng màu
        int core = m > 150 ? (m - 150) * 5 : 0; if (core > 255) core = 255;
        int a = m * m * 3 >> 8; if (a > 255) a = 255;
        u32 c = st.col;
        u32 r = (c & 255) + (255 - (c & 255)) * core / 255, g = (c >> 8 & 255) + (255 - (c >> 8 & 255)) * core / 255, b = (c >> 16 & 255) + (255 - (c >> 16 & 255)) * core / 255;
        return over32(premul(r | g << 8 | b << 16, a), prev);
    }
    default:        return over32(premul(st.col, m), prev);
    }
}

static void segment(float fx0, float fy0, float fx1, float fy1)
{
    int ax = (int)fx0, ay = (int)fy0, bx = (int)fx1, by = (int)fy1, R = st.R;
    int dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy, R2 = R * R;
    Rect r = rectClip((Rect){ (ax < bx ? ax : bx) - R, (ay < by ? ay : by) - R, (ax > bx ? ax : bx) + R + 1, (ay > by ? ay : by) + R + 1 });
    if (rectEmpty(r)) return;
    u32 invR = (256u << 16) / R2;
    u64 invL = len2 ? ((u64)256 << 32) / ((u64)len2 * R2) : 0;
    int bound = len2 ? (int)(sqrtf((float)len2) * R) + 1 : 0;
    for (int y = r.y0; y < r.y1; y++)
    {
        int py = y - ay, dot = (r.x0 - ax) * dx + py * dy, crs = (r.x0 - ax) * dy - py * dx;
        for (int x = r.x0; x < r.x1; x++, dot += dx, crs += dy)
        {
            u32 q;
            if (dot <= 0 || !len2) { int px = x - ax; q = (u32)(px * px + py * py); if (q >= (u32)R2) continue; q = q * invR >> 16; }
            else if (dot >= len2) { int px = x - bx, p2 = y - by; q = (u32)(px * px + p2 * p2); if (q >= (u32)R2) continue; q = q * invR >> 16; }
            else { int c = abs(crs); if (c >= bound) continue; q = (u32)((u64)((u32)c * (u32)c) * invL >> 32); if (q > 256) continue; }
            int m = st.prof[q];
            u32 i = y * PW + x;
            if (m <= smask[i]) continue;
            smask[i] = m;
            imgOver[i] = strokePixel(imgPrev[i], m);
        }
    }
    st.tick = rectUnion(st.tick, r);
}

static void sprayAt(float x, float y)
{
    int R = st.R;
    for (int n = 0; n < 16 + R * 2; n++)
    {
        int dx = (int)(rnd() % (2 * R + 1)) - R, dy = (int)(rnd() % (2 * R + 1)) - R;
        if (dx * dx + dy * dy > R * R) continue;
        int cx = (int)x + dx, cy = (int)y + dy, a = 110 + (rnd() & 127);
        for (int j = 0; j < 2; j++)
            for (int i = 0; i < 2; i++)
                if (cx + i >= 0 && cx + i < PW && cy + j >= 0 && cy + j < PH)
                {
                    u32 *o = &imgOver[(cy + j) * PW + cx + i];
                    *o = over32(premul(st.col, a), *o);
                }
    }
    st.tick = rectUnion(st.tick, rectClip((Rect){ (int)x - R - 2, (int)y - R - 2, (int)x + R + 4, (int)y + R + 4 }));
}

void strokeBegin(int brush, int size, u32 color, int x, int y)
{
    static const u8 rad[BR_COUNT][3] = { {3,6,13}, {10,18,32}, {10,18,30}, {5,10,18}, {14,28,50}, {8,18,38} };
    st.brush = brush; st.col = color; st.all = st.tick = RECT_NONE; st.moved = false;
    int r = rad[brush][size];
    st.R = brush == BR_SPRAY ? r : r + 1;
    for (int i = 0; i <= 256; i++)
    {
        float d = sqrtf(i / 256.0f) * st.R, c;
        if (brush == BR_NEON) c = 1 - d / st.R; else c = r + 0.5f - d;
        st.prof[i] = c <= 0 ? 0 : c >= 1 ? 255 : (int)(c * 255);
    }
    st.px = st.mx = x; st.py = st.my = y;
    if (brush == BR_SPRAY) sprayAt(x, y);
    else { if (brush == BR_RAINBOW) st.col = hueColor(st.hue); segment(x, y, x, y); }
}

void strokeTo(int x, int y)
{
    float dx = x - st.px, dy = y - st.py;
    if (st.brush == BR_SPRAY)
    {
        float l = sqrtf(dx * dx + dy * dy); int n = 1 + (int)(l / st.R);
        for (int i = 1; i <= n; i++) sprayAt(st.px + dx * i / n, st.py + dy * i / n);
        st.px = x; st.py = y;
        return;
    }
    if (dx * dx + dy * dy < 6) return;       // lọc rung tay
    // đường cong bậc 2 qua các trung điểm -> nét mượt dù màn cảm ứng thô
    float nx = (st.px + x) / 2, ny = (st.py + y) / 2, qx = st.mx, qy = st.my;
    int n = 2 + (int)((fabsf(dx) + fabsf(dy)) / 14); if (n > 10) n = 10;
    for (int i = 1; i <= n; i++)
    {
        float t = (float)i / n, u = 1 - t;
        float ex = u * u * st.mx + 2 * u * t * st.px + t * t * nx, ey = u * u * st.my + 2 * u * t * st.py + t * t * ny;
        if (st.brush == BR_RAINBOW) { st.hue += (fabsf(ex - qx) + fabsf(ey - qy)) * 1.5f; if (st.hue >= 768) st.hue -= 768; st.col = hueColor(st.hue); }
        segment(qx, qy, ex, ey); qx = ex; qy = ey;
    }
    st.mx = nx; st.my = ny; st.px = x; st.py = y; st.moved = true;
}

Rect strokeTick(void) { Rect r = st.tick; st.all = rectUnion(st.all, r); st.tick = RECT_NONE; return r; }

void strokeEnd(void)
{
    if (st.moved) segment(st.mx, st.my, st.px, st.py);
    Rect keep = st.tick;
    strokeTick();
    for (int y = st.all.y0; y < st.all.y1; y++) memset(smask + y * PW + st.all.x0, 0, st.all.x1 - st.all.x0);
    undoPush(st.all);
    st.tick = keep;                          // để lần strokeTick() cuối còn vẽ lại đoạn đuôi
}

// ---------------- Sticker ----------------
Sticker stk;
#define HALF (STICKER_SIZE / 2)
#define HDIST 58.0f                          // tay nắm ở góc dưới phải (toạ độ sticker)
static u32 pmPal[256]; static int pmId = -1;

static void loadPal(int id)
{
    if (id == pmId) return;
    for (int i = 0; i < 256; i++) { u32 c = sticker_pal[id][i]; pmPal[i] = premul(c, c >> 24); }
    pmId = id;
}

void stickerPick(int id, float cx, float cy) { stk = (Sticker){ true, id, cx, cy, 1.4f, 0, false }; }

static void clampScale(void)
{
    float s = sqrtf(stk.a * stk.a + stk.b * stk.b), t = s < 0.3f ? 0.3f : s > 4.5f ? 4.5f : s;
    if (s < 0.001f) { stk.a = 0.3f; stk.b = 0; return; }
    stk.a *= t / s; stk.b *= t / s;
}
void stickerMul(float ca, float cb)
{
    float a = stk.a * ca - stk.b * cb, b = stk.a * cb + stk.b * ca;
    stk.a = a; stk.b = b; clampScale();
}
void stickerHandle(float *hx, float *hy) { *hx = stk.cx + (stk.a - stk.b) * HDIST; *hy = stk.cy + (stk.b + stk.a) * HDIST; }
void stickerSetHandle(float hx, float hy)
{   // (a + ib)(1 + i)·HDIST = v  =>  chia phức
    float vx = (hx - stk.cx) / (2 * HDIST), vy = (hy - stk.cy) / (2 * HDIST);
    stk.a = vx + vy; stk.b = vy - vx; clampScale();
}
static Rect xformRect(float cx, float cy, float a, float b)
{
    float e = (fabsf(a) + fabsf(b)) * HALF + 2;
    return (Rect){ (int)floorf(cx - e), (int)floorf(cy - e), (int)ceilf(cx + e), (int)ceilf(cy + e) };
}
Rect stickerRect(void)
{
    if (!stk.on) return RECT_NONE;
    Rect r = xformRect(stk.cx, stk.cy, stk.a, stk.b);          // cộng chỗ cho tay nắm
    return rectClip((Rect){ r.x0 - 30, r.y0 - 30, r.x1 + 30, r.y1 + 30 });
}
bool stickerHit(float x, float y)
{
    float dx = x - stk.cx, dy = y - stk.cy, s = stk.a * stk.a + stk.b * stk.b;
    float u = (dx * stk.a + dy * stk.b) / s, v = (dy * stk.a - dx * stk.b) / s;
    return fabsf(u) < HALF + 6 && fabsf(v) < HALF + 6;
}

static inline u32 blend32(u32 a, u32 b, u32 t)       // nội suy 4 kênh, có làm tròn
{
    u32 rb = ((a & 0xFF00FF) * (256 - t) + (b & 0xFF00FF) * t + 0x800080) >> 8 & 0xFF00FF;
    u32 ag = ((a >> 8 & 0xFF00FF) * (256 - t) + (b >> 8 & 0xFF00FF) * t + 0x800080) & 0xFF00FF00;
    return rb | ag;
}

void stickerBlit(u32 *img, int id, float cx, float cy, float a, float b, bool flip)
{
    loadPal(id);
    Rect r = rectClip(xformRect(cx, cy, a, b));
    float s = a * a + b * b, ia = a / s, ib = b / s;
    int ux = (int)(ia * 65536), vx = (int)(-ib * 65536);
    const u8 *px = sticker_px[id];
    for (int y = r.y0; y < r.y1; y++)
    {
        float dx = r.x0 + 0.5f - cx, dy = y + 0.5f - cy;
        int u = (int)((dx * ia + dy * ib + HALF - 0.5f) * 65536), v = (int)((dy * ia - dx * ib + HALF - 0.5f) * 65536);
        for (int x = r.x0; x < r.x1; x++, u += ux, v += vx)
        {
            int iu = u >> 16, iv = v >> 16;
            if (iu < 0 || iv < 0 || iu >= STICKER_SIZE - 1 || iv >= STICKER_SIZE - 1) continue;
            u32 fu = u >> 8 & 255, fv = v >> 8 & 255;
            const u8 *p = px + iv * STICKER_SIZE; int o = flip ? STICKER_SIZE - 1 - iu : iu, n = flip ? -1 : 1;
            u8 i00 = p[o], i01 = p[o + n], i10 = p[o + STICKER_SIZE], i11 = p[o + STICKER_SIZE + n];
            u32 c;
            if (i00 == i01 && i00 == i10 && i00 == i11) c = pmPal[i00];
            else
            {
                c = blend32(blend32(pmPal[i00], pmPal[i01], fu), blend32(pmPal[i10], pmPal[i11], fu), fv);
            }
            if (c >> 24) img[y * PW + x] = over32(c, img[y * PW + x]);
        }
    }
}

void stickerCommit(void)
{
    if (!stk.on) return;
    stickerBlit(imgOver, stk.id, stk.cx, stk.cy, stk.a, stk.b, stk.flip);
    undoPush(xformRect(stk.cx, stk.cy, stk.a, stk.b));
    stk.on = false;
}

static inline u16 over555(u32 s, u16 d)
{
    u32 k = 256 - (s >> 24) - (s >> 31);
    u32 r = (s & 255) + ((d & 31) * 8 * k >> 8), g = (s >> 8 & 255) + ((d >> 5 & 31) * 8 * k >> 8), b = (s >> 16 & 255) + ((d >> 10 & 31) * 8 * k >> 8);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return r >> 3 | g >> 3 << 5 | b >> 3 << 10 | 0x8000;
}

void stickerOverView(u16 *out, int vw, Rect clip)
{
    loadPal(stk.id);
    float k = (float)vw / PW, cx = stk.cx * k, cy = stk.cy * k, a = stk.a * k, b = stk.b * k;
    Rect r = xformRect(cx, cy, a, b);
    if (r.x0 < clip.x0) r.x0 = clip.x0;
    if (r.y0 < clip.y0) r.y0 = clip.y0;
    if (r.x1 > clip.x1) r.x1 = clip.x1;
    if (r.y1 > clip.y1) r.y1 = clip.y1;
    float s = a * a + b * b, ia = a / s, ib = b / s;
    int ux = (int)(ia * 65536), vx = (int)(-ib * 65536);
    const u8 *px = sticker_px[stk.id];
    for (int y = r.y0; y < r.y1; y++)
    {
        float dx = r.x0 + 0.25f - cx, dy = y + 0.25f - cy;
        int u = (int)((dx * ia + dy * ib + HALF) * 65536), v = (int)((dy * ia - dx * ib + HALF) * 65536);
        for (int x = r.x0; x < r.x1; x++, u += ux, v += vx)
        {
            u32 acc_rb = 0, acc_ag = 0;
            for (int t = 0; t < 4; t++)       // 4 mẫu / điểm
            {
                int su = u + (t & 1 ? ux / 2 : 0) + (t & 2 ? -vx / 2 : 0), sv = v + (t & 1 ? vx / 2 : 0) + (t & 2 ? ux / 2 : 0);
                su >>= 16; sv >>= 16;
                if (su < 0 || sv < 0 || su >= STICKER_SIZE || sv >= STICKER_SIZE) continue;
                u32 c = pmPal[px[sv * STICKER_SIZE + (stk.flip ? STICKER_SIZE - 1 - su : su)]];
                acc_rb += c & 0xFF00FF; acc_ag += c >> 8 & 0xFF00FF;
            }
            if (acc_ag >> 18) out[y * SW + x] = over555((acc_rb >> 2 & 0xFF00FF) | (acc_ag >> 2 & 0xFF00FF) << 8, out[y * SW + x]);
        }
    }
}

void stickerThumb(Screen *s, int id, int x, int y)   // 32x32
{
    for (int j = 0; j < 32; j++)
        for (int i = 0; i < 32; i++)
        {
            u32 rb = 0, ag = 0;
            for (int t = 0; t < 16; t++)
            {
                u32 c = sticker_pal[id][sticker_px[id][(j * 4 + (t >> 2)) * STICKER_SIZE + i * 4 + (t & 3)]];
                c = premul(c, c >> 24); rb += c & 0xFF00FF; ag += c >> 8 & 0xFF00FF;
            }
            u32 c = (rb >> 4 & 0xFF00FF) | (ag >> 4 & 0xFF00FF) << 8;
            if (c >> 24) { u16 *p = &s->px[(y + j) * SW + x + i]; *p = over555(c, *p); }
        }
    gfxDirty(s, y, y + 32);
}
