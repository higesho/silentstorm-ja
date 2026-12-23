/* Bink ムービーの字幕。SilentStorm_JP\movies.tsv: ファイル名<TAB>始まり秒<TAB>終わり秒<TAB>訳（\n で改行）
 * BinkCopyToBuffer が 1 コマを写した直後に、写し先へ縁取りつきの字を重ねる */
#include "ssjp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "minhook/include/MinHook.h"

typedef struct { char file[64]; float a, b; WCHAR text[256]; } Sub;
typedef struct { uint32_t w, h, frames, num, last, rate, div; } BinkHead;
static Sub *g_sub; static int g_nsub = -1;
typedef struct { void *bink; char file[64]; int cur; int w, h; uint8_t *fill, *edge; int y0, y1; } Mov;
static Mov g_mov[4];

typedef void *(__stdcall *Open_t)(const char *, uint32_t);
typedef int(__stdcall *Copy_t)(void *, void *, int, uint32_t, uint32_t, uint32_t, uint32_t);
typedef void(__stdcall *Close_t)(void *);
static Open_t o_open; static Copy_t o_copy; static Close_t o_close;

static void load_subs(void)
{
    WCHAR p[MAX_PATH], *w, *q, *e; uint8_t *d; uint32_t n; int cap = 0;
    g_nsub = 0;
    swprintf(p, MAX_PATH, L"%smovies.tsv", g_jpdir);
    d = load_file(p, &n);
    if (!d) return;
    w = (WCHAR *)calloc(n + 1, 2); MultiByteToWideChar(CP_UTF8, 0, (char *)d, n, w, n); free(d);
    q = w; if (*q == 0xfeff) q++;
    for (; *q; q = e) {
        WCHAR *c[4]; int k = 1, o = 0; Sub s;
        e = wcschr(q, L'\n'); if (e) *e++ = 0; else e = q + wcslen(q);
        if (*q == L'#') continue;
        c[0] = q;
        while (k < 4 && (q = wcschr(q, L'\t'))) { *q++ = 0; c[k++] = q; }
        if (k < 4) continue;
        memset(&s, 0, sizeof s);
        WideCharToMultiByte(CP_ACP, 0, c[0], -1, s.file, 63, 0, 0);
        s.a = (float)wcstod(c[1], 0); s.b = (float)wcstod(c[2], 0);
        for (q = c[3]; *q && *q != L'\r' && o < 255; q++) if (*q == L'\\' && q[1] == L'n') { s.text[o++] = L'\n'; q++; } else s.text[o++] = *q;
        if (g_nsub == cap) { cap = cap ? cap * 2 : 64; g_sub = (Sub *)realloc(g_sub, cap * sizeof s); }
        g_sub[g_nsub++] = s;
    }
    free(w);
    glog("movie subs %d", g_nsub);
}
static Mov *mov_of(void *b) { int i; for (i = 0; i < 4; i++) if (g_mov[i].bink == b) return &g_mov[i]; return 0; }

