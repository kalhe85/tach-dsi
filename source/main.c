// Tách! — máy ảnh sáng tạo cho Nintendo DSi. Giao diện và luồng chính.
#include "app.h"
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { ST_CAMERA, ST_EDIT, ST_GALLERY } State;
static State state; static bool ui = true;       // ui: cần vẽ lại màn dưới
static u32 kDown, kRep; static touchPosition tp; static bool pen, penDown, penUp; static int tx, ty;

// ---------------- Âm thanh ----------------
static int sfxId = -1, sfxT;
static void sfx(int freq, int frames) { if (sfxId >= 0) soundKill(sfxId); sfxId = soundPlayPSG(DutyCycle_25, freq, 40, 64); sfxT = frames; }
static void sfxShutter(void) { if (sfxId >= 0) soundKill(sfxId); sfxId = soundPlayNoise(9000, 90, 64); sfxT = 4; }

// ---------------- Vùng bấm ----------------
typedef struct { s16 x, y, w, h, id; } Hot;
static Hot hot[40]; static int nhot;
static void hotAdd(int id, int x, int y, int w, int h) { if (nhot < 40) hot[nhot++] = (Hot){ x, y, w, h, id }; }
static int hotHit(int x, int y)
{
    for (int i = nhot - 1; i >= 0; i--)
        if (x >= hot[i].x && y >= hot[i].y && x < hot[i].x + hot[i].w && y < hot[i].y + hot[i].h) return hot[i].id;
    return 0;
}
enum { B_NONE, B_SWAP, B_SHUTTER, B_TIMER, B_FPREV, B_FNEXT, B_GALLERY, B_MODE0, B_MODE1, B_MODE2,
       B_TOOL0 = 20, B_UNDO = 24, B_SAVE, B_CLOSE, B_PREV = 30, B_NEXT, B_ITEM0 = 40,
       B_BRUSH0 = 50, B_SIZE0 = 60, B_COLOR0 = 70, B_CLEAR = 90, B_REDO,
       B_SDEL = 100, B_SFLIP, B_SMINUS, B_SPLUS, B_SROTL, B_SROTR, B_SOK,
       B_GPREV = 110, B_GNEXT, B_GEDIT, B_GDEL, B_GBACK, B_YES = 120, B_NO };

// ---------------- Khung hình & nhập liệu ----------------
volatile u32 alive;                             // đếm khung hình, test tự động dùng để biết app còn sống
static void frame(void)
{
    alive++;
    swiWaitForVBlank();
    gfxFlush();
    if (sfxT && !--sfxT) { soundKill(sfxId); sfxId = -1; }
    scanKeys();
    kDown = keysDown(); kRep = keysDownRepeat();
    bool was = pen;
    pen = (keysHeld() & KEY_TOUCH) != 0;
    penDown = pen && !was; penUp = !pen && was;
    if (pen) { touchRead(&tp); if (tp.px || tp.py) { tx = tp.px; ty = tp.py; } }
}

static char toast[64]; static int toastT;
static void say(const char *t) { snprintf(toast, sizeof toast, "%s", t); toastT = 80; ui = true; }

static void pill(int cx, int y, const char *t, u16 bg, u16 fg)
{
    int w = textW(&font_s, t) + 18;
    roundRect(&bot, cx - w / 2, y, w, 21, 10, bg);
    drawTextC(&bot, &font_s, cx, y + 1, t, fg);
}

static void busy(const char *t)
{
    pill(state == ST_EDIT ? 104 : 128, 70, t, C_INK, C_WHITE);
    gfxFlush();
}

static bool confirm(const char *l1, const char *l2, const char *yes, const char *no)
{
    shade(&bot, 0, 0, SW, SH, 16);
    roundRect(&bot, 18, 38, 220, 112, 14, C_CARD);
    drawTextC(&bot, &font_m, 128, 48, l1, C_INK);
    drawTextC(&bot, &font_s, 128, 76, l2, C_DIM);
    nhot = 0;
    roundRect(&bot, 30, 106, 94, 32, 12, C_RED);  drawTextC(&bot, &font_s, 77, 112, yes, C_WHITE); hotAdd(B_YES, 24, 100, 104, 46);
    roundRect(&bot, 132, 106, 94, 32, 12, C_LINE); drawTextC(&bot, &font_s, 179, 112, no, C_INK);  hotAdd(B_NO, 128, 100, 104, 46);
    ui = true;
    for (;;)
    {
        frame();
        int h = penDown ? hotHit(tx, ty) : 0;
        if (h == B_YES || (kDown & KEY_A)) { sfx(900, 3); return true; }
        if (h == B_NO || (kDown & KEY_B)) { sfx(600, 3); return false; }
    }
}

// ======================= MÁY ẢNH =======================
static CameraDevice cam = CAMERA_OUTER;
enum { M_SINGLE, M_PIP, M_SPLIT };
static int mode, timerIdx, countdown, camFilter;     // countdown tính bằng khung hình
static bool second;                                  // đang chờ tấm thứ hai (chế độ 2 camera)
static u32 frozen[SW * SH], live[SW * SH], work[SW * SH];
static u32 *shotA;                                   // tấm thứ nhất 640x480
static const int TIMER[3] = { 0, 3, 10 };

