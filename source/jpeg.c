// Bộ mã hoá JPEG baseline 4:4:4, chỉ dùng số nguyên (DSi không có FPU).
#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const u8 ZZ[64] = { 0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63 };
static const u8 QL[64] = { 16,11,10,16,24,40,51,61,12,12,14,19,26,58,60,55,14,13,16,24,40,57,69,56,14,17,22,29,51,87,80,62,18,22,37,56,68,109,103,77,24,35,55,64,81,104,113,92,49,64,78,87,103,121,120,101,72,92,95,98,112,100,103,99 };
static const u8 QC[64] = { 17,18,24,47,99,99,99,99,18,21,26,66,99,99,99,99,24,26,56,99,99,99,99,99,47,66,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99 };
static const u8 DCL_N[16] = { 0,1,5,1,1,1,1,1,1 }, DCC_N[16] = { 0,3,1,1,1,1,1,1,1,1,1 }, DC_V[12] = { 0,1,2,3,4,5,6,7,8,9,10,11 };
static const u8 ACL_N[16] = { 0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,0x7d }, ACC_N[16] = { 0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,0x77 };
static const u8 ACL_V[162] = {
 0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,0x24,0x33,0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa };
static const u8 ACC_V[162] = {
 0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,0x15,0x62,0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,0x27,0x28,0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa };

typedef struct { u16 code[256]; u8 len[256]; } Huff;
static Huff hDCL, hDCC, hACL, hACC;
static FILE *out; static bool fail;
#define OBUF 32768
static u8 *obuf; static int on; static u32 bits; static int nb;

static void flushOut(void) { if (on && fwrite(obuf, 1, on, out) != (size_t)on) fail = true; on = 0; }
static inline void outByte(int b) { obuf[on++] = b; if (on == OBUF) flushOut(); }
static void outWord(int w) { outByte(w >> 8); outByte(w & 255); }
static inline void put(u32 code, int len)
{
    bits = bits << len | code; nb += len;
    while (nb >= 8) { u8 b = bits >> (nb - 8); outByte(b); if (b == 0xFF) outByte(0); nb -= 8; }
    bits &= (1u << nb) - 1;
}
static void mkHuff(Huff *h, const u8 *n, const u8 *v)
{
    int c = 0, k = 0;
    for (int l = 1; l <= 16; l++, c <<= 1) for (int i = 0; i < n[l - 1]; i++, k++) { h->code[v[k]] = c++; h->len[v[k]] = l; }
}

// DCT nguyên (Loeffler-Ligtenberg-Moschytz), đầu ra gấp 8 lần DCT chuẩn
#define FX(x) ((int)((x) * 8192 + 0.5))
static void fdct(int *d)
{
    for (int pass = 0; pass < 2; pass++)
    {
        int st = pass ? 8 : 1, ln = pass ? 1 : 8, up = pass ? 0 : 2, dn = pass ? 2 : 0, sh = pass ? 15 : 11, rd = 1 << (sh - 1);
        for (int i = 0; i < 8; i++)
        {
            int *p = d + i * ln;
            int t0 = p[0] + p[7 * st], t7 = p[0] - p[7 * st], t1 = p[st] + p[6 * st], t6 = p[st] - p[6 * st];
            int t2 = p[2 * st] + p[5 * st], t5 = p[2 * st] - p[5 * st], t3 = p[3 * st] + p[4 * st], t4 = p[3 * st] - p[4 * st];
            int a0 = t0 + t3, a3 = t0 - t3, a1 = t1 + t2, a2 = t1 - t2, r2 = dn ? 2 : 0;
            p[0] = ((a0 + a1) * (1 << up) + r2) >> dn; p[4 * st] = ((a0 - a1) * (1 << up) + r2) >> dn;
            int z = (a2 + a3) * FX(0.541196100);
            p[2 * st] = (z + a3 * FX(0.765366865) + rd) >> sh; p[6 * st] = (z - a2 * FX(1.847759065) + rd) >> sh;
            int z1 = t4 + t7, z2 = t5 + t6, z3 = t4 + t6, z4 = t5 + t7, z5 = (z3 + z4) * FX(1.175875602);
            t4 *= FX(0.298631336); t5 *= FX(2.053119869); t6 *= FX(3.072711026); t7 *= FX(1.501321110);
            z1 *= -FX(0.899976223); z2 *= -FX(2.562915447); z3 = z3 * -FX(1.961570560) + z5; z4 = z4 * -FX(0.390180644) + z5;
            p[7 * st] = (t4 + z1 + z3 + rd) >> sh; p[5 * st] = (t5 + z2 + z4 + rd) >> sh;
            p[3 * st] = (t6 + z2 + z3 + rd) >> sh; p[st] = (t7 + z1 + z4 + rd) >> sh;
        }
    }
}

static inline int nbits(int a) { return a ? 32 - __builtin_clz(a) : 0; }