/* 字幕 1 枚を濃さの表にする。fill=字、edge=縁 */
static void render(Mov *m, const WCHAR *t)
{
    BITMAPINFO bi = {0}; uint8_t *bits; HDC dc = CreateCompatibleDC(0); HBITMAP bm; HFONT f; RECT r = {0}, full; int px = m->h / 16, x, y, i, j, R;
    if (px < 14) px = 14;
    R = px >= 24 ? 2 : 1;
    if (!m->fill) { m->fill = (uint8_t *)malloc(m->w * m->h); m->edge = (uint8_t *)malloc(m->w * m->h); }
    memset(m->fill, 0, m->w * m->h); memset(m->edge, 0, m->w * m->h);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = m->w; bi.bmiHeader.biHeight = -m->h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    bm = CreateDIBSection(dc, &bi, 0, (void **)&bits, 0, 0);
    SelectObject(dc, bm); f = font_make("bold", px, 700); SelectObject(dc, f);
    SetTextColor(dc, 0xffffff); SetBkMode(dc, TRANSPARENT);
    /* 行間を字の高さの 1/4 あける */
    {
        const WCHAR *q; int lines = 1, step = px + px / 4;
        for (q = t; *q; q++) if (*q == L'\n') lines++;
        r.right = m->w; DrawTextW(dc, L"\x3042", 1, &r, DT_CENTER | DT_CALCRECT | DT_NOPREFIX);
        full.left = 0; full.right = m->w; full.bottom = m->h - m->h / 24; full.top = full.bottom - (r.bottom - r.top) - step * (lines - 1);
        if (full.top < 0) full.top = 0;
        r = full;
        for (q = t;; ) {
            const WCHAR *e = wcschr(q, L'\n');
            r.bottom = m->h; DrawTextW(dc, q, e ? (int)(e - q) : -1, &r, DT_CENTER | DT_NOPREFIX);
            if (!e) break;
            q = e + 1; r.top += step;
        }
        GdiFlush();
    }
    m->y0 = full.top - R < 0 ? 0 : full.top - R; m->y1 = full.bottom + R > m->h ? m->h : full.bottom + R;
    for (y = m->y0; y < m->y1; y++) for (x = 0; x < m->w; x++) {
        int v = bits[(y * m->w + x) * 4 + 1];
        if (!v) continue;
        m->fill[y * m->w + x] = (uint8_t)v;
        for (j = -R; j <= R; j++) for (i = -R; i <= R; i++) {
            int X = x + i, Y = y + j;
            if (X < 0 || Y < 0 || X >= m->w || Y >= m->h || i * i + j * j > R * R + 1) continue;
            if (m->edge[Y * m->w + X] < v) m->edge[Y * m->w + X] = (uint8_t)v;
        }
    }
    DeleteDC(dc); DeleteObject(bm); DeleteObject(f);
}
static int mix(int c, int e, int f) { c = c * (255 - e) / 255; return c + (255 - c) * f / 255; }
static void overlay(Mov *m, uint8_t *dst, int pitch, uint32_t dh, int dx, int dy, uint32_t fl)
{
    int x, y, k, kind = fl & 15;
    for (y = m->y0; y < m->y1 && dy + y < (int)dh; y++) {
        uint8_t *row = dst + (dy + y) * pitch;
        for (x = 0; x < m->w; x++) {
            int e = m->edge[y * m->w + x], f = m->fill[y * m->w + x];
            if (!e) continue;
            if (kind >= 3 && kind <= 6 || kind == 1 || kind == 2) {
                int bpp = kind <= 2 ? 3 : 4; uint8_t *p = row + (dx + x) * bpp;
                for (k = 0; k < 3; k++) p[k] = (uint8_t)mix(p[k], e, f);
            } else if (kind == 9 || kind == 10) {
                uint16_t *p = (uint16_t *)row + dx + x; int g = kind == 10 ? 6 : 5, r, gg, b;
                r = *p >> (g + 5) & 31; gg = *p >> 5 & ((1 << g) - 1); b = *p & 31;
                r = mix(r * 255 / 31, e, f) >> 3; b = mix(b * 255 / 31, e, f) >> 3; gg = mix(gg * 255 / ((1 << g) - 1), e, f) >> (8 - g);
                *p = (uint16_t)(r << (g + 5) | gg << 5 | b);
            }
        }
    }
}
static void *__stdcall h_open(const char *name, uint32_t fl)
{
    void *b = o_open(name, fl); int i, k;
    glog("BinkOpen %s %08x -> %p", (fl & 0x00800000) ? "(handle)" : name, fl, b);
    if (g_nsub < 0) load_subs();
    if (b && !(fl & 0x00800000) && name) {
        const char *s = strrchr(name, '\\'), *t = strrchr(name, '/');
        if (t > s) s = t;
        s = s ? s + 1 : name;
        for (i = 0; i < g_nsub; i++) if (!_stricmp(g_sub[i].file, s)) break;
        if (i < g_nsub) for (k = 0; k < 4; k++) if (!g_mov[k].bink) {
            BinkHead *h = (BinkHead *)b;
            memset(&g_mov[k], 0, sizeof g_mov[k]);
            g_mov[k].w = h->w; g_mov[k].h = h->h; g_mov[k].cur = -1; strncpy(g_mov[k].file, s, 63); g_mov[k].bink = b;
            glog("subs for %s %ux%u %u frames %u/%u", s, h->w, h->h, h->frames, h->rate, h->div);
            break;
        }
    }
    return b;
}
static int __stdcall h_copy(void *b, void *dst, int pitch, uint32_t dh, uint32_t dx, uint32_t dy, uint32_t fl)
{
    Mov *m = mov_of(b); int r, i, cur = -1; BinkHead *h = (BinkHead *)b; float t;
    if (!m) return o_copy(b, dst, pitch, dh, dx, dy, fl);
    r = o_copy(b, dst, pitch, dh, dx, dy, fl | 0x80000000u);      /* 毎回全部写させ、前の字幕を消す */
    t = h->rate ? (float)h->num * h->div / h->rate : 0;
    for (i = 0; i < g_nsub; i++) if (t >= g_sub[i].a && t < g_sub[i].b && !_stricmp(g_sub[i].file, m->file)) { cur = i; break; }
    if (cur != m->cur) { m->cur = cur; if (cur >= 0) render(m, g_sub[cur].text); glog("sub %d t=%.2f fl=%08x", cur, t, fl); }
    if (cur >= 0 && dst) overlay(m, (uint8_t *)dst, pitch, dh, dx, dy, fl);
    return r;
}
static void __stdcall h_close(void *b)
{
    Mov *m = mov_of(b);
    if (m) { free(m->fill); free(m->edge); memset(m, 0, sizeof *m); }
    o_close(b);
}
void movie_init(void)
{
    if (!GetModuleHandleA("binkw32.dll")) { glog("no binkw32"); return; }
    MH_CreateHookApi(L"binkw32.dll", "_BinkOpen@8", h_open, (void **)&o_open);
    MH_CreateHookApi(L"binkw32.dll", "_BinkCopyToBuffer@28", h_copy, (void **)&o_copy);
    MH_CreateHookApi(L"binkw32.dll", "_BinkClose@4", h_close, (void **)&o_close);
}
