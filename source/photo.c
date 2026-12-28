// Mô hình ảnh không phá huỷ: gốc -> (lọc + khung) -> lớp vẽ/sticker nằm trên cùng.
#include "app.h"
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

const Rect RECT_NONE = { 0, 0, 0, 0 }, RECT_ALL = { 0, 0, PW, PH };
u32 *imgOrig, *imgBase, *imgOver, *imgPrev;
int photoFilter, photoAmount = 256, photoFrame;
bool photoUnsaved;

Rect rectUnion(Rect a, Rect b)
{
    if (rectEmpty(a)) return b;
    if (rectEmpty(b)) return a;
    if (b.x0 < a.x0) a.x0 = b.x0;
    if (b.y0 < a.y0) a.y0 = b.y0;
    if (b.x1 > a.x1) a.x1 = b.x1;
    if (b.y1 > a.y1) a.y1 = b.y1;
    return a;
}
Rect rectClip(Rect a)
{
    if (a.x0 < 0) a.x0 = 0;
    if (a.y0 < 0) a.y0 = 0;
    if (a.x1 > PW) a.x1 = PW;
    if (a.y1 > PH) a.y1 = PH;
    return a;
}

bool photoInit(void)
{
    const size_t n = PW * PH * 4;
    imgOrig = memalign(32, n); imgBase = memalign(32, n);
    imgOver = memalign(32, n); imgPrev = memalign(32, n);
    if (!imgOrig || !imgBase || !imgOver || !imgPrev) return false;
    for (int i = 0; i < PW * PH; i++) imgOrig[i] = 0xFF000000u;
    photoReset();
    photoRebuildBase();
    return true;
}

// ---- Undo: ảnh chia ô 16x16, mỗi bước chỉ lưu các ô thật sự đổi; undo/redo là tráo ô với lớp vẽ ----
#define TILE 16
#define TW (PW / TILE)
#define TH (PH / TILE)
#define UNDO_MAX 64
#define UNDO_BYTES (4 * 1024 * 1024)
typedef struct { Rect r; int n; u16 *idx; u32 *px; } Undo;   // px và idx nằm chung một khối
static Undo undo[UNDO_MAX];
static int undoN, undoPos;                 // [0,undoPos) là undo, [undoPos,undoN) là redo
static size_t undoBytes;

static size_t undoSize(int n) { return n * (TILE * TILE * 4 + 2); }
static void undoFree(int i) { free(undo[i].px); undoBytes -= undoSize(undo[i].n); }
static void undoDropOldest(void)
{
    undoFree(0);
    memmove(undo, undo + 1, sizeof(Undo) * (--undoN));
    undoPos--;
}

void undoPush(Rect r)
{
    static u16 idx[TW * TH];
    r = rectClip(r);
    if (rectEmpty(r)) return;
    int n = 0;
    for (int ty = r.y0 / TILE; ty <= (r.y1 - 1) / TILE; ty++)
        for (int tx = r.x0 / TILE; tx <= (r.x1 - 1) / TILE; tx++)
        {
            const u32 *a = imgPrev + (ty * PW + tx) * TILE, *b = imgOver + (ty * PW + tx) * TILE;
            for (int y = 0; y < TILE; y++, a += PW, b += PW)
                if (memcmp(a, b, TILE * 4)) { idx[n++] = ty * TW + tx; break; }
        }
    if (!n) return;
    while (undoN > undoPos) undoFree(--undoN);
    size_t need = undoSize(n);
    while (undoN && (undoN == UNDO_MAX || undoBytes + need > UNDO_BYTES)) undoDropOldest();
    u32 *p = malloc(need);
    while (!p && undoN) { undoDropOldest(); p = malloc(need); }
    if (p)
    {
        undo[undoN++] = (Undo){ r, n, (u16 *)(p + n * TILE * TILE), p };
        undoPos = undoN; undoBytes += need;
        memcpy(undo[undoN - 1].idx, idx, n * 2);
    }
    for (int i = 0; i < n; i++)
    {
        int o = (idx[i] / TW * PW + idx[i] % TW) * TILE;
        for (int y = 0; y < TILE; y++, o += PW)
        {
            if (p) { memcpy(p, imgPrev + o, TILE * 4); p += TILE; }
            memcpy(imgPrev + o, imgOver + o, TILE * 4);
        }
    }
    photoUnsaved = true;
}

bool undoHas(int dir) { return dir < 0 ? undoPos > 0 : undoPos < undoN; }

