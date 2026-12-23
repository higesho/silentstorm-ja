/* 入れ子の表（id 1 バイト、長さ、中身）を読み、String 表の英文を訳に、文字の絵の大きさを新しい値に替えた db を作る */
#include "ssjp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- バッファとチャンク ---- */
void buf_put(Buf *b, const void *d, size_t n)
{
    if (b->n + n > b->cap) {
        size_t c = b->cap ? b->cap : 4096;
        while (c < b->n + n) c = c < (64u << 20) ? c * 2 : c + (32u << 20);
        b->p = (uint8_t *)realloc(b->p, c); b->cap = c;
        if (!b->p) ExitProcess(8);
    }
    memcpy(b->p + b->n, d, n); b->n += n;
}
void buf_u32(Buf *b, uint32_t v) { buf_put(b, &v, 4); }
static void item_head(Buf *b, uint8_t id, size_t n)
{
    buf_put(b, &id, 1);
    if (n < 128) { uint8_t s = (uint8_t)(n * 2); buf_put(b, &s, 1); }
    else buf_u32(b, (uint32_t)n * 2 + 1);
}
void buf_item(Buf *b, uint8_t id, const void *d, size_t n) { item_head(b, id, n); if (n) buf_put(b, d, n); }
void buf_free(Buf *b) { free(b->p); b->p = 0; b->n = b->cap = 0; }

int item_next(const uint8_t **p, const uint8_t *end, Item *it)
{
    const uint8_t *q = *p; uint32_t n;
    if (q >= end) return 0;
    if (q + 2 > end) return -1;
    it->id = *q++;
    if (*q & 1) { if (q + 4 > end) return -1; n = *(uint32_t *)q >> 1; q += 4; }
    else n = *q++ >> 1;
    if (n > (uint32_t)(end - q)) return -1;
    it->d = q; it->n = n; *p = q + n;
    return 1;
}
int item_find(const uint8_t *d, uint32_t n, uint8_t id, Item *it)
{
    const uint8_t *p = d;
    while (item_next(&p, d + n, it) == 1) if (it->id == id) return 1;
    return 0;
}

/* ---- ファイル ---- */
uint8_t *load_file(const WCHAR *path, uint32_t *n)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    uint8_t *p; DWORD sz, got;
    if (h == INVALID_HANDLE_VALUE) return 0;
    sz = GetFileSize(h, 0);
    p = (uint8_t *)malloc(sz + 4);
    if (p && (!ReadFile(h, p, sz, &got, 0) || got != sz)) { free(p); p = 0; }
    CloseHandle(h);
    if (p) { memset(p + sz, 0, 4); *n = sz; }
    return p;
}
int save_file(const WCHAR *path, const void *d, size_t n)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    DWORD put; int ok;
    if (h == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(h, d, (DWORD)n, &put, 0) && put == n;
    CloseHandle(h);
    if (!ok) DeleteFileW(path);
    return ok;
}

/* ---- 表 ---- */
typedef struct { Item part[9]; int has[9]; int nint, nstr; Item cols; } Tab;
static int tab_open(const Item *t, Tab *o)
{
    Item body, it; const uint8_t *p;
    memset(o, 0, sizeof *o);
    if (!item_find(t->d, t->n, 1, &body)) return 0;
    p = body.d;
    while (item_next(&p, body.d + body.n, &it) == 1) if (it.id < 9) { o->part[it.id] = it; o->has[it.id] = 1; }
    return o->has[5];
}
/* 型 ty（0 整数、3 文字列）の列の中での name の番号。無ければ -1 */
static int tab_col(const Tab *t, const char *name, uint32_t ty)
{
    const uint8_t *p = t->part[5].d; Item c, a, b; int k = 0;
    while (item_next(&p, t->part[5].d + t->part[5].n, &c) == 1) {
        if (!item_find(c.d, c.n, 2, &a) || !item_find(c.d, c.n, 3, &b) || b.n != 4) continue;
        if (*(uint32_t *)b.d != ty) continue;
        if (a.n == strlen(name) && !memcmp(a.d, name, a.n)) return k;
        k++;
    }
    return -1;
}
static uint32_t *row_ints(const Item *row, uint32_t *n)
{
    Item a;
    if (!item_find(row->d, row->n, 2, &a)) return 0;
    *n = a.n / 4;
    return (uint32_t *)a.d;
}
static int row_str(const Item *row, int k, Item *out)
{
    const uint8_t *p = row->d;
    while (item_next(&p, row->d + row->n, out) == 1) if (!k--) return 1;
    return 0;
}