static int block(int *d, const u32 *rec, int dc, const Huff *D, const Huff *A)
{
    int q[64], last = 0;
    fdct(d);
    for (int i = 0; i < 64; i++)
    {
        int v = d[ZZ[i]], a = v < 0 ? -v : v;
        a = (int)(((u64)(u32)a * rec[i] + (1u << 31)) >> 32);      // nhân nghịch đảo thay cho chia
        q[i] = v < 0 ? -a : a;
        if (a) last = i;
    }
    int df = q[0] - dc, n = nbits(abs(df));
    put(D->code[n], D->len[n]);
    if (n) put((df < 0 ? df - 1 : df) & ((1 << n) - 1), n);
    int run = 0;
    for (int i = 1; i <= last; i++)
    {
        if (!q[i]) { run++; continue; }
        while (run > 15) { put(A->code[0xF0], A->len[0xF0]); run -= 16; }
        n = nbits(abs(q[i]));
        put(A->code[run << 4 | n], A->len[run << 4 | n]);
        put((q[i] < 0 ? q[i] - 1 : q[i]) & ((1 << n) - 1), n);
        run = 0;
    }
    if (last < 63) put(A->code[0], A->len[0]);
    return q[0];
}

static void dht(int id, const u8 *n, const u8 *v)
{
    int c = 0; for (int i = 0; i < 16; i++) c += n[i];
    outWord(0xFFC4); outWord(19 + c); outByte(id);
    for (int i = 0; i < 16; i++) outByte(n[i]);
    for (int i = 0; i < c; i++) outByte(v[i]);
}

bool jpegWrite(const char *path, int quality, void (*row)(int, u32 *))
{
    u32 recL[64], recC[64]; u8 ql[64], qc[64];
    u32 *strip = malloc(PW * 8 * 4); obuf = malloc(OBUF);
    out = strip && obuf ? fopen(path, "wb") : NULL;
    if (!out) { free(strip); free(obuf); return false; }
    fail = false; on = 0; bits = 0; nb = 0;
    mkHuff(&hDCL, DCL_N, DC_V); mkHuff(&hDCC, DCC_N, DC_V); mkHuff(&hACL, ACL_N, ACL_V); mkHuff(&hACC, ACC_N, ACC_V);
    int s = quality < 50 ? 5000 / quality : 200 - quality * 2;
    for (int i = 0; i < 64; i++)
    {
        int a = (QL[ZZ[i]] * s + 50) / 100, b = (QC[ZZ[i]] * s + 50) / 100;
        ql[i] = a < 1 ? 1 : a > 255 ? 255 : a; qc[i] = b < 1 ? 1 : b > 255 ? 255 : b;
        recL[i] = 0xFFFFFFFFu / (ql[i] * 8) + 1; recC[i] = 0xFFFFFFFFu / (qc[i] * 8) + 1;
    }
    static const u8 jfif[] = { 0xFF,0xD8,0xFF,0xE0,0,16,'J','F','I','F',0,1,1,0,0,1,0,1,0,0 };
    for (unsigned i = 0; i < sizeof jfif; i++) outByte(jfif[i]);
    outWord(0xFFDB); outWord(132); outByte(0); for (int i = 0; i < 64; i++) outByte(ql[i]);
    outByte(1); for (int i = 0; i < 64; i++) outByte(qc[i]);
    outWord(0xFFC0); outWord(17); outByte(8); outWord(PH); outWord(PW); outByte(3);
    for (int i = 1; i <= 3; i++) { outByte(i); outByte(0x11); outByte(i > 1); }
    dht(0x00, DCL_N, DC_V); dht(0x10, ACL_N, ACL_V); dht(0x01, DCC_N, DC_V); dht(0x11, ACC_N, ACC_V);
    outWord(0xFFDA); outWord(12); outByte(3); outByte(1); outByte(0); outByte(2); outByte(0x11); outByte(3); outByte(0x11); outByte(0); outByte(63); outByte(0);

    int dy = 0, db = 0, dr = 0, Y[64], B[64], R[64];
    for (int y = 0; y < PH && !fail; y += 8)
    {
        for (int j = 0; j < 8; j++) row(y + j, strip + j * PW);
        for (int x = 0; x < PW; x += 8)
        {
            for (int j = 0, k = 0; j < 8; j++)
            {
                const u32 *p = strip + j * PW + x;
                for (int i = 0; i < 8; i++, k++)
                {
                    int r = p[i] & 255, g = p[i] >> 8 & 255, b = p[i] >> 16 & 255;
                    Y[k] = ((19595 * r + 38470 * g + 7471 * b + 32768) >> 16) - 128;
                    B[k] = (-11059 * r - 21709 * g + 32768 * b + 32768) >> 16;
                    R[k] = (32768 * r - 27439 * g - 5329 * b + 32768) >> 16;
                }
            }
            dy = block(Y, recL, dy, &hDCL, &hACL);
            db = block(B, recC, db, &hDCC, &hACC);
            dr = block(R, recC, dr, &hDCC, &hACC);
        }
    }
    if (nb) put((1 << (8 - nb)) - 1, 8 - nb);
    outWord(0xFFD9); flushOut();
    if (fclose(out)) fail = true;
    free(strip); free(obuf);
    if (fail) remove(path);
    return !fail;
}
