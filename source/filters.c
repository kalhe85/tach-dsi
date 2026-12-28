// Bộ lọc: một cài đặt duy nhất cho cả xem trước (256x192), ảnh thật (640x480) và ảnh nhỏ.
#include "app.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef enum { K_NONE, K_TONE, K_CURVE, K_PIXEL, K_GB, K_SKETCH, K_COMIC, K_HALF, K_GLITCH,
               K_MIRROR, K_KALEIDO, K_BULGE, K_SWIRL } Kind;
typedef struct
{
    const char *name; Kind kind;
    u32 stop[7]; int nstop;               // K_TONE: dải màu theo độ sáng 0xRRGGBB
    u8 cr[5], cg[5], cb[5]; int sat;      // K_CURVE: đường cong từng kênh + độ no màu (256 = giữ nguyên)
    int levels; bool vignette;
} Filter;

static const Filter F[] = {
    { "Gốc", K_NONE },
    { "Phim ấm", K_CURVE, .cr = {28,92,154,212,252}, .cg = {20,74,134,190,238}, .cb = {34,72,116,164,206}, .sat = 225, .vignette = true },
    { "Đen trắng", K_TONE, { 0x0a0a0c, 0x35353a, 0x88888c, 0xd8d8d6, 0xfafaf6 }, 5 },
    { "Hoài cổ", K_TONE, { 0x24140a, 0x6b4426, 0xb48a58, 0xe8cf9f, 0xfff3d6 }, 5, .vignette = true },
    { "Rực rỡ", K_CURVE, .cr = {0,48,134,214,255}, .cg = {0,48,134,214,255}, .cb = {0,48,134,214,255}, .sat = 400 },
    { "Mát lạnh", K_CURVE, .cr = {0,46,106,176,238}, .cg = {8,64,130,196,250}, .cb = {30,96,162,222,255}, .sat = 230 },
    { "Hồng sữa", K_CURVE, .cr = {62,124,184,232,255}, .cg = {44,96,152,208,246}, .cb = {60,114,168,216,250}, .sat = 215 },
    { "Cyber", K_TONE, { 0x0c0628, 0x3b1486, 0xb01fa8, 0xff4d8d, 0xffb36b, 0xfff6c8 }, 6 },
    { "Nhiệt", K_TONE, { 0x05021e, 0x2a0a8a, 0xa3129a, 0xf03a2a, 0xff9a10, 0xffe94a, 0xffffff }, 7 },
    { "Pop art", K_CURVE, .cr = {0,64,128,192,255}, .cg = {0,64,128,192,255}, .cb = {0,64,128,192,255}, .sat = 480, .levels = 4 },
    { "Âm bản", K_CURVE, .cr = {255,192,128,64,0}, .cg = {255,192,128,64,0}, .cb = {255,192,128,64,0}, .sat = 256 },
    { "Bút chì", K_SKETCH },
    { "Truyện tranh", K_COMIC, .cr = {0,64,128,192,255}, .cg = {0,64,128,192,255}, .cb = {0,64,128,192,255}, .sat = 360, .levels = 5 },
    { "In báo", K_HALF },
    { "Game Boy", K_GB },
    { "Pixel", K_PIXEL },
    { "Nhiễu sóng", K_GLITCH },
    { "Soi gương", K_MIRROR },
    { "Vạn hoa", K_KALEIDO },
    { "Mắt cá", K_BULGE },
    { "Xoáy", K_SWIRL },
};

static u32 toneTab[256];
static u8 curR[256], curG[256], curB[256];
static s16 sinTab[1024];                  // biên độ 4096
static const u8 bayer[16] = { 0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5 };

int filterCount(void) { return sizeof(F) / sizeof(F[0]); }
const char *filterName(int id) { return F[id].name; }

void filterInit(void)
{
    for (int i = 0; i < 1024; i++) sinTab[i] = (s16)(sinf(i * (float)M_PI / 512) * 4096);
}

static inline int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static inline int lum(u32 c) { return ((c & 255) * 77 + (c >> 8 & 255) * 150 + (c >> 16 & 255) * 29) >> 8; }
static inline u32 pack(int r, int g, int b) { return r | g << 8 | b << 16 | 0xFF000000u; }
static inline u32 lerp32(u32 a, u32 b, u32 t)  // t: 0..256
{
    u32 rb = ((a & 0xFF00FF) * (256 - t) + (b & 0xFF00FF) * t) >> 8 & 0xFF00FF;
    u32 g = ((a & 0xFF00) * (256 - t) + (b & 0xFF00) * t) >> 8 & 0xFF00;
    return rb | g | 0xFF000000u;
}

static void buildTone(const Filter *f)
{
    for (int i = 0; i < 256; i++)
    {
        int p = i * (f->nstop - 1), k = p / 255, t = (p % 255) * 256 / 255;
        u32 a = f->stop[k], b = f->stop[k < f->nstop - 1 ? k + 1 : k];
        u32 m = lerp32(a, b, t);
        toneTab[i] = pack(m >> 16 & 255, m >> 8 & 255, m & 255);
    }
}