// Ghép 2 ảnh cùng kích thước w*h: a = tấm 1, b = tấm 2 (NULL: ô trống giữ chỗ)
static void compose(const u32 *a, const u32 *b, u32 *d, int w, int h)
{
    if (mode == M_SPLIT)
    {
        int half = w / 2, q = w / 4, bar = w / 160;
        for (int y = 0; y < h; y++)
        {
            const u32 *pa = a + y * w + q, *pb = b ? b + y * w + q : NULL; u32 *o = d + y * w;
            memcpy(o, pa, half * 4);
            if (pb) memcpy(o + half, pb, half * 4); else for (int x = half; x < w; x++) o[x] = 0xFF40212B;
            for (int x = half - bar; x < half + bar; x++) o[x] = 0xFFFFFFFF;
        }
        return;
    }
    if (d != a) memcpy(d, a, w * h * 4);
    int iw = w * 36 / 100, ih = h * 36 / 100, m = w / 28, bd = w / 80, r = w / 22;
    int x0 = w - m - iw, y0 = h - m - ih;
    for (int y = -bd; y < ih + bd; y++)
        for (int x = -bd; x < iw + bd; x++)
        {
            // khoảng cách tới góc bo: ngoài -> bỏ, giữa -> viền trắng, trong -> ảnh 2
            int dx = x < r - bd ? r - bd - x : x >= iw + bd - r ? x - (iw + bd - r) + 1 : 0;
            int dy = y < r - bd ? r - bd - y : y >= ih + bd - r ? y - (ih + bd - r) + 1 : 0;
            int d2 = dx && dy ? dx * dx + dy * dy : 0;
            if (d2 > r * r) continue;
            bool rim = x < 0 || y < 0 || x >= iw || y >= ih || d2 > (r - bd) * (r - bd);
            d[(y0 + y) * w + x0 + x] = rim ? 0xFFFFFFFF : b ? b[(y * h / ih) * w + x * w / iw] : 0xFF40212B;
        }
}

static void camUi(void)
{
    static const char *const MN[3] = { "Đơn", "Lồng", "Ghép" };
    static const int MI[3] = { ICON_SINGLE, ICON_PIP, ICON_SPLIT };
    nhot = 0;
    fillRect(&bot, 0, 0, SW, SH, C_BG);
    // chế độ
    roundRect(&bot, 8, 7, 240, 32, 12, C_LINE);
    for (int i = 0; i < 3; i++)
    {
        int x = 10 + i * 79; bool on = i == mode;
        if (on) roundRect(&bot, x, 9, 78, 28, 10, C_CARD);
        int w = ICON_SIZE + 5 + textW(&font_s, MN[i]);
        drawIcon(&bot, MI[i], x + (78 - w) / 2, 13, on ? C_RED : C_DIM);
        drawText(&bot, &font_s, x + (78 - w) / 2 + ICON_SIZE + 5, 13, MN[i], on ? C_INK : C_DIM);
        hotAdd(B_MODE0 + i, x, 2, 79, 40);
    }
    // nút chụp
    disc(&bot, 128, 95, 45, C_LINE); disc(&bot, 128, 95, 41, C_CARD); disc(&bot, 128, 95, 35, countdown ? C_YEL : C_RED);
    if (second) drawTextC(&bot, &font_m, 128, 83, "2/2", C_WHITE);
    else if (mode != M_SINGLE) drawTextC(&bot, &font_m, 128, 83, "1/2", C_WHITE);
    else drawIcon(&bot, ICON_CAMERA, 118, 85, C_WHITE);
    hotAdd(B_SHUTTER, 82, 48, 92, 94);
    // đổi camera
    roundRect(&bot, 10, 62, 62, 66, 14, C_CARD); drawIcon(&bot, ICON_SWAP, 31, 73, C_TEAL);
    drawTextC(&bot, &font_s, 41, 100, cam == CAMERA_OUTER ? "Sau" : "Trước", C_INK); hotAdd(B_SWAP, 4, 52, 76, 84);
    // hẹn giờ
    static const char *const TN[3] = { "Tắt", "3 giây", "10 giây" };
    roundRect(&bot, 184, 62, 62, 66, 14, C_CARD); drawIcon(&bot, ICON_TIMER, 205, 73, timerIdx ? C_RED : C_DIM);
    drawTextC(&bot, &font_s, 215, 100, TN[timerIdx], C_INK); hotAdd(B_TIMER, 176, 52, 76, 84);
    // bộ lọc
    roundRect(&bot, 8, 152, 186, 32, 12, C_CARD);
    drawIcon(&bot, ICON_LEFT, 14, 158, C_INK); drawIcon(&bot, ICON_RIGHT, 168, 158, C_INK);
    drawTextC(&bot, &font_s, 101, 158, filterName(camFilter), camFilter ? C_RED : C_INK);
    hotAdd(B_FPREV, 0, 146, 100, 46); hotAdd(B_FNEXT, 100, 146, 98, 46);
    // thư viện
    roundRect(&bot, 202, 152, 46, 32, 12, C_INK); drawIcon(&bot, ICON_GALLERY, 215, 158, C_WHITE); hotAdd(B_GALLERY, 198, 146, 58, 46);
    if (toastT) pill(128, 128, toast, C_INK, C_WHITE);
}

