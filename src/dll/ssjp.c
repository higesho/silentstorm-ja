/* Silent Storm / Silent Storm: Sentinels 日本語化 DLL
 *  1. CreateFileA を見張り、sentinels.db / game.db と、文字の表 res\Fonts\番号・文字の絵 res\Textures\番号 の代わりに
 *     SilentStorm_JP\cache に作った日本語入りのファイルを開かせる（ゲームのファイルは書き換えない）
 *  2. 文を部品に分ける処理を署名で探し、日本語を 1 字ずつの部品に分けさせる（折り返しと禁則）
 *  3. Bink ムービーに字幕を重ねる（movie.c）
 * 番地は持たない。署名が見つからなければ、その差し込みだけをやめる。 */
#include "ssjp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "minhook/include/MinHook.h"

void proxy_init(void);
WCHAR g_gamedir[MAX_PATH], g_jpdir[MAX_PATH], g_cachedir[MAX_PATH];

/* ---- 小物 ---- */
int patch_bytes(void *at, const void *d, size_t n)
{
    DWORD o;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &o)) return 0;
    memcpy(at, d, n);
    VirtualProtect(at, n, o, &o);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return 1;
}
int iat_hook(HMODULE mod, const char *dll, const char *fn, void *nf, void **old)
{
    uint8_t *b = (uint8_t *)mod;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_DATA_DIRECTORY dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + dd.VirtualAddress);
    FARPROC real = GetProcAddress(GetModuleHandleA(dll), fn);
    if (!dd.VirtualAddress) return 0;
    for (; d->Name; d++) {
        IMAGE_THUNK_DATA *ot, *t;
        if (_stricmp((char *)(b + d->Name), dll)) continue;
        t = (IMAGE_THUNK_DATA *)(b + d->FirstThunk);
        ot = d->OriginalFirstThunk ? (IMAGE_THUNK_DATA *)(b + d->OriginalFirstThunk) : 0;
        for (; t->u1.Function; t++) {
            int hit;
            if (ot) {
                if (IMAGE_SNAP_BY_ORDINAL(ot->u1.Ordinal)) { ot++; continue; }
                hit = !strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + ot->u1.AddressOfData))->Name, fn);
                ot++;
            } else hit = real && (FARPROC)t->u1.Function == real;
            if (!hit) continue;
            if (old) *old = (void *)t->u1.Function;
            return patch_bytes(&t->u1.Function, &nf, 4);
        }
    }
    return 0;
}

/* ---- ファイルの差し替え ---- */
typedef HANDLE(WINAPI *CFA_t)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static CFA_t o_CFA;
static CRITICAL_SECTION g_cs;
static int g_state;                 /* 0 まだ 1 できた -1 だめ */
static __declspec(thread) int g_busy;

static const char *tail(const char *p, int seps)
{
    const char *e = p + strlen(p);
    while (e > p) {
        if (e[-1] == '\\' || e[-1] == '/') if (!seps--) break;
        e--;
    }
    return e;
}
static int cached(const char *n, WCHAR *out)
{
    const char *b = tail(n, 0);
    if (!_stricmp(b, "sentinels.db") || !_stricmp(b, "game.db")) {
        WCHAR src[MAX_PATH];
        int main_db;
        MultiByteToWideChar(CP_ACP, 0, n, -1, src, MAX_PATH);
        /* MOD のフォルダにある db は手を付けない（名前だけ・.\ 付き・ゲームのフォルダを指すものが本体） */
        main_db = b == n || !_strnicmp(n, ".\\", 2) && n + 2 == b;
        if (!main_db) {
            WCHAR full[MAX_PATH];
            if (GetFullPathNameW(src, MAX_PATH, full, 0) && !_wcsnicmp(full, g_gamedir, wcslen(g_gamedir)) &&
                !wcschr(full + wcslen(g_gamedir), L'\\')) main_db = 1;
        }
        if (!main_db) return 0;
        swprintf(out, MAX_PATH, L"%sdb.bin", g_cachedir);
        EnterCriticalSection(&g_cs);
        if (!g_state) {
            g_busy = 1;
            g_state = db_rebuild(src, out) ? 1 : -1;
            g_busy = 0;
            glog("db_rebuild -> %d", g_state);
        }
        LeaveCriticalSection(&g_cs);
        return g_state == 1;
    }
    if (*b >= '0' && *b <= '9') {
        const char *t = tail(n, 1), *kind;
        if (!_strnicmp(t, "Fonts", 5) && (t[5] == '\\' || t[5] == '/')) kind = "f";
        else if (!_strnicmp(t, "Textures", 8) && (t[8] == '\\' || t[8] == '/')) kind = "t";
        else return 0;
        if (*kind == 't') {     /* 絵に焼き込まれた字の描き直し */
            swprintf(out, MAX_PATH, L"%stex\\%d.bin", g_jpdir, atoi(b));
            if (GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES) return 1;
        }
        if (g_state != 1) return 0;
        swprintf(out, MAX_PATH, L"%s%hs%d.bin", g_cachedir, kind, atoi(b));
        return GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES;
    }
    return 0;
}
static HANDLE WINAPI h_CFA(LPCSTR n, DWORD acc, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD cd, DWORD fl, HANDLE t)
{
    if (n && !g_busy && !(acc & GENERIC_WRITE) && cd == OPEN_EXISTING) {
        WCHAR p[MAX_PATH];
        if (cached(n, p)) {
            glog("redirect %s", n);
            return CreateFileW(p, acc, sh, sa, cd, fl, t);
        }
    }
    return o_CFA(n, acc, sh, sa, cd, fl, t);
}

