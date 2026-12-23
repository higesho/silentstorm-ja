/* 訳文 SilentStorm_JP\text.tsv（UTF-8）: 番号<TAB>英文のハッシュ(16進)<TAB>訳。\n \r \t \\ は記号で書く。# で始まる行は注釈。
 * 「#ORDER<TAB>字の並び」の行は、文字の絵に字を置く順番。セーブは文字を絵の中の座標で持つので、
 * 並びが変わると前の版のセーブの文字が化ける。新しい字は必ず末尾に足す（tools/pack_text.py） */
#include "ssjp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t g_used[8192];
WCHAR *g_order; int g_norder;       /* 字を置く順番 */
static Tr *g_tr; static int g_ntr;
static int *g_byhash;               /* g_tr の番号をハッシュ順に並べたもの */

static uint32_t fnv(const uint8_t *p, uint32_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }
static int cmp_id(const void *a, const void *b) { uint32_t x = ((Tr *)a)->id, y = ((Tr *)b)->id; return x < y ? -1 : x > y; }
static int cmp_h(const void *a, const void *b)
{
    const Tr *x = &g_tr[*(int *)a], *y = &g_tr[*(int *)b];
    return x->hash < y->hash ? -1 : x->hash > y->hash ? 1 : x->id < y->id ? -1 : 1;
}
int text_load(void)
{
    WCHAR p[MAX_PATH], *w, *q, *e; uint8_t *d; uint32_t n; int wn, cap = 0, i;
    swprintf(p, MAX_PATH, L"%stext.tsv", g_jpdir);
    d = load_file(p, &n);
    if (!d) return 0;
    w = (WCHAR *)malloc((n + 1) * 2);
    wn = MultiByteToWideChar(CP_UTF8, 0, (char *)d, n, w, n); w[wn] = 0; free(d);
    q = w; if (*q == 0xfeff) q++;
    for (; q < w + wn; q = e + 1) {
        WCHAR *a, *b, *o, *s; Tr t;
        e = wcschr(q, L'\n'); if (!e) e = w + wn;
        *e = 0;
        if (e > q && e[-1] == L'\r') e[-1] = 0;
        if (!wcsncmp(q, L"#ORDER\t", 7) && !g_order) {
            WCHAR *c;
            g_order = _wcsdup(q + 7);
            for (c = g_order; *c; c++) if (*c >= 0x2010) { g_order[g_norder++] = *c; g_used[*c >> 3] |= 1 << (*c & 7); }
            continue;
        }
        if (*q == L'#' || !*q) continue;
        a = wcschr(q, L'\t'); if (!a) continue;
        b = wcschr(a + 1, L'\t'); if (!b) continue;
        t.id = wcstoul(q, 0, 10); t.hash = wcstoul(a + 1, 0, 16);
        for (o = s = b + 1; *s; s++) {
            WCHAR c = *s;
            if (c == L'\\' && s[1]) { c = *++s; c = c == L'n' ? L'\n' : c == L'r' ? L'\r' : c == L't' ? L'\t' : c; }
            *o++ = c; if (c >= 0x80) g_used[c >> 3] |= 1 << (c & 7);
        }
        t.ja = b + 1; t.len = (uint32_t)(o - (b + 1));
        if (!t.len) continue;
        if (g_ntr == cap) { cap = cap ? cap * 2 : 16384; g_tr = (Tr *)realloc(g_tr, cap * sizeof *g_tr); }
        g_tr[g_ntr++] = t;
    }
    qsort(g_tr, g_ntr, sizeof *g_tr, cmp_id);
    g_byhash = (int *)malloc((g_ntr + 1) * sizeof(int));
    for (i = 0; i < g_ntr; i++) g_byhash[i] = i;
    qsort(g_byhash, g_ntr, sizeof(int), cmp_h);
    glog("text %d", g_ntr);
    return g_ntr > 0;
}
const Tr *text_find(uint32_t id, const uint8_t *en, uint32_t bytes)
{
    uint32_t h = fnv(en, bytes); int lo = 0, hi = g_ntr, m;
    while (lo < hi) { m = (lo + hi) / 2; if (g_tr[m].id < id) lo = m + 1; else hi = m; }
    for (; lo < g_ntr && g_tr[lo].id == id; lo++) if (g_tr[lo].hash == h) return &g_tr[lo];
    /* 番号が違う版でも、同じ英文なら訳を使う */
    lo = 0; hi = g_ntr;
    while (lo < hi) { m = (lo + hi) / 2; if (g_tr[g_byhash[m]].hash < h) lo = m + 1; else hi = m; }
    if (lo < g_ntr && g_tr[g_byhash[lo]].hash == h) return &g_tr[g_byhash[lo]];
    return 0;
}