static void drawPreview(const u16 *raw)
{
    if (raw)
        for (int i = 0; i < SW * SH; i++)
        {
            u32 c = raw[i], r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
            live[i] = (r << 3 | r >> 2) | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2) << 16 | 0xFF000000u;
        }
    const u32 *src = live;
    static u32 comp[SW * SH];
    if (mode != M_SINGLE) { if (second) compose(frozen, live, comp, SW, SH); else compose(live, NULL, comp, SW, SH); src = comp; }
    if (camFilter) { filterApply(camFilter, 256, src, work, SW, SH); src = work; }
    for (int i = 0; i < SW * SH; i++) { u32 c = src[i]; top.px[i] = (c >> 3 & 31) | (c >> 6 & 0x3E0) | (c >> 9 & 0x7C00) | 0x8000; }
    if (countdown)
    {
        char s[12]; snprintf(s, sizeof s, "%d", (countdown + 59) / 60);
        drawTextC(&top, &font_xl, 132, 64, s, C_INK); drawTextC(&top, &font_xl, 128, 60, s, C_WHITE);
    }
    gfxDirty(&top, 0, SH);
}

static void enterCamera(void);
static void enterEdit(void);
static void enterGallery(void);

static void switchCam(CameraDevice d)
{
    cam = d;
    if (!camSelect(d)) say("Không bật được camera");
    ui = true;
}

static void cancelSecond(void) { second = false; free(shotA); shotA = NULL; ui = true; }

static void shoot(void)
{
    countdown = 0;
    u16 *yuv = (u16 *)imgPrev;                        // mượn đệm lớp vẽ, sẽ bị xoá ngay sau đó
    bool ok = camCapture(yuv);
    sfxShutter();
    fillRect(&top, 0, 0, SW, SH, C_WHITE); gfxFlush();
    if (!ok) { say("Chụp lỗi, thử lại nhé"); switchCam(cam); return; }
    if (mode == M_SINGLE) photoFromYuv(yuv, imgOrig);
    else if (!second)
    {
        if (!shotA) shotA = memalign(32, PW * PH * 4);
        if (!shotA) { say("Hết bộ nhớ"); switchCam(cam); return; }
        photoFromYuv(yuv, shotA);
        for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) frozen[y * SW + x] = shotA[(y * 5 / 2) * PW + x * 5 / 2];
        second = true;
        switchCam(cam == CAMERA_OUTER ? CAMERA_INNER : CAMERA_OUTER);   // tự chuyển sang camera còn lại
        say(cam == CAMERA_INNER ? "Giờ tới camera trước!" : "Giờ tới camera sau!");
        return;
    }
    else
    {
        photoFromYuv(yuv, imgBase);
        compose(shotA, imgBase, imgOrig, PW, PH);
        cancelSecond();
        cam = cam == CAMERA_OUTER ? CAMERA_INNER : CAMERA_OUTER;        // lần sau bắt đầu như cũ
    }
    camOff();
    photoFilter = camFilter; photoAmount = 256; photoFrame = 0; photoUnsaved = true;
    photoReset();
    enterEdit();
}

static void trigger(void)
{
    if (countdown) { countdown = 0; ui = true; return; }
    if (TIMER[timerIdx]) { countdown = TIMER[timerIdx] * 60; ui = true; } else shoot();
}

static void tickCamera(void)
{
    if (countdown)
    {
        if (countdown % 60 == 0) sfx(1000, 4);
        if (!--countdown) { shoot(); return; }
    }
    u16 *raw = camPoll();
    if (raw) drawPreview(raw);
    int h = penDown ? hotHit(tx, ty) : 0, nf = filterCount();
    if (h && h != B_SHUTTER) sfx(800, 2);
    if (h == B_SHUTTER || (kDown & (KEY_A | KEY_L | KEY_R))) { trigger(); return; }
    if ((h == B_SWAP || (kDown & KEY_X)) && !second) switchCam(cam == CAMERA_OUTER ? CAMERA_INNER : CAMERA_OUTER);
    if (h == B_TIMER || (kDown & KEY_Y)) { timerIdx = (timerIdx + 1) % 3; countdown = 0; ui = true; }
    if (h == B_FPREV || (kRep & KEY_LEFT)) { camFilter = (camFilter + nf - 1) % nf; ui = true; }
    if (h == B_FNEXT || (kRep & KEY_RIGHT)) { camFilter = (camFilter + 1) % nf; ui = true; }
    int m = h >= B_MODE0 && h <= B_MODE2 ? h - B_MODE0 : (kDown & KEY_SELECT) ? (mode + 1) % 3 : -1;
    if (m >= 0)
    {
        if (second) cancelSecond();
        mode = m; countdown = 0; ui = true;
    }
    if ((kDown & KEY_B) && second) { cancelSecond(); switchCam(cam == CAMERA_OUTER ? CAMERA_INNER : CAMERA_OUTER); }
    if (h == B_GALLERY || (kDown & KEY_START)) { if (second) cancelSecond(); countdown = 0; enterGallery(); return; }
    if (ui) { ui = false; camUi(); }
}