/* ---- 文を部品に分ける処理 ----
 * 種類: 1 空白 2 語 3 記号(タグの中) 4 改行 5 '>' 6 '<' 0 その他（捨てられる）
 * 同じ種類が続く間は 1 つの部品になる。日本語の切れ目では、同じ種類でも部品を切らせる。 */
static int is_jp(int c) { return c >= 0x2e80 && c < 0xfff0 || c >= 0x2010 && c < 0x2700; }
/* 行の頭に来てはいけない字 */
static int no_head(int c)
{
    static const WCHAR t[] = L"、。，．・：；？！゛゜ヽヾゝゞ々ー」』）〕］｝〉》】”’…‥％℃ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ～〜―—,.!?:;)]}%";
    return c && wcschr(t, (WCHAR)c) != 0;
}
/* 行の終わりに来てはいけない字 */
static int no_tail(int c)
{
    static const WCHAR t[] = L"「『（〔［｛〈《【“‘([{$＄￥#＃";
    return c && wcschr(t, (WCHAR)c) != 0;
}
/* 戻り値: 下位 8 ビット = 種類、0x100 = ここで切る */
static int __cdecl split(uint8_t *self, unsigned ch, int prev, int now)
{
    uint8_t *o = *(uint8_t **)(self + 0x24);
    int pos = *(int *)(o + 0xc);
    const WCHAR *s = *(const WCHAR **)(o + 0x10);
    ch &= 0xffff;
#ifdef SSJP_TEST
    if (!pos) test_text(s, *(int *)(o + 0x1c));
#endif
    if (now == 0 && ch >= 0x80) now = 2;
    if (now == 2 && prev == 2 && pos > 0) {
        int p = s[pos - 1];
        if ((is_jp(p) || is_jp(ch)) && !no_head(ch) && !no_tail(p)) now |= 0x100;
    }
    return now;
}
/* 差し込み口。[esp+14]=前の種類 [esp+11]=タグの中か。A: 新しい種類 edi・this ebp、B: 新しい種類 ebp・this edi */
static void *g_same, *g_diff;
#define STUB(name, NEW, SELF) \
static __declspec(naked) void name(void) \
{ \
    __asm mov eax, [esp + 0x14] \
    __asm cmp byte ptr [esp + 0x11], 0 \
    __asm jne plain \
    __asm push ecx \
    __asm push edx \
    __asm push NEW \
    __asm push eax \
    __asm push esi \
    __asm push SELF \
    __asm call split \
    __asm add esp, 16 \
    __asm pop edx \
    __asm pop ecx \
    __asm movzx NEW, al \
    __asm test ah, ah \
    __asm mov eax, [esp + 0x14] \
    __asm jne cut \
    __asm plain: \
    __asm cmp eax, NEW \
    __asm je same \
    __asm cut: \
    __asm jmp dword ptr [g_diff] \
    __asm same: \
    __asm jmp dword ptr [g_same] \
}
STUB(stub_a, edi, ebp)
STUB(stub_b, ebp, edi)