static void buildCurve(u8 *o, const u8 *c, int levels)
{
    for (int i = 0; i < 256; i++)
    {
        int k = i >> 6, a = c[k], b = c[k + 1], v = a + (b - a) * (i & 63) / 64;
        if (levels) v = (v * levels / 256) * 255 / (levels - 1);
        o[i] = v;
    }
}

static inline u32 curveFx(u32 c, int sat)
{
    int L = lum(c);
    int r = L + (((int)(c & 255) - L) * sat >> 8);
    int g = L + (((int)(c >> 8 & 255) - L) * sat >> 8);
    int b = L + (((int)(c >> 16 & 255) - L) * sat >> 8);
    return pack(curR[clamp8(r)], curG[clamp8(g)], curB[clamp8(b)]);
}

static u8 lumA[PW * PH];                  // độ sáng tính sẵn cho các bộ lọc dò nét
static void buildLum(const u32 *s, int n) { for (int i = 0; i < n; i++) lumA[i] = lum(s[i]); }
static inline int edge(int x, int y, int w, int h, int k)
{
    int x0 = x >= k ? x - k : 0, x1 = x + k < w ? x + k : w - 1;
    int y0 = y >= k ? y - k : 0, y1 = y + k < h ? y + k : h - 1;
    return abs(lumA[y * w + x1] - lumA[y * w + x0]) + abs(lumA[y1 * w + x] - lumA[y0 * w + x]);
}

static void vignette(u32 *d, int w, int h)
{
    u32 q = (170u << 16) / (u32)(w * w + h * h);   // tối đa ~ 170/256 ở góc, nhân 4 vì r tính từ tâm
    for (int y = 0; y < h; y++)
    {
        int dy = 2 * y - h;
        for (int x = 0; x < w; x++)
        {
            int dx = 2 * x - w;
            u32 v = (u32)(dx * dx + dy * dy) * q >> 16;
            v = v * v >> 8;
            d[y * w + x] = scale32(d[y * w + x], 256 - v) | 0xFF000000u;
        }
    }
}