static void enterCamera(void) { state = ST_CAMERA; ui = true; switchCam(cam); }

// ======================= CHỈNH ẢNH =======================
#define VW 208
#define VH 156
enum { T_FILTER, T_DRAW, T_STICKER, T_FRAME };
static int tool, page[4], brush, bsize = 1, colorIdx;
static const u32 PAL[13] = { 0xFF5C5CFF, 0xFF2C96FF, 0xFF3DC8FF, 0xFF6AC34C, 0xFFA6B819, 0xFFFFA84A, 0xFFF65C8B, 0xFFB18FFF, 0xFF3B5A8A, 0xFFFFFFFF, 0xFFA8A0A0, 0xFF40212B, 0xFF000000 };
static u16 fThumb[32][40 * 30]; static u16 frThumb[8][40 * 30];
static bool drawing; static enum { G_NONE, G_MOVE, G_HANDLE } grab; static float gx, gy;

static u16 to555(u32 c) { return (c >> 3 & 31) | (c >> 6 & 0x3E0) | (c >> 9 & 0x7C00) | 0x8000; }

static void redraw(Rect r)
{
    photoView(&top, SW, SH, r);
    photoView(&bot, VW, VH, r);
    if (stk.on)
    {   // tay nắm xoay/phóng, chỉ hiện ở màn dưới
        float hx, hy; stickerHandle(&hx, &hy);
        int x = (int)(hx * VW / PW), y = (int)(hy * VH / PH);
        x = x < 7 ? 7 : x > VW - 8 ? VW - 8 : x; y = y < 7 ? 7 : y > VH - 8 ? VH - 8 : y;
        disc(&bot, x, y, 7, C_INK); disc(&bot, x, y, 5, C_YEL);
    }
}

static void makeFilterThumbs(void)
{
    static u32 a[40 * 30], b[40 * 30];
    for (int y = 0; y < 30; y++) for (int x = 0; x < 40; x++)
    {
        u32 rb = 0, g = 0;
        for (int k = 0; k < 16; k++) { u32 c = imgOrig[(y * 16 + (k >> 2) * 4) * PW + x * 16 + (k & 3) * 4]; rb += c & 0xFF00FF; g += c >> 8 & 0xFF; }
        a[y * 40 + x] = (rb >> 4 & 0xFF00FF) | g >> 4 << 8 | 0xFF000000u;
    }
    for (int f = 0; f < filterCount(); f++) { filterApply(f, 256, a, b, 40, 30); for (int i = 0; i < 1200; i++) fThumb[f][i] = to555(b[i]); }
}

static void makeFrameThumbs(void)                      // một lần lúc khởi động
{
    for (int f = 0; f < frameCount(); f++)
    {
        for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) imgBase[y * PW + x] = 0xFFB48C64 + ((y >> 4) * 0x00010101);
        frameApply(f, imgBase);
        for (int y = 0; y < 30; y++) for (int x = 0; x < 40; x++)
        {
            u32 rb = 0, g = 0;
            for (int k = 0; k < 16; k++) { u32 c = imgBase[(y * 16 + (k >> 2) * 4) * PW + x * 16 + (k & 3) * 4]; rb += c & 0xFF00FF; g += c >> 8 & 0xFF; }
            frThumb[f][y * 40 + x] = to555((rb >> 4 & 0xFF00FF) | g >> 4 << 8);
        }
    }
}

static int perPage(void) { return tool == T_STICKER ? 5 : 4; }
static int itemCount(void) { return tool == T_STICKER ? STICKER_COUNT : tool == T_FRAME ? frameCount() : filterCount(); }