/* mov eax,[esp+14] / cmp eax,NEW / je 遠く / cmp byte[esp+11],0 / jne 遠く / cmp eax,2 / je 近く / cmp eax,3 / jne 近く */
static const uint8_t SIG[] = { 0x8b,0x44,0x24,0x14,0x3b,0,0x0f,0x84,0,0,0,0,0x80,0x7c,0x24,0x11,0x00,0x0f,0x85,0,0,0,0,0x83,0xf8,0x02,0x74,0,0x83,0xf8,0x03,0x75 };
static const uint8_t MSK[] = { 1,1,1,1,1,0,1,1,0,0,0,0,1,1,1,1,1,1,1,0,0,0,0,1,1,1,1,0,1,1,1,1 };
/* セーブ一覧・日誌の日付を 年/月/日 にする。書式の文字列（ワイド文字）を同じ長さで置き換えるだけ */
static void fix_dates(void)
{
    static const WCHAR *k[][2] = {{L"%m/%d/%y", L"%y/%m/%d"}, {L"%d/%m/%y", L"%y/%m/%d"}, {L"%d/%m", L"%m/%d"}};
    uint8_t *b = (uint8_t *)GetModuleHandleA(0); IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_SECTION_HEADER *sc = IMAGE_FIRST_SECTION(nt); int i, j, n = 0; DWORD o;
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        uint8_t *p = b + sc[i].VirtualAddress + 2, *e = b + sc[i].VirtualAddress + min(sc[i].Misc.VirtualSize, sc[i].SizeOfRawData);
        if (sc[i].Characteristics & IMAGE_SCN_CNT_CODE) continue;
        for (; p + 20 < e; p += 2)
            if (*(WCHAR *)p == L'%' && !((WCHAR *)p)[-1])
                for (j = 0; j < 3; j++)
                    if (!memcmp(p, k[j][0], (wcslen(k[j][0]) + 1) * 2)) {
                        size_t l = wcslen(k[j][0]) * 2;
                        if (VirtualProtect(p, l, PAGE_READWRITE, &o)) { memcpy(p, k[j][1], l); VirtualProtect(p, l, o, &o); n++; }
                        break;
                    }
    }
    glog("date formats: %d", n);
}
static void hook_split(void)
{
    uint8_t *b = (uint8_t *)GetModuleHandleA(0), *hit = 0, *p, *e, j[6];
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    int i, k, n = 0;
    void *stub;
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {
        if (!(s->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        p = b + s->VirtualAddress; e = p + s->Misc.VirtualSize - sizeof SIG;
        for (; p < e; p++) {
            if (*p != 0x8b) continue;
            for (k = 0; k < sizeof SIG; k++) if (MSK[k] && p[k] != SIG[k]) break;
            if (k == sizeof SIG && (p[5] == 0xc7 || p[5] == 0xc5)) { hit = p; n++; }
        }
    }
    glog("split sig: %d %p", n, hit);
    if (n != 1) return;
    stub = hit[5] == 0xc7 ? (void *)stub_a : (void *)stub_b;
    g_same = hit + 12 + *(int32_t *)(hit + 8);
    g_diff = hit + 12;
    j[0] = 0xe9; *(int32_t *)(j + 1) = (int32_t)((uint8_t *)stub - (hit + 5)); j[5] = 0x90;
    patch_bytes(hit, j, 6);
}

/* ---- 始まり ---- */
static void init(void)
{
    WCHAR *e, exe[MAX_PATH];
    GetModuleFileNameW(0, exe, MAX_PATH);
    e = wcsrchr(exe, L'\\');
    if (!e) return;
    if (_wcsicmp(e + 1, L"Sentinels.exe") && _wcsicmp(e + 1, L"game.exe")) return;   /* 編集ツールには手を出さない */
    e[1] = 0;
    wcscpy(g_gamedir, exe);
    swprintf(g_jpdir, MAX_PATH, L"%s%s", g_gamedir, JPDIR);
    if (GetFileAttributesW(g_jpdir) == INVALID_FILE_ATTRIBUTES) return;
    InitializeCriticalSection(&g_cs);
    swprintf(g_cachedir, MAX_PATH, L"%scache\\", g_jpdir);
    if (MH_Initialize() != MH_OK) return;
    if (MH_CreateHookApi(L"kernel32", "CreateFileA", h_CFA, (void **)&o_CFA) != MH_OK) return;
    hook_split(); fix_dates();
    movie_init();
#ifdef SSJP_TEST
    test_init();
#endif
    MH_EnableHook(MH_ALL_HOOKS);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x)
{
    (void)x;
    if (r == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        proxy_init();
        init();
    }
    return TRUE;
}