void filterApply(int id, int amount, const u32 *src, u32 *dst, int w, int h)
{
    const Filter *f = &F[id];
    if (f->kind == K_NONE || amount <= 0) { memcpy(dst, src, w * h * 4); return; }
    const int cx = w / 2, cy = h / 2, n = w * h;

    switch (f->kind)
    {
    case K_NONE: break;
    case K_TONE:
        buildTone(f);
        for (int i = 0; i < n; i++) dst[i] = toneTab[lum(src[i])];
        break;
    case K_CURVE:
        buildCurve(curR, f->cr, f->levels); buildCurve(curG, f->cg, f->levels); buildCurve(curB, f->cb, f->levels);
        for (int i = 0; i < n; i++) dst[i] = curveFx(src[i], f->sat);
        break;
    case K_PIXEL:
    case K_GB:
    {
        static const u32 gb[4] = { 0xFF0F380F, 0xFF306230, 0xFF0FAC8B, 0xFF0FBC9B };
        int c = f->kind == K_PIXEL ? w / 64 : w / 128;
        if (f->kind == K_PIXEL && c < 4) c = 4;
        if (c < 1) c = 1;
        for (int y = 0, gy = 0; y < h; y += c, gy++)
            for (int x = 0, gx = 0; x < w; x += c, gx++)
            {
                int xa = x + c / 4, xb = x + c * 3 / 4, ya = y + c / 4, yb = y + c * 3 / 4;
                if (xb >= w) xb = w - 1;
                if (yb >= h) yb = h - 1;
                if (xa >= w) xa = w - 1;
                if (ya >= h) ya = h - 1;
                u32 a = src[ya * w + xa], b = src[ya * w + xb], p = src[yb * w + xa], q = src[yb * w + xb];
                u32 rb = ((a & 0xFF00FF) + (b & 0xFF00FF) + (p & 0xFF00FF) + (q & 0xFF00FF)) >> 2 & 0xFF00FF;
                u32 g = ((a & 0xFF00) + (b & 0xFF00) + (p & 0xFF00) + (q & 0xFF00)) >> 2 & 0xFF00;
                u32 o = rb | g | 0xFF000000u;
                if (f->kind == K_GB)
                {
                    int L = (lum(o) - 128) * 5 / 4 + 128 + (bayer[(gy & 3) * 4 + (gx & 3)] - 8) * 5;
                    o = gb[clamp8(L) >> 6];
                }
                for (int j = y; j < y + c && j < h; j++)
                    for (int i = x; i < x + c && i < w; i++) dst[j * w + i] = o;
            }
        break;
    }
    case K_SKETCH:
    {
        int k = w / 400 + 1, hatch = (128 << 16) / w;
        buildLum(src, n);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                int e = edge(x, y, w, h, k) * 3 - 24;
                int L = lumA[y * w + x];
                // gạch chéo ở vùng tối cho giống nét chì
                if (L < 80 && ((x + y) * hatch >> 16 & 1)) e += (80 - L) * 2;
                int v = 255 - clamp8(e);
                dst[y * w + x] = pack(40 + (v * 212 >> 8), 38 + (v * 209 >> 8), 52 + (v * 184 >> 8));
            }
        break;
    }
    case K_COMIC:
    {
        int k = w / 400 + 1;
        buildLum(src, n);
        buildCurve(curR, f->cr, f->levels); buildCurve(curG, f->cg, f->levels); buildCurve(curB, f->cb, f->levels);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                u32 c = curveFx(src[y * w + x], f->sat);
                int e = edge(x, y, w, h, k);
                if (e > 44) c = scale32(c, e > 88 ? 20 : 256 - (e - 44) * 5) | 0xFF000000u;
                dst[y * w + x] = c;
            }
        break;
    }
    case K_HALF:
    {
        int P = w / 64; if (P < 4) P = 4;
        int per = P * 2, rec = (255 << 8) / per;
        for (int y = 0; y < h; y++)
        {
            int u = y % per, v = (per * 1000 - y) % per;
            for (int x = 0; x < w; x++)
            {
                int s = (abs(u - P) + abs(v - P)) * rec >> 8;     // 0 giữa chấm .. 255
                int a = clamp8(((255 - s) - lum(src[y * w + x])) * 6 + 128);
                dst[y * w + x] = lerp32(0xFFD8F0FF, 0xFF5A2A1E, a);
                if (++u == per) u = 0;
                if (++v == per) v = 0;
            }
        }
        break;
    }
    case K_GLITCH:
    {
        int band = h / 24 + 1, sl = h / 96; if (sl < 1) sl = 1;
        for (int y = 0; y < h; y++)
        {
            u32 r = (u32)(y / band) * 2654435761u; r ^= r >> 13; r *= 1274126177u;
            int off = (r >> 28) > 9 ? (int)((r >> 20 & 63) - 32) * w / 400 : 0;
            int s = w / 64 + abs(off) / 4 + 1;
            const u32 *p = src + y * w;
            bool dark = (y / sl) & 1;
            for (int x = 0; x < w; x++)
            {
                int xo = x + off, xr = xo + s, xb = xo - s;
                xo = xo < 0 ? 0 : xo >= w ? w - 1 : xo;
                xr = xr < 0 ? 0 : xr >= w ? w - 1 : xr;
                xb = xb < 0 ? 0 : xb >= w ? w - 1 : xb;
                u32 c = (p[xr] & 0xFF) | (p[xo] & 0xFF00) | (p[xb] & 0xFF0000) | 0xFF000000u;
                dst[y * w + x] = dark ? scale32(c, 200) | 0xFF000000u : c;
            }
        }
        break;
    }
    case K_MIRROR:
        for (int y = 0; y < h; y++)
            for (int x = 0; x < cx; x++) dst[y * w + x] = dst[y * w + w - 1 - x] = src[y * w + x];
        break;
    case K_KALEIDO:
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                int ax = abs(x - cx), ay = abs(y - cy);
                if (ay > ax) { int t = ax; ax = ay; ay = t; }
                if (ax >= cx) ax = cx - 1;
                if (ay >= cy) ay = cy - 1;
                dst[y * w + x] = src[(cy + ay) * w + cx + ax];
            }
        break;
    case K_BULGE:
    case K_SWIRL:
    {
        int R = h * (f->kind == K_BULGE ? 50 : 48) / 100, R2 = R * R;
        u32 inv = (1u << 28) / R2;                               // r2/R2 ở dạng 1.12 sau >>16
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                int dx = x - cx, dy = y - cy, r2 = dx * dx + dy * dy, sx = x, sy = y;
                if (r2 < R2)
                {
                    int q = (u64)r2 * inv >> 16;                 // 0..4096
                    if (f->kind == K_BULGE)
                    {
                        int k = 1640 + (q * 2456 >> 12);
                        sx = cx + (dx * k >> 12); sy = cy + (dy * k >> 12);
                    }
                    else
                    {
                        int t = 4096 - q, a = (t * t >> 12) * 420 >> 12;
                        int sn = sinTab[a & 1023], cs = sinTab[(a + 256) & 1023];
                        sx = cx + ((dx * cs - dy * sn) >> 12); sy = cy + ((dx * sn + dy * cs) >> 12);
                    }
                    sx = sx < 0 ? 0 : sx >= w ? w - 1 : sx;
                    sy = sy < 0 ? 0 : sy >= h ? h - 1 : sy;
                }
                dst[y * w + x] = src[sy * w + sx];
            }
        break;
    }
    }
    if (f->vignette) vignette(dst, w, h);
    if (amount < 256) for (int i = 0; i < n; i++) dst[i] = lerp32(src[i], dst[i], amount);
}
