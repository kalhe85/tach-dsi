// Khai báo chung cho Tách!
#pragma once
#include <nds.h>
#include <stdbool.h>
#include "assets.h"

// ---------- Màn hình & UI (gfx.c) ----------
#define SW 256
#define SH 192
#define RGB24(r,g,b) ((u16)(((r)>>3)|(((g)>>3)<<5)|(((b)>>3)<<10)|0x8000))
#define C_BG    RGB24(255,246,230)
#define C_CARD  RGB24(255,255,255)
#define C_LINE  RGB24(236,220,196)
#define C_INK   RGB24(43,33,64)
#define C_DIM   RGB24(140,128,150)
#define C_RED   RGB24(255,92,92)
#define C_TEAL  RGB24(25,184,166)
#define C_YEL   RGB24(255,200,61)
#define C_WHITE RGB24(255,255,255)

typedef struct { u16 *px; u16 *vram; int d0, d1; } Screen;   // d0..d1: các dòng cần cập nhật
extern Screen top, bot;

void gfxInit(void);
void gfxFlush(void);                       // chép dòng bẩn ra VRAM
void gfxDirty(Screen *s, int y0, int y1);
void fillRect(Screen *s, int x, int y, int w, int h, u16 c);
void roundRect(Screen *s, int x, int y, int w, int h, int r, u16 c);
void disc(Screen *s, int cx, int cy, int r, u16 c);
void shade(Screen *s, int x, int y, int w, int h, int a32);   // làm tối vùng ảnh
void drawIcon(Screen *s, int icon, int x, int y, u16 c);
int  textW(const Font *f, const char *t);
void drawText(Screen *s, const Font *f, int x, int y, const char *t, u16 c);
void drawTextC(Screen *s, const Font *f, int cx, int y, const char *t, u16 c);
const Glyph *findGlyph(const Font *f, int cp);
int  utf8Next(const char **p);

// ---------- Ảnh (photo.c) ----------
// Điểm ảnh 32 bit 0xAABBGGRR; lớp vẽ dùng alpha nhân sẵn (premultiplied).
#define PW 640
#define PH 480
typedef struct { int x0, y0, x1, y1; } Rect;   // nửa mở [x0,x1)
extern const Rect RECT_NONE, RECT_ALL;
static inline bool rectEmpty(Rect r) { return r.x0 >= r.x1 || r.y0 >= r.y1; }
Rect rectUnion(Rect a, Rect b);
Rect rectClip(Rect a);

extern u32 *imgOrig, *imgBase, *imgOver, *imgPrev;
extern int photoFilter, photoAmount, photoFrame;
extern bool photoUnsaved;

static inline u32 scale32(u32 c, u32 a)        // c * a/256 cho cả 4 kênh (a: 0..256)
{
    u32 rb = ((c & 0xFF00FF) * a >> 8) & 0xFF00FF;
    u32 ag = ((c >> 8) & 0xFF00FF) * a & 0xFF00FF00;
    return rb | ag;
}
static inline u32 over32(u32 s, u32 d)         // s (premultiplied) đè lên d
{
    u32 a = s >> 24;
    if (a == 255) return s;
    if (a == 0) return d;
    return s + scale32(d, 256 - a - (a >> 7));
}

bool photoInit(void);
void photoReset(void);                         // ảnh gốc mới -> xoá lớp vẽ, undo
void photoRebuildBase(void);                   // gốc -> bộ lọc -> khung
void photoCompositeRow(int y, u32 *dst);
void photoView(Screen *s, int vw, int vh, Rect dirty);   // vẽ ảnh thu nhỏ ở góc (0,0)
void photoFromYuv(const u16 *yuv, u32 *dst);
void undoPush(Rect r);
bool undoStep(int dir, Rect *changed);         // -1 undo, +1 redo
bool undoHas(int dir);
void overlayClear(void);

// ---------- Bộ lọc (filters.c) ----------
int  filterCount(void);
const char *filterName(int id);
void filterInit(void);
void filterApply(int id, int amount, const u32 *src, u32 *dst, int w, int h);

// ---------- Cọ & sticker (draw.c) ----------
enum { BR_PEN, BR_NEON, BR_MARK, BR_RAINBOW, BR_SPRAY, BR_ERASER, BR_COUNT };
void strokeBegin(int brush, int size, u32 color, int x, int y);
void strokeTo(int x, int y);
Rect strokeTick(void);                         // vùng vừa đổi kể từ lần gọi trước
void strokeEnd(void);

typedef struct { bool on; int id; float cx, cy, a, b; bool flip; } Sticker;
extern Sticker stk;
void stickerPick(int id, float cx, float cy);
void stickerMul(float ca, float cb);           // nhân phức: xoay + phóng
void stickerSetHandle(float hx, float hy);
void stickerHandle(float *hx, float *hy);
Rect stickerRect(void);
bool stickerHit(float x, float y);
void stickerCommit(void);
void stickerOverView(u16 *px, int vw, Rect clip);
void stickerThumb(Screen *s, int id, int x, int y);
void stickerBlit(u32 *img, int id, float cx, float cy, float a, float b, bool flip);

// ---------- Khung (frames.c) ----------
int  frameCount(void);
const char *frameName(int id);
void frameApply(int id, u32 *img);

// ---------- Camera (cam.c) ----------
bool camInit(void);
bool camSelect(CameraDevice d);
void camOff(void);
u16 *camPoll(void);                            // khung xem trước mới 256x192 hoặc NULL
bool camCapture(u16 *yuv);                     // 640x480 YUV422

// ---------- Lưu trữ (storage.c / jpeg.c) ----------
bool jpegWrite(const char *path, int quality, void (*row)(int y, u32 *dst));
bool storeInit(void);
bool storeReady(void);
bool storeSave(char *nameOut, int nameLen);
int  storeScan(void);
const char *storeName(int i);
bool storeMine(int i);
bool storeLoad(int i);
bool storeDelete(int i);
