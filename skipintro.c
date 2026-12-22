// SkipIntro.asi - skips the boot logo movie (Sony, Insomniac, Nixxes, Marvel)
// in Marvel's Spider-Man Remastered.
//
// The boot state machine (sub_140C57050 in v4.630) picks
// movies/BootSequence/BootSequencePC_{1080p,1440p,4K}.movie in step 1 and hands
// it to the MoviePlayer before moving to step 2. Step 2 only waits for loading,
// not for the movie. We turn the "start the movie" jz into a jmp straight to
// "step = 2", so the movie is never queued:
//
//   test dword_147085960, 0FFFFFFF7h   ; player busy?
//   mov  r14, [rsp+40h]                ; restore r14 (kept)
//   jz   start_movie        74 23  ->  jmp set_step_2   EB 11
//   ...queue movie...
//   set_step_2: mov dword ptr [rsi+0Ch], 2
//
// The signature wildcards RIP-relative offsets, so it survives relinking. The
// jz itself is wildcarded too and checked separately, so a second copy of this
// .asi (two ASI loaders) sees the jmp and reports "already patched".
// Result goes to SkipIntro.log next to this .asi.
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char SIGNATURE[] = "F7 05 ?? ?? ?? ?? F7 FF FF FF 4C 8B 74 24 ?? ?? ?? 8B 05 ?? ?? ?? ?? "
                                "48 89 4C C5 48 FF 05 ?? ?? ?? ?? C7 46 0C 02 00 00 00";
enum { PATCH_OFFSET = 15 }; // the jz
static const BYTE ORIGINAL[] = {0x74, 0x23};
static const BYTE PATCHED[] = {0xEB, 0x11}; // 34 - (15 + 2) = 0x11

static int parse_signature(const char *text, BYTE *bytes, BYTE *mask, int max)
{
    int n = 0;
    while (*text && n < max) {
        if (*text == ' ') {
            text++;
            continue;
        }
        char hex[3] = {text[0], text[1], 0};
        mask[n] = text[0] != '?';
        bytes[n] = mask[n] ? (BYTE)strtoul(hex, NULL, 16) : 0;
        n++;
        text += 2;
    }
    return n;
}

// Returns the only match in the exe's .text, or NULL if none or more than one.
static BYTE *find_unique(const BYTE *bytes, const BYTE *mask, int len, int *count)
{
    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    BYTE *found = NULL;
    *count = 0;
    for (int s = 0; s < nt->FileHeader.NumberOfSections; s++, sec++) {
        if (memcmp(sec->Name, ".text", 6))
            continue;
        BYTE *start = base + sec->VirtualAddress;
        BYTE *end = start + sec->Misc.VirtualSize - len;
        for (BYTE *p = start; p <= end; p++) {
            int i = 0;
            while (i < len && (!mask[i] || p[i] == bytes[i]))
                i++;
            if (i == len) {
                found = p;
                ++*count;
            }
        }
    }
    return *count == 1 ? found : NULL;
}

static void log_result(HINSTANCE inst, const char *fmt, ...)
{
    char path[MAX_PATH];
    GetModuleFileNameA(inst, path, sizeof path);
    char *dot = strrchr(path, '.');
    if (dot)
        strcpy(dot, ".log");
    FILE *f = fopen(path, "w");
    if (!f)
        return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(inst);

    // The crash handler (crs-handler.exe) also imports winmm, so an ASI loader
    // brings us in there too, where we would overwrite the game's log.
    char exe[MAX_PATH] = "";
    GetModuleFileNameA(NULL, exe, sizeof exe);
    const char *name = strrchr(exe, '\\');
    if (_stricmp(name ? name + 1 : exe, "Spider-Man.exe"))
        return TRUE;

    BYTE bytes[64], mask[64];
    int len = parse_signature(SIGNATURE, bytes, mask, sizeof bytes);
    int count;
    BYTE *match = find_unique(bytes, mask, len, &count);
    if (!match) {
        log_result(inst, "SkipIntro: signature matched %d times, nothing patched (game updated?)", count);
        return TRUE;
    }

    BYTE *jz = match + PATCH_OFFSET;
    unsigned long long rva = (unsigned long long)(jz - (BYTE *)GetModuleHandleA(NULL));
    if (!memcmp(jz, PATCHED, sizeof PATCHED)) {
        log_result(inst, "SkipIntro: already patched at exe+0x%llx (loaded twice?)", rva);
        return TRUE;
    }
    if (memcmp(jz, ORIGINAL, sizeof ORIGINAL)) {
        log_result(inst, "SkipIntro: unexpected bytes at exe+0x%llx, nothing patched", rva);
        return TRUE;
    }
    DWORD old;
    if (!VirtualProtect(jz, sizeof PATCHED, PAGE_EXECUTE_READWRITE, &old)) {
        log_result(inst, "SkipIntro: VirtualProtect failed (error %lu), nothing patched", GetLastError());
        return TRUE;
    }
    memcpy(jz, PATCHED, sizeof PATCHED);
    VirtualProtect(jz, sizeof PATCHED, old, &old);
    FlushInstructionCache(GetCurrentProcess(), jz, sizeof PATCHED);
    log_result(inst, "SkipIntro: boot movie skipped (patched exe+0x%llx)", rva);
    return TRUE;
}