static FontRow g_font[64]; static int g_nfont;
static int tab_is_string(const Tab *t) { return t->has[2] && t->has[4] && tab_col(t, "String", 3) >= 0 && tab_col(t, "Comment", 3) >= 0 && tab_col(t, "ID", 0) >= 0 && tab_col(t, "ID", 0) == 0 && tab_col(t, "UserName", 3) == 0; }
static int tab_is_font(const Tab *t) { return t->has[2] && t->has[4] && tab_col(t, "FaceName", 3) >= 0 && tab_col(t, "TextureID", 0) >= 0 && tab_col(t, "Thickness", 0) >= 0; }
static int tab_is_tex(const Tab *t) { return t->has[2] && t->has[4] && tab_col(t, "SrcName", 3) >= 0 && tab_col(t, "StorageType", 3) >= 0 && tab_col(t, "Width", 0) >= 0; }

static void narrow(char *o, const Item *s)
{
    uint32_t i, n = s->n / 2;
    if (n > 63) n = 63;
    for (i = 0; i < n; i++) o[i] = (char)s->d[i * 2];
    o[n] = 0;
}
static void read_fonts(const Tab *t)
{
    const uint8_t *p = t->part[2].d, *q = t->part[4].d; Item r, s, v;
    int cT = tab_col(t, "TextureID", 0), cH = tab_col(t, "Height", 0), cW = tab_col(t, "Thickness", 0), cF = tab_col(t, "FaceName", 3), cN = tab_col(t, "Name", 3);
    while (g_nfont < 64 && item_next(&p, t->part[2].d + t->part[2].n, &r) == 1 && item_next(&q, t->part[4].d + t->part[4].n, &s) == 1) {
        FontRow *f = &g_font[g_nfont]; uint32_t n, *a = row_ints(&r, &n);
        if (!a) continue;
        memset(f, 0, sizeof *f);
        f->id = a[0]; f->tex = a[cT]; f->height = (int)a[cH]; f->weight = (int)a[cW];
        if (row_str(&s, cF, &v)) narrow(f->face, &v);
        if (cN >= 0 && row_str(&s, cN, &v)) narrow(f->name, &v);
        g_nfont++;
    }
}
/* 訳を入れた String 表の part 4 */
static void make_strings(const Tab *t, Buf *o)
{
    const uint8_t *p = t->part[2].d, *q = t->part[4].d; Item r, s, v;
    int cS = tab_col(t, "String", 3), hit = 0, all = 0; Buf row = {0};
    while (item_next(&q, t->part[4].d + t->part[4].n, &s) == 1) {
        uint32_t n, *a = 0; const Tr *tr = 0; const uint8_t *z; int k;
        if (item_next(&p, t->part[2].d + t->part[2].n, &r) == 1) a = row_ints(&r, &n);
        if (a && row_str(&s, cS, &v) && v.n) { all++; tr = text_find(a[0], v.d, v.n); }
        if (!tr) { buf_item(o, s.id, s.d, s.n); continue; }
        hit++; row.n = 0; z = s.d;
        for (k = 0; item_next(&z, s.d + s.n, &v) == 1; k++)
            if (k == cS) buf_item(&row, v.id, tr->ja, tr->len * 2);
            else buf_item(&row, v.id, v.d, v.n);
        buf_item(o, s.id, row.p, row.n);
    }
    buf_free(&row);
    glog("strings %d / %d", hit, all);
    (void)hit; (void)all;
}
static FontRow *font_of_tex(uint32_t tex)
{
    int i;
    for (i = 0; i < g_nfont; i++) if (g_font[i].tex == tex && g_font[i].w) return &g_font[i];
    return 0;
}
/* 絵の表: 大きさ（part 2、同じ長さ）と StorageType（part 4） */
static void make_tex(const Tab *t, uint8_t *ints, Buf *o)
{
    const uint8_t *p, *q = t->part[4].d; Item r, s, v;
    int cW = tab_col(t, "Width", 0), cH = tab_col(t, "Height", 0), cS = tab_col(t, "StorageType", 3); Buf row = {0};
    p = ints;
    while (item_next(&q, t->part[4].d + t->part[4].n, &s) == 1) {
        uint32_t n, *a = 0; FontRow *f = 0; const uint8_t *z; int k;
        if (item_next(&p, ints + t->part[2].n, &r) == 1) a = row_ints(&r, &n);
        if (a) f = font_of_tex(a[0]);
        if (!f) { buf_item(o, s.id, s.d, s.n); continue; }
        a[cW] = f->w; a[cH] = f->h;
        row.n = 0; z = s.d;
        for (k = 0; item_next(&z, s.d + s.n, &v) == 1; k++)
            if (k == cS) buf_item(&row, v.id, L"Ordinary", 16);   /* 大きな絵は 2D 用の共有の絵に入らない */
            else buf_item(&row, v.id, v.d, v.n);
        buf_item(o, s.id, row.p, row.n);
    }
    buf_free(&row);
}

