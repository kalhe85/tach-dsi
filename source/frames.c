// Khung trang trí, vẽ thẳng lên ảnh 640x480 sau khi lọc.
#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { FR_NONE, FR_POLAROID, FR_FILM, FR_HEART, FR_FLOWER, FR_COMIC, FR_REC, FR_DATE, FR_COUNT };
static const char *const NAMES[FR_COUNT] = { "Không khung", "Chụp lấy liền", "Cuộn phim", "Trái tim", "Hoa xuân", "Khung truyện", "Máy quay", "Ngày tháng" };
int frameCount(void) { return FR_COUNT; }
const char *frameName(int id) { return NAMES[id]; }

static void rect(u32 *p, int x, int y, int w, int h, u32 c)
{
    Rect r = rectClip((Rect){ x, y, x + w, y + h });
    for (int j = r.y0; j < r.y1; j++) for (int i = r.x0; i < r.x1; i++) p[j * PW + i] = c;
}
// Phần của hình chữ nhật bo góc nằm NGOÀI (khung) hoặc TRONG
static void rrect(u32 *p, int x, int y, int w, int h, int r, u32 c, bool outside)
{
    for (int j = 0; j < PH; j++)
        for (int i = 0; i < PW; i++)
        {
            int a = 0;
            if (i >= x && j >= y && i < x + w && j < y + h)
            {
                int dx = i < x + r ? x + r - i : i >= x + w - r ? i - (x + w - r) + 1 : 0;
                int dy = j < y + r ? y + r - j : j >= y + h - r ? j - (y + h - r) + 1 : 0;
                a = 256;
                if (dx && dy) { a = 128 + (r * r - dx * dx - dy * dy) * 128 / r; a = a < 0 ? 0 : a > 256 ? 256 : a; }
            }
            if (outside) a = 256 - a;
            if (a) p[j * PW + i] = (scale32(p[j * PW + i], 256 - a) + scale32(c, a)) | 0xFF000000u;
        }
}
static void rrectSmall(u32 *p, int x, int y, int w, int h, int r, u32 c)
{
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++)
    {
        int dx = i < r ? r - i : i >= w - r ? i - (w - r) + 1 : 0, dy = j < r ? r - j : j >= h - r ? j - (h - r) + 1 : 0;
        if (dx * dx + dy * dy <= r * r + r || !dx || !dy) p[(y + j) * PW + x + i] = c;
    }
}
static int text(u32 *p, const Font *f, int x, int y, int sc, const char *t, u32 c)
{
    for (; *t; )
    {
        const Glyph *g = findGlyph(f, utf8Next(&t));
        if (!g) continue;
        for (int j = 0; j < f->h * sc; j++) for (int i = 0; i < g->w * sc; i++)
        {
            int X = x + g->ox * sc + i, Y = y + j;
            if (X < 0 || Y < 0 || X >= PW || Y >= PH) continue;
            // nội suy tuyến tính mặt nạ chữ để phóng to không bị răng cưa
            int fx = i * 256 / sc, fy = j * 256 / sc, ix = fx >> 8, iy = fy >> 8; fx &= 255; fy &= 255;
            const u8 *m = f->px + g->off;
#define M(a, b) ((a) < g->w && (b) < f->h ? m[(b) * g->w + (a)] : 0)
            int a = ((M(ix, iy) * (256 - fx) + M(ix + 1, iy) * fx) * (256 - fy) + (M(ix, iy + 1) * (256 - fx) + M(ix + 1, iy + 1) * fx) * fy) >> 16;
            if (a) p[Y * PW + X] = (scale32(p[Y * PW + X], 256 - a) + scale32(c, a)) | 0xFF000000u;
        }
        x += g->adv * sc;
    }
    return x;
}
static int stickerNamed(const u8 *px) { for (int i = 0; i < STICKER_COUNT; i++) if (sticker_px[i] == px) return i; return 0; }

