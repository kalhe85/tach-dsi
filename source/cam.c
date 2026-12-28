// Lớp mỏng trên driver camera của libnds: đệm đôi, phát hiện lỗi/treo và tự khởi động lại.
#include "app.h"
#define CH 1
static u16 pv[2][SW * SH] ALIGN(32);
static int cur; static bool running, ready; static int wait;
static CameraDevice dev = CAMERA_NONE;

static void halt(void) { REG_NDMA_CR(CH) = 0; cameraStopTransfer(); running = false; }

static void start(void)
{
    halt();
    DC_FlushRange(pv[cur], sizeof pv[0]);
    running = cameraStartTransfer(pv[cur], MCUREG_APT_SEQ_CMD_PREVIEW, CH);
    wait = 0;
}

bool camInit(void) { return isDSiMode() && (ready = cameraInit()); }

// Đợi lần truyền đang chạy kết thúc (có giới hạn) để không cắt ngang khung hình
static bool settle(int frames)
{
    while (ndmaBusy(CH))
    {
        if (frames-- <= 0 || (REG_CAM_CNT & CAM_CNT_TRANSFER_ERROR)) return false;
        swiWaitForVBlank();
    }
    return !(REG_CAM_CNT & CAM_CNT_TRANSFER_ERROR);
}

bool camSelect(CameraDevice d)
{
    if (!ready) return false;
    if (running) settle(30);
    halt();
    if (!cameraSelect(d)) return false;
    dev = d;
    if (d != CAMERA_NONE) start();
    return true;
}

void camOff(void) { if (dev != CAMERA_NONE) camSelect(CAMERA_NONE); }

u16 *camPoll(void)
{
    if (dev == CAMERA_NONE) return NULL;
    if (!running) { start(); return NULL; }
    if ((REG_CAM_CNT & CAM_CNT_TRANSFER_ERROR) || ++wait > 90) { start(); return NULL; }
    if (ndmaBusy(CH)) return NULL;
    u16 *done = pv[cur];
    cur ^= 1;
    start();
    DC_InvalidateRange(done, sizeof pv[0]);
    return done;
}

bool camCapture(u16 *yuv)
{
    if (dev == CAMERA_NONE) return false;
    settle(60);
    bool ok = false;
    for (int t = 0; t < 3 && !ok; t++)
    {
        halt();
        DC_FlushRange(yuv, PW * PH * 2);
        ok = cameraStartTransfer(yuv, MCUREG_APT_SEQ_CMD_CAPTURE, CH) && settle(120);
    }
    halt();
    DC_InvalidateRange(yuv, PW * PH * 2);
    return ok;
}
