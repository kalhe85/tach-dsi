// Lưu / duyệt ảnh trong /DCIM. Không bao giờ ghi đè ảnh có sẵn.
#include "app.h"
#include <dirent.h>
#include <fat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define STBI_ONLY_JPEG
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_SIMD
#define STBI_NO_THREAD_LOCALS
#define STBI_NO_FAILURE_STRINGS
#define STBI_MAX_DIMENSIONS 4096
#define STB_IMAGE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-value"
#include "stb_image.h"
#pragma GCC diagnostic pop

#define OWN "100TACH0"
#define MAXF 999
typedef struct { char dir[14], name[14]; } Entry;
static Entry *list; static int count; static bool ready;

bool storeInit(void) { ready = fatInitDefault(); return ready; }
bool storeReady(void) { return ready; }

bool storeSave(char *nameOut, int len)
{
    if (!ready) return false;
    mkdir("/DCIM", 0777); mkdir("/DCIM/" OWN, 0777);
    int hi = 0;
    DIR *d = opendir("/DCIM/" OWN);
    if (!d) return false;
    for (struct dirent *e; (e = readdir(d)); )
        if (!strncasecmp(e->d_name, "TACH", 4)) { int n = atoi(e->d_name + 4); if (n > hi) hi = n; }
    closedir(d);
    if (hi >= 9999) return false;
    char path[48];
    snprintf(nameOut, len, "TACH%04d.JPG", hi + 1);
    snprintf(path, sizeof path, "/DCIM/" OWN "/%s", nameOut);
    return jpegWrite(path, 92, photoCompositeRow);
}

static int cmp(const void *a, const void *b)
{
    const Entry *x = a, *y = b;
    int ox = !strcasecmp(x->dir, OWN), oy = !strcasecmp(y->dir, OWN);
    if (ox != oy) return oy - ox;                 // ảnh của Tách! đứng trước
    int c = strcasecmp(y->dir, x->dir);
    return c ? c : strcasecmp(y->name, x->name);  // mới nhất trước
}

int storeScan(void)
{
    count = 0;
    if (!ready) return 0;
    if (!list && !(list = malloc(sizeof(Entry) * MAXF))) return 0;
    DIR *d = opendir("/DCIM");
    if (!d) return 0;
    for (struct dirent *e; (e = readdir(d)); )
    {
        if (e->d_name[0] == '.' || strlen(e->d_name) > 12) continue;
        char p[32]; snprintf(p, sizeof p, "/DCIM/%.12s", e->d_name);
        DIR *s = opendir(p);
        if (!s) continue;
        for (struct dirent *f; count < MAXF && (f = readdir(s)); )
        {
            size_t n = strlen(f->d_name);
            if (f->d_name[0] == '.' || n > 12 || n < 5 || strcasecmp(f->d_name + n - 4, ".JPG")) continue;
            snprintf(list[count].dir, 14, "%.12s", e->d_name);
            snprintf(list[count++].name, 14, "%.12s", f->d_name);
        }
        closedir(s);
    }
    closedir(d);
    qsort(list, count, sizeof(Entry), cmp);
    return count;
}

const char *storeName(int i) { return list[i].name; }
bool storeMine(int i) { return !strcasecmp(list[i].dir, OWN); }
static void pathOf(int i, char *p, int n) { snprintf(p, n, "/DCIM/%s/%s", list[i].dir, list[i].name); }

bool storeDelete(int i)
{
    char p[48]; pathOf(i, p, sizeof p);
    if (!storeMine(i) || remove(p)) return false;
    memmove(list + i, list + i + 1, sizeof(Entry) * (--count - i));
    return true;
}

bool storeLoad(int i)
{
    char p[48]; pathOf(i, p, sizeof p);
    FILE *f = fopen(p, "rb");
    if (!f) return false;
    setvbuf(f, NULL, _IOFBF, 16384);
    int w, h, n;
    // Giới hạn để vừa RAM 16 MB (ảnh máy ảnh lớn sẽ bị từ chối thay vì treo máy)
    if (!stbi_info_from_file(f, &w, &h, &n) || w * h > 800 * 640) { fclose(f); return false; }
    u32 *img = (u32 *)stbi_load_from_file(f, &w, &h, &n, 4);
    fclose(f);
    if (!img) return false;
    if (w == PW && h == PH) memcpy(imgOrig, img, PW * PH * 4);
    else
    {   // phủ kín 4:3, cắt giữa
        int cw = w, ch = w * PH / PW;
        if (ch > h) { ch = h; cw = h * PW / PH; }
        if (cw < 1) cw = 1;
        if (ch < 1) ch = 1;
        for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++)
            imgOrig[y * PW + x] = img[((h - ch) / 2 + y * ch / PH) * w + (w - cw) / 2 + x * cw / PW];
    }
    free(img);
    return true;
}