void frameApply(int id, u32 *p)
{
    switch (id)
    {
    case FR_POLAROID:
        rrect(p, 28, 28, PW - 56, PH - 118, 4, 0xFFEEF6FA, true);
        break;
    case FR_FILM:
        rect(p, 0, 0, PW, 58, 0xFF14110F); rect(p, 0, PH - 58, PW, 58, 0xFF14110F);
        for (int i = 0; i < 13; i++)
        {
            rrectSmall(p, 12 + i * 49, 14, 28, 30, 6, 0xFFE6F0F5);
            rrectSmall(p, 12 + i * 49, PH - 44, 28, 30, 6, 0xFFE6F0F5);
        }
        break;
    case FR_HEART:
    {
        int h = stickerNamed(stk_heart_px);
        rrect(p, 34, 34, PW - 68, PH - 68, 40, 0xFFC9B0FF, true);
        for (int i = 0; i < 11; i++) { stickerBlit(p, h, 30 + i * 58, 17, .26f, 0, false); stickerBlit(p, h, 30 + i * 58, PH - 17, .26f, 0, false); }
        for (int i = 1; i < 8; i++) { stickerBlit(p, h, 17, 17 + i * 56, .26f, 0, false); stickerBlit(p, h, PW - 17, 17 + i * 56, .26f, 0, false); }
        break;
    }
    case FR_FLOWER:
    {
        int f = stickerNamed(stk_flower_px), b = stickerNamed(stk_butterfly_px);
        rrect(p, 16, 16, PW - 32, PH - 32, 26, 0xFF3CC8FF, true);
        static const s16 fl[][3] = { {40,44,115}, {128,34,70}, {34,130,75}, {600,436,115}, {508,448,70}, {606,350,75}, {196,28,45}, {28,196,45}, {444,452,45}, {612,284,45} };
        for (unsigned i = 0; i < sizeof(fl) / sizeof(fl[0]); i++) stickerBlit(p, f, fl[i][0], fl[i][1], fl[i][2] * .0097f, fl[i][2] * .0024f * (i & 1 ? -1 : 1), false);
        stickerBlit(p, b, 580, 62, .62f, .2f, false); stickerBlit(p, b, 60, 420, .55f, -.18f, false);
        break;
    }
    case FR_COMIC:
        rrect(p, 22, 22, PW - 44, PH - 44, 2, 0xFF20160F, true);
        rect(p, 0, 0, PW, 14, 0xFFFFFFFF); rect(p, 0, PH - 14, PW, 14, 0xFFFFFFFF);
        rect(p, 0, 0, 14, PH, 0xFFFFFFFF); rect(p, PW - 14, 0, 14, PH, 0xFFFFFFFF);
        stickerBlit(p, stickerNamed(stk_wow_px), 556, 82, 1.15f, .12f, false);
        break;
    case FR_REC:
    {
        const u32 w = 0xFFFFFFFF;
        for (int k = 0; k < 4; k++)
        {
            int x = k & 1 ? PW - 34 : 28, y = k & 2 ? PH - 34 : 28;
            rect(p, k & 1 ? x - 54 : x, y, 60, 6, w); rect(p, x, k & 2 ? y - 44 : y, 6, 50, w);
        }
        rect(p, PW / 2 - 14, PH / 2 - 1, 28, 3, w); rect(p, PW / 2 - 1, PH / 2 - 14, 3, 28, w);
        rrectSmall(p, 54, 54, 24, 24, 12, 0xFF3030FF);
        text(p, &font_m, 88, 42, 2, "REC", w);
        time_t t = time(NULL); struct tm *tm = localtime(&t); char s[48];
        snprintf(s, sizeof s, "%02d:%02d:%02d", tm->tm_hour, tm->tm_min, tm->tm_sec);
        text(p, &font_m, 54, PH - 96, 2, s, w);
        break;
    }
    case FR_DATE:
    {
        time_t t = time(NULL); struct tm *tm = localtime(&t); char s[48];
        snprintf(s, sizeof s, "%02d.%02d.%04d", tm->tm_mday, tm->tm_mon + 1, tm->tm_year + 1900);
        int x = PW - 28 - textW(&font_m, s) * 2;
        text(p, &font_m, x + 2, PH - 72, 2, s, 0xFF10203A);
        text(p, &font_m, x, PH - 74, 2, s, 0xFF2C96FF);
        break;
    }
    }
}