static void editUi(void)
{
    static const int TI[7] = { ICON_FILTER, ICON_PEN, ICON_STICKER, ICON_FRAME, ICON_UNDO, ICON_SAVE, ICON_CLOSE };
    nhot = 0;
    fillRect(&bot, VW, 0, SW - VW, SH, C_BG);
    fillRect(&bot, 0, VH, VW, SH - VH, C_BG);
    for (int i = 0; i < 7; i++)
    {
        int y = 2 + i * 27, id = i < 4 ? B_TOOL0 + i : B_UNDO + i - 4;
        bool on = i < 4 && tool == i;
        u16 bg = on ? C_RED : i == 5 ? C_TEAL : C_CARD, fg = on || i == 5 ? C_WHITE : i == 4 && !undoHas(-1) ? C_LINE : C_INK;
        roundRect(&bot, VW + 5, y, 38, 25, 9, bg);
        drawIcon(&bot, TI[i], VW + 14, y + 3, fg);
        hotAdd(id, VW, y - 1, SW - VW, 27);
    }
    if (tool == T_DRAW)
    {
        static const int BI[BR_COUNT] = { ICON_PEN, ICON_NEON, ICON_MINUS, ICON_RAINBOW, ICON_SPRAY, ICON_ERASER };
        for (int i = 0; i < BR_COUNT; i++)
        {
            int x = i * 22;
            if (i == brush) roundRect(&bot, x + 1, VH + 1, 20, 19, 6, C_INK);
            drawIcon(&bot, BI[i], x + 1, VH, i == brush ? C_WHITE : C_INK); hotAdd(B_BRUSH0 + i, x, VH, 22, 21);
        }
        for (int i = 0; i < 3; i++)
        {
            int x = 134 + i * 17;
            if (i == bsize) roundRect(&bot, x, VH + 1, 17, 19, 6, C_LINE);
            disc(&bot, x + 8, VH + 10, 2 + i * 2, C_INK); hotAdd(B_SIZE0 + i, x, VH, 17, 21);
        }
        drawIcon(&bot, ICON_TRASH, 187, VH, C_RED); hotAdd(B_CLEAR, 185, VH, 23, 21);
        for (int i = 0; i < 13; i++)
        {
            int x = i * 16;
            if (i == colorIdx) roundRect(&bot, x, VH + 21, 16, 15, 5, C_INK);
            roundRect(&bot, x + 2, VH + 23, 12, 11, 3, C_LINE); roundRect(&bot, x + (i == colorIdx ? 2 : 1), VH + (i == colorIdx ? 23 : 22), i == colorIdx ? 12 : 14, i == colorIdx ? 11 : 13, 4, to555(PAL[i]));
            hotAdd(B_COLOR0 + i, x, VH + 21, 16, 15);
        }
        // các bút màu trắng cần viền mới thấy trên nền sáng
        if (colorIdx != 9) { roundRect(&bot, 145, VH + 22, 14, 13, 4, C_DIM); roundRect(&bot, 146, VH + 23, 12, 11, 3, C_WHITE); }
    }
    else if (tool == T_STICKER && stk.on)
    {
        static const int SI[7] = { ICON_TRASH, ICON_FLIP, ICON_MINUS, ICON_PLUS, ICON_ROTL, ICON_ROTR, ICON_CHECK };
        for (int i = 0; i < 7; i++)
        {
            int x = 2 + i * 29; roundRect(&bot, x + 1, VH + 4, 27, 28, 9, i == 6 ? C_TEAL : C_CARD);
            drawIcon(&bot, SI[i], x + 4, VH + 8, i == 6 ? C_WHITE : i == 0 ? C_RED : C_INK); hotAdd(B_SDEL + i, x, VH, 29, 36);
        }
    }
    else
    {
        int pp = perPage(), n = itemCount(), pages = (n + pp - 1) / pp, p = page[tool], sel = tool == T_FILTER ? photoFilter : tool == T_FRAME ? photoFrame : -1;
        drawIcon(&bot, ICON_LEFT, -2, VH + 8, p > 0 ? C_INK : C_LINE); hotAdd(B_PREV, 0, VH, 18, 36);
        drawIcon(&bot, ICON_RIGHT, 190, VH + 8, p < pages - 1 ? C_INK : C_LINE); hotAdd(B_NEXT, 190, VH, 18, 36);
        for (int i = 0; i < pp && p * pp + i < n; i++)
        {
            int k = p * pp + i, w = tool == T_STICKER ? 34 : 43, x = 18 + i * w;
            hotAdd(B_ITEM0 + i, x, VH, w, 36);
            if (tool == T_STICKER) { roundRect(&bot, x + 1, VH + 2, 32, 32, 8, C_LINE); stickerThumb(&bot, k, x + 1, VH + 2); continue; }
            if (k == sel) roundRect(&bot, x, VH + 1, 43, 34, 4, C_RED);
            const u16 *t = tool == T_FILTER ? fThumb[k] : frThumb[k];
            for (int y = 0; y < 30; y++) memcpy(&bot.px[(VH + 3 + y) * SW + x + 2], t + y * 40, 78);
        }
    }
    gfxDirty(&bot, 0, SH);
}

static void showToast(void)
{   // thông báo nằm đè lên ảnh; khi tắt chỉ cần vẽ lại ảnh ở đó
    static int shown;
    if (toastT > 0)
    {
        if (toastT == 80) { if (shown) photoView(&bot, VW, VH, RECT_ALL); pill(VW / 2, VH - 27, toast, C_INK, C_WHITE); shown = 1; }
        if (!--toastT) { redraw((Rect){ 0, 360, PW, PH }); shown = 0; }
    }
}

static void applyBase(void) { busy("Đang xử lý…"); photoRebuildBase(); photoUnsaved = true; redraw(RECT_ALL); ui = true; }