/* 元の db・訳文・フォント・この DLL が変わっていなければ、前に作ったものを使う */
static void stamp_of(const WCHAR *path, uint32_t *s)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (GetFileAttributesExW(path, GetFileExInfoStandard, &a)) { s[0] = a.nFileSizeLow; s[1] = a.ftLastWriteTime.dwLowDateTime; s[2] = a.ftLastWriteTime.dwHighDateTime; }
}
static void make_stamp(const WCHAR *src, uint32_t *s)
{
    static const WCHAR *f[] = { L"text.tsv", L"text.ttf", L"bold.ttf", L"head.ttf" };
    WCHAR p[MAX_PATH]; int i; HMODULE me;
    memset(s, 0, 32 * 4);
    s[0] = 0x504a5353; s[1] = 6;
    stamp_of(src, s + 2);
    for (i = 0; i < 4; i++) { swprintf(p, MAX_PATH, L"%s%s", g_jpdir, f[i]); stamp_of(p, s + 5 + i * 3); }
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)make_stamp, &me);
    GetModuleFileNameW(me, p, MAX_PATH); stamp_of(p, s + 17);
}
static void clear_cache(void)
{
    WCHAR p[MAX_PATH]; WIN32_FIND_DATAW fd; HANDLE h;
    swprintf(p, MAX_PATH, L"%s*.bin", g_cachedir);
    h = FindFirstFileW(p, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do { swprintf(p, MAX_PATH, L"%s%s", g_cachedir, fd.cFileName); DeleteFileW(p); } while (FindNextFileW(h, &fd));
    FindClose(h);
}

int db_rebuild(const WCHAR *src, const WCHAR *dst)
{
    WCHAR sp[MAX_PATH]; uint32_t st[32], n, sn; uint8_t *d, *old; const uint8_t *p, *q; Item top, t; Buf out = {0}, body = {0}; int i, ok;
    make_stamp(src, st);
    swprintf(sp, MAX_PATH, L"%sstamp.bin", g_cachedir);
    old = load_file(sp, &sn);
    if (old) {
        ok = sn == sizeof st && !memcmp(old, st, sizeof st) && GetFileAttributesW(dst) != INVALID_FILE_ATTRIBUTES;
        free(old);
        if (ok) return 1;
    }
    if (!text_load()) return 0;
    if (!CreateDirectoryW(g_cachedir, 0) && GetLastError() != ERROR_ALREADY_EXISTS) {
        glog("cache dir failed");
        return 0;
    }
    clear_cache();
    d = load_file(src, &n);
    if (!d) return 0;
    /* 1 回目: 文字の表を読み、文字の絵を作る */
    p = d;
    while (item_next(&p, d + n, &top) == 1) {
        if (top.id != 2) continue;
        q = top.d;
        while (item_next(&q, top.d + top.n, &t) == 1) { Tab tb; if (tab_open(&t, &tb) && tab_is_font(&tb)) read_fonts(&tb); }
    }
    glog("fonts %d", g_nfont);
    if (fonts_open()) { for (i = 0; i < g_nfont; i++) font_build(&g_font[i]); fonts_close(); }
    /* 2 回目: 書き直す */
    p = d;
    while (item_next(&p, d + n, &top) == 1) {
        if (top.id != 2 || top.n < 1000) { buf_item(&out, top.id, top.d, top.n); continue; }
        q = top.d;
        while (item_next(&q, top.d + top.n, &t) == 1) {
            Tab tb; Buf parts = {0}, tbl = {0}, s4 = {0}; uint8_t *ints = 0; const uint8_t *z; Item it;
            int isS = 0, isT = 0;
            if (tab_open(&t, &tb)) { isS = tab_is_string(&tb); isT = tab_is_tex(&tb); }
            if (!isS && !isT) { buf_item(&body, t.id, t.d, t.n); continue; }
            if (isS) make_strings(&tb, &s4);
            else { ints = (uint8_t *)malloc(tb.part[2].n); memcpy(ints, tb.part[2].d, tb.part[2].n); make_tex(&tb, ints, &s4); }
            {
                Item bd; const uint8_t *y;
                z = t.d;
                while (item_next(&z, t.d + t.n, &bd) == 1) {
                    if (bd.id != 1) { buf_item(&tbl, bd.id, bd.d, bd.n); continue; }
                    y = bd.d;
                    while (item_next(&y, bd.d + bd.n, &it) == 1)
                        if (it.id == 4) buf_item(&parts, 4, s4.p, s4.n);
                        else if (it.id == 2 && ints) buf_item(&parts, 2, ints, it.n);
                        else buf_item(&parts, it.id, it.d, it.n);
                    buf_item(&tbl, 1, parts.p, parts.n);
                }
            }
            buf_item(&body, t.id, tbl.p, tbl.n);
            buf_free(&parts); buf_free(&tbl); buf_free(&s4); free(ints);
        }
        buf_item(&out, top.id, body.p, body.n);
        buf_free(&body);
    }
    ok = save_file(dst, out.p, out.n);
    glog("db %u -> %u ok=%d", n, (unsigned)out.n, ok);
    buf_free(&out); free(d);
    if (ok) save_file(sp, st, sizeof st);
    return ok;
}
