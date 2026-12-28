// Stub tối thiểu của libnds để chạy lõi xử lý ảnh trên PC (kèm AddressSanitizer).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;
#define ALIGN(n) __attribute__((aligned(n)))
typedef enum { CAMERA_INNER, CAMERA_OUTER, CAMERA_NONE } CameraDevice;
enum { MODE_5_2D, VRAM_A_MAIN_BG, VRAM_C_SUB_BG, BgType_Bmp16, BgSize_B16_256x256 };
extern u16 stubVram[2][256 * 256];
#define lcdMainOnTop() ((void)0)
#define videoSetMode(x) ((void)0)
#define videoSetModeSub(x) ((void)0)
#define vramSetBankA(x) ((void)0)
#define vramSetBankC(x) ((void)0)
#define bgInit(a,b,c,d,e) 0
#define bgInitSub(a,b,c,d,e) 1
#define bgGetGfxPtr(i) stubVram[i]
#define DC_FlushRange(a,b) ((void)0)
#define dmaCopy(s,d,n) memcpy(d,s,n)