static void setItem(int k)
{
    int n = itemCount(); k = (k + n) % n;
    if (tool == T_FILTER) { photoFilter = k; photoAmount = 256; applyBase(); say(filterName(k)); }
    else if (tool == T_FRAME) { photoFrame = k; applyBase(); say(frameName(k)); }
    page[tool] = k / perPage();
}

static void enterEdit(void)
{
    state = ST_EDIT; ui = true; tool = T_FILTER; page[T_FILTER] = photoFilter / 4; page[T_FRAME] = 0; drawing = false; grab = G_NONE; toastT = 0;
    makeFilterThumbs();
    photoRebuildBase();
    redraw(RECT_ALL);
}

static void commitSticker(void)
{
    if (!stk.on) return;
    Rect r = stickerRect();
    stickerCommit(); redraw(r); ui = true;
}

static bool doSave(void)
{
    commitSticker();
    if (!storeReady()) { say("Không thấy thẻ SD"); return false; }
    busy("Đang lưu…");
    char name[16]; bool ok = storeSave(name, sizeof name);
    redraw(RECT_ALL);
    if (ok) { char m[40]; snprintf(m, sizeof m, "Đã lưu %s", name); photoUnsaved = false; sfx(1300, 5); say(m); }
    else say("Lưu lỗi (thẻ đầy/khoá?)");
    return ok;
}

static void setTool(int t)
{
    static const char *const N[4] = { "Bộ lọc", "Vẽ", "Sticker", "Khung" };
    commitSticker();
    tool = t; say(N[t]);
}

static void doUndo(int dir)
{
    if (stk.on && dir < 0) { Rect r = stickerRect(); stk.on = false; redraw(r); ui = true; return; }
    Rect r;
    if (undoStep(dir, &r)) { redraw(r); ui = true; } else say(dir < 0 ? "Hết bước để hoàn tác" : "Hết bước để làm lại");
}

static void tickEdit(void)
{
    int px = tx * PW / VW, py = ty * PH / VH;
    bool inView = tx < VW && ty < VH;
    Rect before = stickerRect(); bool moved = false;

    // --- đang vẽ dở thì chỉ xử lý nét ---
    if (drawing)
    {
        if (pen) { strokeTo(px, py); Rect r = strokeTick(); if (!rectEmpty(r)) redraw(r); }
        else { strokeEnd(); redraw(strokeTick()); drawing = false; ui = true; }
        goto done;
    }
    if (grab != G_NONE)
    {
        if (!pen) grab = G_NONE;
        else if (grab == G_MOVE) { stk.cx = px + gx; stk.cy = py + gy; moved = true; }
        else { stickerSetHandle(px + gx, py + gy); moved = true; }
        if (moved)
        {   // giữ tâm sticker trong ảnh để không bị lạc mất
            stk.cx = stk.cx < 0 ? 0 : stk.cx > PW ? PW : stk.cx; stk.cy = stk.cy < 0 ? 0 : stk.cy > PH ? PH : stk.cy;
        }
        goto stickerDone;
    }
    if (penDown && inView)
    {
        if (tool == T_DRAW) { strokeBegin(brush, bsize, PAL[colorIdx], px, py); redraw(strokeTick()); drawing = true; }
        else if (tool == T_STICKER && stk.on)
        {
            float hx, hy; stickerHandle(&hx, &hy);
            float vx = hx < 22 ? 22 : hx > PW - 24 ? PW - 24 : hx, vy = hy < 22 ? 22 : hy > PH - 24 ? PH - 24 : hy;
            if (fabsf(px - vx) < 42 && fabsf(py - vy) < 42) { grab = G_HANDLE; gx = hx - px; gy = hy - py; }
            else if (stickerHit(px, py)) { grab = G_MOVE; gx = stk.cx - px; gy = stk.cy - py; }
            else { commitSticker(); sfx(1000, 3); }           // chạm ra ngoài = dán
        }
        goto done;
    }

    int h = penDown ? hotHit(tx, ty) : 0;
    if (h) sfx(800, 2);
    if (h >= B_TOOL0 && h < B_TOOL0 + 4) setTool(h - B_TOOL0);
    else if (h == B_UNDO || (kDown & KEY_L)) doUndo(-1);
    else if (kDown & KEY_R) doUndo(1);
    else if (h == B_SAVE || (kDown & KEY_START)) doSave();
    else if (h == B_CLOSE || ((kDown & KEY_B) && !stk.on))
    {
        commitSticker();
        if (!photoUnsaved || confirm("Bỏ ảnh này?", "Những gì chưa lưu sẽ mất", "Bỏ ảnh", "Ở lại")) { toastT = 0; enterCamera(); return; }
        redraw(RECT_ALL);
    }
    else if (h >= B_BRUSH0 && h < B_BRUSH0 + BR_COUNT)
    {
        static const char *const N[BR_COUNT] = { "Bút", "Neon", "Dạ quang", "Cầu vồng", "Phun sơn", "Tẩy" };
        brush = h - B_BRUSH0; say(N[brush]);
    }
    else if (h >= B_SIZE0 && h < B_SIZE0 + 3) { bsize = h - B_SIZE0; ui = true; }
    else if (h >= B_COLOR0 && h < B_COLOR0 + 13) { colorIdx = h - B_COLOR0; ui = true; }
    else if (h == B_CLEAR) { overlayClear(); redraw(RECT_ALL); say("Đã xoá hết nét vẽ (L: hoàn tác)"); }
    else if (h == B_PREV || h == B_NEXT)
    {
        int pages = (itemCount() + perPage() - 1) / perPage(); page[tool] = (page[tool] + (h == B_NEXT ? 1 : pages - 1)) % pages; ui = true;
    }
    else if (h >= B_ITEM0 && h < B_ITEM0 + 5)
    {
        int k = page[tool] * perPage() + h - B_ITEM0;
        if (tool == T_STICKER) { stickerPick(k, PW / 2, PH / 2); moved = true; ui = true; } else setItem(k);
    }
    else if (tool == T_FILTER || tool == T_FRAME)
    {
        if (kDown & (KEY_LEFT | KEY_RIGHT)) setItem((tool == T_FILTER ? photoFilter : photoFrame) + (kDown & KEY_RIGHT ? 1 : -1));
        else if (tool == T_FILTER && photoFilter && (kDown & (KEY_UP | KEY_DOWN)))
        {
            int a = photoAmount + (kDown & KEY_UP ? 64 : -64);
            if (a >= 64 && a <= 256) { photoAmount = a; applyBase(); }
            char m[24]; snprintf(m, sizeof m, "Độ đậm %d%%", photoAmount * 100 / 256); say(m);
        }
    }

    if (stk.on)
    {
        if (h == B_SDEL || (kDown & KEY_B)) { stk.on = false; moved = true; ui = true; }
        else if (h == B_SFLIP || (kDown & KEY_X)) { stk.flip = !stk.flip; moved = true; }
        else if (h == B_SMINUS || (kRep & KEY_DOWN)) { stickerMul(0.88f, 0); moved = true; }
        else if (h == B_SPLUS || (kRep & KEY_UP)) { stickerMul(1.136f, 0); moved = true; }
        else if (h == B_SROTL || (kRep & KEY_LEFT)) { stickerMul(0.9659f, -0.2588f); moved = true; }
        else if (h == B_SROTR || (kRep & KEY_RIGHT)) { stickerMul(0.9659f, 0.2588f); moved = true; }
        else if (h == B_SOK || (kDown & KEY_A)) commitSticker();
        else if (kDown & KEY_Y)
        {   // đóng dấu: dán một bản rồi giữ sticker để dán tiếp
            Sticker s = stk; stickerCommit(); stk = s; stk.cx += 40; stk.cy += 24; moved = ui = true;
        }
    }
stickerDone:
    if (moved) redraw(rectUnion(before, stickerRect()));
done:
    if (ui && !drawing) { ui = false; editUi(); }
    showToast();
}

