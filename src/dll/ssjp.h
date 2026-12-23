#pragma once
#include <windows.h>
#include <stdint.h>

#define JPDIR L"SilentStorm_JP\\"

extern WCHAR g_gamedir[MAX_PATH];   /* 末尾に \ */
extern WCHAR g_jpdir[MAX_PATH];     /* ゲーム\SilentStorm_JP\ */
extern WCHAR g_cachedir[MAX_PATH];  /* 作り直したファイルの置き場 */

/* 伸びるバッファ */
typedef struct { uint8_t *p; size_t n, cap; } Buf;
void buf_put(Buf *b, const void *d, size_t n);
void buf_u32(Buf *b, uint32_t v);
void buf_item(Buf *b, uint8_t id, const void *d, size_t n);
void buf_free(Buf *b);

/* チャンク */
typedef struct { uint8_t id; const uint8_t *d; uint32_t n; } Item;
int item_next(const uint8_t **p, const uint8_t *end, Item *it);     /* 1=読めた 0=終わり -1=壊れ */
int item_find(const uint8_t *d, uint32_t n, uint8_t id, Item *it);

uint8_t *load_file(const WCHAR *path, uint32_t *n);
int save_file(const WCHAR *path, const void *d, size_t n);

/* text.c: 訳文 */
typedef struct { uint32_t id, hash; const WCHAR *ja; uint32_t len; } Tr;
int text_load(void);
const Tr *text_find(uint32_t id, const uint8_t *en, uint32_t bytes);
extern uint8_t g_used[8192];        /* 訳文に出る字 */
extern WCHAR *g_order; extern int g_norder;

/* db.c */
typedef struct {
    uint32_t id, tex; int height, weight; char face[64], name[64];
    int w, h;                       /* 作った絵の大きさ。0 なら作らなかった */
} FontRow;
int db_rebuild(const WCHAR *src, const WCHAR *dst);

/* font.c */
int fonts_open(void);
void fonts_close(void);
int font_build(FontRow *f);
int font_faces(void);
HFONT font_make(const char *kind, int px, int weight);

/* movie.c */
void movie_init(void);

/* test.c */
#ifdef SSJP_TEST
void glog(const char *fmt, ...);
void test_init(void);
void test_text(const WCHAR *s, int n);
#else
#define glog(...) ((void)0)
#endif

int iat_hook(HMODULE mod, const char *dll, const char *fn, void *nf, void **old);
int patch_bytes(void *at, const void *d, size_t n);
