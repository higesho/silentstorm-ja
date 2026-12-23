/* 文字の表と文字の絵を作る。元の字は元の絵ごと写し、その下に訳文で使う字を足す
 *  文字の表の 1 字: x1 y1 x2 y2 A 送り 幅（各 int32）。絵は 24 バイトの見出し（MMP、種類、平均色、幅、高さ、段数）と BGRA（4 つとも同じ濃さ） */
#include "ssjp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint32_t id, off, n; uint64_t time; int file; } Ent;
typedef struct { Ent *e; int n, cap; } Dir;
static HANDLE g_file[16]; static int g_nfile;
static Dir g_dfont, g_dtex;
static int g_added;

/* 目次: {1:{1:{1:番号 2:(位置,長さ)}*, 2:{1:番号 2:時刻}*}} */
static void dir_add(Dir *d, const WCHAR *path)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    uint32_t hd[2], n, sz, base = d->n, k; DWORD got; uint8_t *t; Item a, b, c; const uint8_t *p;
    if (h == INVALID_HANDLE_VALUE) return;
    sz = GetFileSize(h, 0);
    if (g_nfile >= 16 || !ReadFile(h, hd, 8, &got, 0) || got != 8 || hd[0] != 0x96949a22u && hd[0] != 0x96948a22u || hd[1] >= sz) { CloseHandle(h); return; }
    n = sz - hd[1]; t = (uint8_t *)malloc(n);
    SetFilePointer(h, hd[1], 0, FILE_BEGIN); ReadFile(h, t, n, &got, 0);
    if (got == n && item_find(t, n, 1, &a) && item_find(a.d, a.n, 1, &b)) {
        uint32_t id = 0; p = b.d;
        while (item_next(&p, b.d + b.n, &c) == 1) {
            if (c.id == 1 && c.n == 4) id = *(uint32_t *)c.d;
            else if (c.id == 2 && c.n == 8) {
                Ent e; e.id = id; e.off = ((uint32_t *)c.d)[0]; e.n = ((uint32_t *)c.d)[1]; e.time = 0; e.file = g_nfile;
                if (d->n == d->cap) { d->cap = d->cap ? d->cap * 2 : 1024; d->e = (Ent *)realloc(d->e, d->cap * sizeof *d->e); }
                d->e[d->n++] = e;
            }
        }
        if (item_find(a.d, a.n, 2, &b)) {
            p = b.d;
            while (item_next(&p, b.d + b.n, &c) == 1) {
                if (c.id == 1 && c.n == 4) id = *(uint32_t *)c.d;
                else if (c.id == 2 && c.n == 8) for (k = base; k < (uint32_t)d->n; k++) if (d->e[k].id == id) { d->e[k].time = *(uint64_t *)c.d; break; }
            }
        }
    }
    free(t);
    g_file[g_nfile++] = h;
}
static uint8_t *dir_get(Dir *d, uint32_t id, uint32_t *n)
{
    int i; Ent *b = 0; uint8_t *p; DWORD got;
    for (i = 0; i < d->n; i++) if (d->e[i].id == id && (!b || d->e[i].time > b->time)) b = &d->e[i];
    if (!b) return 0;
    p = (uint8_t *)malloc(b->n + 4);
    SetFilePointer(g_file[b->file], b->off, 0, FILE_BEGIN);
    if (!ReadFile(g_file[b->file], p, b->n, &got, 0) || got != b->n) { free(p); return 0; }
    *n = b->n;
    return p;
}
static void scan(Dir *d, const WCHAR *kind)
{
    WCHAR p[MAX_PATH]; WIN32_FIND_DATAW fd; HANDLE h;
    swprintf(p, MAX_PATH, L"%sres\\%s*.res", g_gamedir, kind);
    h = FindFirstFileW(p, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do { swprintf(p, MAX_PATH, L"%sres\\%s", g_gamedir, fd.cFileName); dir_add(d, p); } while (FindNextFileW(h, &fd));
    FindClose(h);
}
static const WCHAR *TTF[3] = { L"text.ttf", L"bold.ttf", L"head.ttf" };
int font_faces(void)
{
    int i; WCHAR p[MAX_PATH];
    if (!g_added) for (i = 0; i < 3; i++) { swprintf(p, MAX_PATH, L"%s%s", g_jpdir, TTF[i]); g_added += AddFontResourceExW(p, FR_PRIVATE, 0); }
    return g_added;
}
/* kind: text / bold / head。同梱のフォントが無ければ Windows の日本語フォントで代える */
HFONT font_make(const char *kind, int px, int weight)
{
    const WCHAR *f = !strcmp(kind, "head") ? L"SSJP Head" : !strcmp(kind, "bold") ? L"SSJP Bold" : L"SSJP Text";
    if (!font_faces()) { f = L"BIZ UDPGothic"; weight = strcmp(kind, "text") ? 700 : 400; }
    return CreateFontW(-px, 0, 0, 0, weight, 0, 0, 0, SHIFTJIS_CHARSET, OUT_TT_ONLY_PRECIS, 0, ANTIALIASED_QUALITY, 0, f);
}
int fonts_open(void)
{
    scan(&g_dfont, L"Fonts"); scan(&g_dtex, L"Textures");
    glog("res fonts %d textures %d faces %d", g_dfont.n, g_dtex.n, font_faces());
    return g_dfont.n && g_dtex.n;
}
void fonts_close(void)
{
    int i;
    for (i = 0; i < g_nfile; i++) CloseHandle(g_file[i]);
    g_nfile = 0; free(g_dfont.e); free(g_dtex.e);
    memset(&g_dfont, 0, sizeof g_dfont); memset(&g_dtex, 0, sizeof g_dtex);
}

/* 字の表の入れ物を id の道筋で辿って書き直す: {2:{1:{1:{…, 1:字の表}}}} */
static void rewrap(Buf *o, const uint8_t *d, uint32_t n, const uint8_t *path, int depth, const Buf *map)
{
    const uint8_t *p = d; Item it; int done = 0;
    while (item_next(&p, d + n, &it) == 1) {
        if (it.id == *path && !done) {
            done = 1;
            if (depth == 1) buf_item(o, it.id, map->p, map->n);
            else { Buf s = {0}; rewrap(&s, it.d, it.n, path + 1, depth - 1, map); buf_item(o, it.id, s.p, s.n); buf_free(&s); }
        } else buf_item(o, it.id, it.d, it.n);
    }
}
/* 大文字 H の下の端（基準線） */
static int baseline(const uint8_t *map, uint32_t n, const uint8_t *px, int w, int h, int cell)
{
    const uint8_t *p = map; Item it; int ch = -1;
    while (item_next(&p, map + n, &it) == 1) {
        if (it.id == 1) ch = *(uint16_t *)it.d;
        else if (it.id == 2 && ch == 'H' && it.n == 28) {
            const int32_t *r = (const int32_t *)it.d; int x, y;
            for (y = r[3] - 1; y >= r[1]; y--) for (x = r[0]; x < r[2]; x++)
                if (x < w && y < h && px[(y * w + x) * 4] > 100) return y - r[1] + 1;
        }
    }
    return cell * 13 / 16;
}
int font_build(FontRow *f)
{
    static const uint8_t PATH_[4] = { 2, 1, 1, 1 };
    uint32_t fn, tn, i; uint8_t *fd, *td, *img; Item a, b, c, map; Buf nm = {0}, out = {0}; WCHAR p[MAX_PATH];
    int cell, base, em, w, h, ow, oh, x, y, cnt = 0, ok; const char *kind; HDC dc; HFONT hf; uint32_t hd[6]; const uint8_t *q;
    static uint8_t gb[65536], put[8192]; int k;
    fd = dir_get(&g_dfont, f->id, &fn); td = dir_get(&g_dtex, f->tex, &tn);
    if (!fd || !td) { free(fd); free(td); return 0; }
    memcpy(hd, td, 24); ow = hd[3]; oh = hd[4];
    if (tn != 24 + (uint32_t)ow * oh * 4 || !item_find(fd, fn, 2, &a) || !item_find(a.d, a.n, 1, &b) || !item_find(b.d, b.n, 1, &c) ||
        !item_find(c.d, c.n, 10, &map)) { glog("font %u: unknown format", f->id); free(fd); free(td); return 0; }
    cell = *(int *)map.d;
    if (!item_find(c.d, c.n, 1, &map) || cell < 6 || cell > 100) { free(fd); free(td); return 0; }
    kind = strstr(f->face, "Impact") || strstr(f->name, "Impact") ? "head" : f->weight >= 700 || strstr(f->name, "Bold") ? "bold" : "text";
    base = baseline(map.d, map.n, td + 24, ow, oh, cell);
    /* 漢字は基準線の上 0.86、下 0.12 em を使う。行の高さに収まる最大の大きさにする */
    em = cell; w = cell >= 27 ? 2 : 0;      /* 大きな字は 2 ドットの縁が付くので、そのぶん空ける */
    while (em > 6 && ((em * 86 + 50) / 100 + w > base || (em * 12 + 50) / 100 + w > cell - base)) em--;
    if (em < cell * 13 / 16) em = cell * 13 / 16;
    dc = CreateCompatibleDC(0); hf = font_make(kind, em, strcmp(kind, "text") ? 700 : 400); SelectObject(dc, hf);
    w = cell <= 18 ? 1024 : 2048; if (w < ow) w = ow;
    h = 4096; img = (uint8_t *)calloc(w * h, 1);
    for (y = 0; y < oh; y++) for (x = 0; x < ow; x++) img[y * w + x] = td[24 + (y * ow + x) * 4];
    x = 1; y = oh + 1;
    /* 元の字（日本語の字形で上書きする記号を除く） */
    q = map.d;
    { int ch = 0; Item it; while (item_next(&q, map.d + map.n, &it) == 1) {
        if (it.id == 1) ch = *(uint16_t *)it.d;
        else if (it.id == 2 && !(ch >= 0x2010 && (g_used[ch >> 3] >> (ch & 7) & 1))) { uint16_t c2 = (uint16_t)ch; buf_item(&nm, 1, &c2, 2); buf_item(&nm, 2, it.d, it.n); }
    } }
    /* 先に決まった並びの字、その後に残りの字（利用者が訳を直して増えた字）。並びを変えないこと（text.c の注） */
    memset(put, 0, sizeof put);
    for (k = 0; k < g_norder + 0xfff0 - 0x2010; k++) {
        GLYPHMETRICS gm; MAT2 m = { {0,1}, {0,0}, {0,0}, {0,1} }; DWORD sz; int adv, gx, gy, pitch, top, left; int32_t rec[7]; uint16_t ch;
        i = k < g_norder ? g_order[k] : 0x2010 + (k - g_norder); ch = (uint16_t)i;
        if (!(g_used[i >> 3] >> (i & 7) & 1) || put[i >> 3] >> (i & 7) & 1) continue;
        put[i >> 3] |= 1 << (i & 7);
        if (*kind == 'h') { m.eM11.value = 0; m.eM11.fract = 57672; }     /* 見出しは元が細い字なので、横を 88% に詰める */
        sz = GetGlyphOutlineW(dc, i, GGO_GRAY8_BITMAP, &gm, sizeof gb, gb, &m);
        if (sz == GDI_ERROR) { glog("font %u: no glyph U+%04X", f->id, i); continue; }
        adv = gm.gmCellIncX; if (adv < 1) adv = 1;
        if (x + adv + 2 > w) { x = 1; y += cell + 1; }
        if (y + cell + 1 > h) { glog("font %u: full", f->id); break; }
        pitch = (gm.gmBlackBoxX + 3) & ~3; top = base - gm.gmptGlyphOrigin.y; left = gm.gmptGlyphOrigin.x;
        if (top < 0) top = 0;
        if (top + (int)gm.gmBlackBoxY > cell) { top = cell - (int)gm.gmBlackBoxY; if (top < 0) top = 0; }
        if (sz) for (gy = 0; gy < (int)gm.gmBlackBoxY; gy++) for (gx = 0; gx < (int)gm.gmBlackBoxX; gx++) {
            int v = gb[gy * pitch + gx], X = left + gx, Y = top + gy;
            if (!v || X < 0 || X >= adv || Y >= cell) continue;
            v = v * 255 / 64;
            if (cell <= 20) { v = v * 5 / 4; if (v > 255) v = 255; }      /* 小さい字は少し濃く */
            img[(y + Y) * w + x + X] = (uint8_t)v;
        }
        rec[0] = x; rec[1] = y; rec[2] = x + adv; rec[3] = y + cell; rec[4] = 0; rec[5] = adv; rec[6] = adv;
        buf_item(&nm, 1, &ch, 2); buf_item(&nm, 2, rec, 28);
        x += adv + 1; cnt++;
    }
    y += cell + 1;
    for (h = 256; h < y; h *= 2) ;
    rewrap(&out, fd, fn, PATH_, 4, &nm);
    swprintf(p, MAX_PATH, L"%sf%u.bin", g_cachedir, f->id);
    ok = save_file(p, out.p, out.n);
    out.n = 0; hd[3] = w; hd[4] = h; buf_put(&out, hd, 24);
    { uint32_t *o4 = (uint32_t *)malloc(w * h * 4), k; for (k = 0; k < (uint32_t)w * h; k++) o4[k] = img[k] * 0x01010101u; buf_put(&out, o4, w * h * 4); free(o4); }
    swprintf(p, MAX_PATH, L"%st%u.bin", g_cachedir, f->tex);
    ok = ok && save_file(p, out.p, out.n);
    if (ok) { f->w = w; f->h = h; }
    glog("font %u %s cell %d base %d em %d kind %s +%d -> %dx%d ok=%d", f->id, f->name, cell, base, em, kind, cnt, w, h, ok);
    buf_free(&out); buf_free(&nm); free(img); free(fd); free(td); DeleteObject(hf); DeleteDC(dc);
    return ok;
}