// ======================= THƯ VIỆN =======================
static int gi, gn; static bool gok;

static void galUi(void)
{
    nhot = 0;
    fillRect(&bot, 0, 0, SW, SH, C_BG);
    drawTextC(&bot, &font_m, 128, 6, "Thư viện", C_INK);
    roundRect(&bot, 8, 6, 40, 28, 10, C_CARD); drawIcon(&bot, ICON_CLOSE, 18, 10, C_INK); hotAdd(B_GBACK, 0, 0, 56, 42);
    if (!gn)
    {
        roundRect(&bot, 28, 62, 200, 84, 14, C_CARD); drawIcon(&bot, ICON_GALLERY, 118, 74, C_DIM);
        drawTextC(&bot, &font_s, 128, 98, storeReady() ? "Chưa có ảnh nào" : "Không thấy thẻ SD", C_INK);
        drawTextC(&bot, &font_s, 128, 118, storeReady() ? "Chụp một tấm đi!" : "Cắm thẻ rồi mở lại app", C_DIM);
        return;
    }
    char s[24]; snprintf(s, sizeof s, "%d / %d", gi + 1, gn);
    roundRect(&bot, 8, 48, 56, 76, 16, C_CARD); drawIcon(&bot, ICON_LEFT, 25, 76, C_INK); hotAdd(B_GPREV, 0, 42, 72, 90);
    roundRect(&bot, 192, 48, 56, 76, 16, C_CARD); drawIcon(&bot, ICON_RIGHT, 211, 76, C_INK); hotAdd(B_GNEXT, 184, 42, 72, 90);
    drawTextC(&bot, &font_m, 128, 58, s, C_INK);
    drawTextC(&bot, &font_s, 128, 86, storeName(gi), C_DIM);
    if (!gok) drawTextC(&bot, &font_s, 128, 106, "Không đọc được", C_RED);
    if (gok) { roundRect(&bot, 8, 142, 150, 38, 14, C_RED); drawIcon(&bot, ICON_PEN, 40, 151, C_WHITE); drawText(&bot, &font_s, 66, 151, "Sửa ảnh này", C_WHITE); hotAdd(B_GEDIT, 4, 136, 158, 52); }
    if (storeMine(gi)) { roundRect(&bot, 166, 142, 82, 38, 14, C_CARD); drawIcon(&bot, ICON_TRASH, 178, 151, C_RED); drawText(&bot, &font_s, 204, 151, "Xoá", C_INK); hotAdd(B_GDEL, 162, 136, 94, 52); }
    if (toastT) pill(128, 122, toast, C_INK, C_WHITE);
}