bool undoStep(int dir, Rect *changed)
{
    if (!undoHas(dir)) return false;
    Undo *u = &undo[dir < 0 ? --undoPos : undoPos++];
    u32 *p = u->px;
    for (int i = 0; i < u->n; i++)
    {
        int o = (u->idx[i] / TW * PW + u->idx[i] % TW) * TILE;
        for (int y = 0; y < TILE; y++, o += PW)
            for (int x = 0; x < TILE; x++, p++) { u32 t = imgOver[o + x]; imgOver[o + x] = imgPrev[o + x] = *p; *p = t; }
    }
    *changed = u->r;
    photoUnsaved = true;
    return true;
}

void photoReset(void)
{
    while (undoN) undoFree(--undoN);
    undoPos = 0; undoBytes = 0;
    memset(imgOver, 0, PW * PH * 4);
    memset(imgPrev, 0, PW * PH * 4);
    stk.on = false;
}

void overlayClear(void)
{
    memset(imgOver, 0, PW * PH * 4);
    undoPush(RECT_ALL);
}

void photoRebuildBase(void)
{
    filterApply(photoFilter, photoAmount, imgOrig, imgBase, PW, PH);
    frameApply(photoFrame, imgBase);
}

void photoCompositeRow(int y, u32 *dst)
{
    const u32 *b = imgBase + y * PW, *o = imgOver + y * PW;
    for (int x = 0; x < PW; x++) dst[x] = over32(o[x], b[x]);
}

static const u8 dith[16] = { 0,4,1,5, 6,2,7,3, 1,5,0,4, 7,3,6,2 };

void photoView(Screen *s, int vw, int vh, Rect d)
{
    d = rectClip(d);
    if (rectEmpty(d)) return;
    // vùng ảnh -> vùng điểm trên màn hình (nới 1 điểm cho chắc)
    int x0 = d.x0 * vw / PW - 1, x1 = d.x1 * vw / PW + 2, y0 = d.y0 * vh / PH - 1, y1 = d.y1 * vh / PH + 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > vw) x1 = vw;
    if (y1 > vh) y1 = vh;
    u32 step = (PW << 16) / vw;
    for (int y = y0; y < y1; y++)
    {
        int sy = y * PH / vh;
        const u32 *b0 = imgBase + sy * PW, *o0 = imgOver + sy * PW;
        u32 fx = x0 * step;
        u16 *out = s->px + y * SW + x0;
        for (int x = x0; x < x1; x++, fx += step)
        {
            int sx = fx >> 16;                      // trung bình 2x2 điểm đã ghép lớp
            u32 p = over32(o0[sx], b0[sx]), q = over32(o0[sx + 1], b0[sx + 1]);
            u32 r = over32(o0[sx + PW], b0[sx + PW]), t = over32(o0[sx + PW + 1], b0[sx + PW + 1]);
            u32 rb = ((p & 0xFF00FF) + (q & 0xFF00FF) + (r & 0xFF00FF) + (t & 0xFF00FF)) >> 2 & 0xFF00FF;
            u32 g = ((p & 0xFF00) + (q & 0xFF00) + (r & 0xFF00) + (t & 0xFF00)) >> 2 & 0xFF00;
            u32 c = rb | g;
            c = c - (c >> 5 & 0x070707) + dith[(y & 3) * 4 + (x & 3)] * 0x010101;
            *out++ = (c >> 3 & 31) | (c >> 6 & 0x3E0) | (c >> 9 & 0x7C00) | 0x8000;
        }
    }
    if (stk.on) stickerOverView(s->px, vw, (Rect){ x0, y0, x1, y1 });
    gfxDirty(s, y0, y1);
}

static inline int c8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

void photoFromYuv(const u16 *yuv, u32 *dst)
{
    const u8 *p = (const u8 *)yuv;
    for (int i = 0; i < PW * PH; i += 2, p += 4)
    {
        int cb = p[1] - 128, cr = p[3] - 128;
        int r = cr * 359 >> 8, g = (cb * 88 + cr * 183) >> 8, b = cb * 454 >> 8;
        dst[i]     = c8(p[0] + r) | c8(p[0] - g) << 8 | c8(p[0] + b) << 16 | 0xFF000000u;
        dst[i + 1] = c8(p[2] + r) | c8(p[2] - g) << 8 | c8(p[2] + b) << 16 | 0xFF000000u;
    }
}
