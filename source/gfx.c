#include "app.h"
#include <string.h>

Screen top, bot;
static u16 bufTop[SW * SH] ALIGN(32), bufBot[SW * SH] ALIGN(32);

void gfxInit(void)
{
    lcdMainOnTop();
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    top.px = bufTop; bot.px = bufBot;
    top.vram = bgGetGfxPtr(bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0));
    bot.vram = bgGetGfxPtr(bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0));
    fillRect(&top, 0, 0, SW, SH, C_BG);
    fillRect(&bot, 0, 0, SW, SH, C_BG);
    gfxFlush();
}

void gfxDirty(Screen *s, int y0, int y1)
{
    if (y0 < 0) y0 = 0;
    if (y1 > SH) y1 = SH;
    if (y0 >= y1) return;
    if (s->d0 >= s->d1) { s->d0 = y0; s->d1 = y1; return; }
    if (y0 < s->d0) s->d0 = y0;
    if (y1 > s->d1) s->d1 = y1;
}

static void flushOne(Screen *s)
{
    if (s->d0 >= s->d1) return;
    u32 n = (s->d1 - s->d0) * SW * 2;
    DC_FlushRange(s->px + s->d0 * SW, n);
    dmaCopy(s->px + s->d0 * SW, s->vram + s->d0 * SW, n);
    s->d0 = s->d1 = 0;
}

void gfxFlush(void) { flushOne(&bot); flushOne(&top); }

static inline u16 mix(u16 d, u16 c, u32 a)     // a: 0..32
{
    u32 D = (d | (u32)d << 16) & 0x03E07C1F, C = (c | (u32)c << 16) & 0x03E07C1F;
    D = (D + ((C - D) * a >> 5)) & 0x03E07C1F;
    return D | D >> 16 | 0x8000;
}

void fillRect(Screen *s, int x, int y, int w, int h, u16 c)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SW) w = SW - x;
    if (y + h > SH) h = SH - y;
    if (w <= 0 || h <= 0) return;
    for (int j = y; j < y + h; j++)
        for (int i = 0; i < w; i++) s->px[j * SW + x + i] = c;
    gfxDirty(s, y, y + h);
}

void roundRect(Screen *s, int x, int y, int w, int h, int r, u16 c)
{
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (int j = 0; j < h; j++)
    {
        int py = y + j;
        if (py < 0 || py >= SH) continue;
        int dy = j < r ? 2 * (r - j) - 1 : j >= h - r ? 2 * (j - h + r) + 1 : 0;
        for (int i = 0; i < w; i++)
        {
            int px = x + i;
            if (px < 0 || px >= SW) continue;
            u16 *p = &s->px[py * SW + px];
            int dx = i < r ? 2 * (r - i) - 1 : i >= w - r ? 2 * (i - w + r) + 1 : 0;
            if (dx && dy)
            {   // khử răng cưa góc: r - d ~ (r^2 - d^2) / 2r, toạ độ nhân đôi
                int a = 16 + (4 * r * r - dx * dx - dy * dy) * 4 / r;
                if (a <= 0) continue;
                if (a < 32) { *p = mix(*p, c, a); continue; }
            }
            *p = c;
        }
    }
    gfxDirty(s, y, y + h);
}

void disc(Screen *s, int cx, int cy, int r, u16 c) { roundRect(s, cx - r, cy - r, 2 * r, 2 * r, r, c); }

void shade(Screen *s, int x, int y, int w, int h, int a)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            if (i >= 0 && i < SW && j >= 0 && j < SH) s->px[j * SW + i] = mix(s->px[j * SW + i], 0x8000, a);
    gfxDirty(s, y, y + h);
}

static void mask(Screen *s, const u8 *m, int w, int h, int x, int y, u16 c)
{
    for (int j = 0; j < h; j++)
    {
        if (y + j < 0 || y + j >= SH) continue;
        for (int i = 0; i < w; i++)
        {
            u32 a = m[j * w + i];
            if (a < 6 || x + i < 0 || x + i >= SW) continue;
            u16 *p = &s->px[(y + j) * SW + x + i];
            *p = mix(*p, c, (a + 7) >> 3);
        }
    }
    gfxDirty(s, y, y + h);
}

void drawIcon(Screen *s, int icon, int x, int y, u16 c)
{
    mask(s, icon_data + icon * ICON_SIZE * ICON_SIZE, ICON_SIZE, ICON_SIZE, x, y, c);
}

int utf8Next(const char **p)
{
    const u8 *s = (const u8 *)*p;
    int c = *s++;
    if (c >= 0xE0 && s[0] && s[1]) { c = (c & 15) << 12 | (s[0] & 63) << 6 | (s[1] & 63); s += 2; }
    else if (c >= 0xC0 && s[0]) { c = (c & 31) << 6 | (s[0] & 63); s++; }
    *p = (const char *)s;
    return c;
}

const Glyph *findGlyph(const Font *f, int cp)
{
    int lo = 0, hi = f->count - 1;
    while (lo <= hi)
    {
        int m = (lo + hi) / 2;
        if (f->g[m].cp == cp) return &f->g[m];
        if (f->g[m].cp < cp) lo = m + 1; else hi = m - 1;
    }
    return NULL;
}

int textW(const Font *f, const char *t)
{
    int w = 0;
    while (*t) { const Glyph *g = findGlyph(f, utf8Next(&t)); if (g) w += g->adv; }
    return w;
}

void drawText(Screen *s, const Font *f, int x, int y, const char *t, u16 c)
{
    while (*t)
    {
        const Glyph *g = findGlyph(f, utf8Next(&t));
        if (!g) continue;
        mask(s, f->px + g->off, g->w, f->h, x + g->ox, y, c);
        x += g->adv;
    }
}

void drawTextC(Screen *s, const Font *f, int cx, int y, const char *t, u16 c)
{
    drawText(s, f, cx - textW(f, t) / 2, y, t, c);
}
