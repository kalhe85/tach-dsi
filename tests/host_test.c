// Test lõi trên PC: mọi filter/khung/cọ/sticker, undo-redo, JPEG. Dùng: host_test <rgb 640x480 raw> <thư mục ra>
#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
u16 stubVram[2][256 * 256];
static u32 *cmpImg; static void rowBase(int y, u32 *d) { memcpy(d, cmpImg + y * PW, PW * 4); }
static void dump(const char *dir, const char *n, int i) { char p[256]; snprintf(p, 256, "%s/%s%02d.jpg", dir, n, i); assert(jpegWrite(p, 90, rowBase)); }
static u32 hash(const u32 *p) { u32 h = 2166136261u; for (int i = 0; i < PW * PH; i++) h = (h ^ p[i]) * 16777619u; return h; }
int main(int c, char **v)
{
    assert(c == 3); FILE *f = fopen(v[1], "rb"); assert(f);
    gfxInit(); filterInit(); assert(photoInit());
    for (int i = 0; i < PW * PH; i++) { u8 q[3]; assert(fread(q, 1, 3, f) == 3); imgOrig[i] = q[0] | q[1] << 8 | q[2] << 16 | 0xFF000000u; }
    fclose(f); cmpImg = imgBase;
    static u32 s[256 * 192], d[256 * 192];
    for (int i = 0; i < filterCount(); i++)
    {
        photoFilter = i; photoRebuildBase(); dump(v[2], "filter", i);
        for (int k = 0; k < PW * PH; k++) assert(imgBase[k] >> 24 == 255);
        filterApply(i, 128, s, d, 256, 192); filterApply(i, 256, s, d, 40, 30);
    }
    photoFilter = 0;
    for (int i = 0; i < frameCount(); i++) { photoFrame = i; photoRebuildBase(); dump(v[2], "frame", i); }
    photoFrame = 0; photoRebuildBase();
    // ---- cọ: vẽ sát/ngoài mép để ASan bắt tràn; undo hết phải về rỗng, redo hết phải y như cũ
    u32 empty = hash(imgOver), h[40]; int n = 0;
    for (int b = 0; b < BR_COUNT; b++) for (int z = 0; z < 3; z++)
    {
        int y = 30 + b * 70 + z * 20; strokeBegin(b, z, 0xFFFF7A2A + b * 0x20, 0, y);
        for (int x = 0; x <= 639; x += 13) strokeTo(x, y + (x / 40 & 1) * 26); 
        strokeTo(639, 479); strokeTo(639, 0); strokeEnd(); Rect r = strokeTick(); photoView(&bot, 208, 156, r); h[n++] = hash(imgOver);
    }
    Rect r; int k = n; while (undoHas(-1)) { assert(undoStep(-1, &r)); k--; if (k > 0) assert(hash(imgOver) == h[k - 1]); }
    if (k == 0) assert(hash(imgOver) == empty);
    printf("undo depth %d/%d\n", n - k, n);
    while (undoHas(1)) undoStep(1, &r);
    assert(hash(imgOver) == h[n - 1]);
    static u32 comp[PW * PH]; for (int y = 0; y < PH; y++) photoCompositeRow(y, comp + y * PW);
    cmpImg = comp; dump(v[2], "brush", 0);
    photoReset(); assert(hash(imgOver) == empty);
    for (int i = 0; i < STICKER_COUNT; i++) { stickerPick(i, 45 + i % 8 * 78, 60 + i / 8 * 118); stickerMul(.5f + (i % 5) * .1f, (i % 3 - 1) * .3f); stk.flip = i & 1; photoView(&bot, 208, 156, stickerRect()); stickerCommit(); }
    // phóng cực đại/thu cực tiểu ở góc
    for (int i = 0; i < 40; i++) { stickerPick(i % STICKER_COUNT, i & 1 ? 0 : PW, i & 2 ? 0 : PH); for (int j = 0; j < 30; j++) stickerMul(i & 4 ? 1.2f : .8f, .2f); photoView(&top, 256, 192, RECT_ALL); float hx, hy; stickerHandle(&hx, &hy); float a = stk.a, b = stk.b; stickerSetHandle(hx, hy); assert(a - stk.a < .01f && stk.a - a < .01f && b - stk.b < .01f && stk.b - b < .01f); if (i > 35) stickerCommit(); stk.on = false; }
    for (int y = 0; y < PH; y++) photoCompositeRow(y, comp + y * PW);
    dump(v[2], "sticker", 0); overlayClear(); assert(hash(imgOver) == empty); undoStep(-1, &r); assert(hash(imgOver) != empty);
    // YUV cực trị
    u16 *yuv = malloc(PW * PH * 2); for (int i = 0; i < PW * PH; i++) yuv[i] = rand(); photoFromYuv(yuv, imgOrig); free(yuv);
    puts("OK"); return 0;
}