static void galShow(void)
{
    ui = true;
    if (!gn) { fillRect(&top, 0, 0, SW, SH, C_INK); drawIcon(&top, ICON_GALLERY, 118, 86, C_DIM); return; }
    galUi(); pill(128, 122, "Đang mở…", C_INK, C_WHITE); gfxFlush();
    photoFilter = 0; photoFrame = 0; photoAmount = 256;
    gok = storeLoad(gi);
    if (gok) { photoReset(); photoRebuildBase(); photoView(&top, SW, SH, RECT_ALL); photoUnsaved = false; }
    else fillRect(&top, 0, 0, SW, SH, C_INK);
}

static void enterGallery(void) { camOff(); state = ST_GALLERY; toastT = 0; gn = storeScan(); gi = 0; gok = false; galShow(); }

static void tickGallery(void)
{
    int h = penDown ? hotHit(tx, ty) : 0;
    if (h) sfx(800, 2);
    if (h == B_GBACK || (kDown & (KEY_B | KEY_START))) { enterCamera(); return; }
    if (gn)
    {
        if (h == B_GPREV || (kDown & KEY_LEFT)) { gi = (gi + gn - 1) % gn; galShow(); }
        else if (h == B_GNEXT || (kDown & KEY_RIGHT)) { gi = (gi + 1) % gn; galShow(); }
        else if (gok && (h == B_GEDIT || (kDown & KEY_A))) { enterEdit(); return; }
        else if (storeMine(gi) && (h == B_GDEL || (kDown & KEY_X)) && confirm("Xoá ảnh?", storeName(gi), "Xoá", "Giữ lại"))
        {
            if (storeDelete(gi)) { gn--; if (gi >= gn) gi = gn ? gn - 1 : 0; galShow(); }
            else say("Không xoá được");
        }
    }
    if (ui) { ui = false; galUi(); }
}

// ======================= KHỞI ĐỘNG =======================
static void message(const char *a, const char *b, const char *c)
{
    fillRect(&bot, 0, 0, SW, SH, C_BG);
    roundRect(&bot, 12, 36, 232, 120, 16, C_CARD);
    drawTextC(&bot, &font_m, 128, 50, a, C_RED); drawTextC(&bot, &font_s, 128, 86, b, C_INK); drawTextC(&bot, &font_s, 128, 108, c, C_INK);
}

static void splash(void)
{
    fillRect(&top, 0, 0, SW, SH, C_RED);
    roundRect(&top, 78, 44, 100, 70, 16, C_BG); roundRect(&top, 104, 34, 48, 24, 8, C_BG);
    disc(&top, 128, 80, 26, C_INK); disc(&top, 128, 80, 17, C_TEAL); disc(&top, 121, 73, 5, C_WHITE); disc(&top, 164, 58, 5, C_YEL);
    drawTextC(&top, &font_m, 128, 128, "Tách!", C_WHITE);
    drawTextC(&top, &font_s, 128, 154, "máy ảnh sáng tạo", C_BG);
    fillRect(&bot, 0, 0, SW, SH, C_BG); drawTextC(&bot, &font_s, 128, 86, "Đang khởi động…", C_DIM);
    gfxFlush();
}

int main(void)
{
    defaultExceptionHandler();                   // nếu lỗi sẽ hiện thông tin thay vì đứng im
    gfxInit(); splash();
    if (!isDSiMode())
    {
        message("Cần Nintendo DSi", "App dùng camera và RAM của DSi.", "Hãy chạy ở chế độ DSi mode.");
        for (;;) frame();
    }
    setCpuClock(true);
    soundEnable(); keysSetRepeat(20, 5);
    filterInit();
    if (!photoInit()) { message("Thiếu bộ nhớ", "Hãy khởi động lại máy", "rồi mở lại app."); for (;;) frame(); }
    storeInit();
    makeFrameThumbs();
    if (!camInit()) { message("Lỗi camera", "Không khởi động được camera.", "Tắt máy hẳn rồi thử lại."); for (;;) frame(); }
    if (!storeReady()) say("Không thấy thẻ SD: chưa lưu được ảnh");
    enterCamera();
    for (;;)
    {
        frame();
        if (state != ST_EDIT && toastT && !--toastT) ui = true;
        if (state == ST_CAMERA) tickCamera();
        else if (state == ST_EDIT) tickEdit();
        else tickGallery();
    }
}
