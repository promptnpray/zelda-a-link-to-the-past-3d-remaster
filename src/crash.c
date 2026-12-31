// Windows: when the game crashes, saves/crash.txt says where. Players attach it to their report.
// The places are written as program + offset, the names are in the symbols of the released zelda3.exe
// (nm -n zelda3.exe, the offsets count from the address of __ImageBase).
#include "crash.h"

#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef HIBYTE  // types.h has its own
#include "types.h"
#include "variables.h"
#if __has_include("version.h")  // written by hd2d/package.sh
#include "version.h"
#endif
#ifndef ZELDA3_VERSION
#define ZELDA3_VERSION "own build"
#endif

static void Place(FILE *f, uintptr_t at) {
  HMODULE module = NULL;
  char path[MAX_PATH] = "";
  if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at, &module))
    GetModuleFileNameA(module, path, sizeof(path));
  const char *name = strrchr(path, '\\');  // only the file name: the folders may hold the player's name
  if (module)
    fprintf(f, "  %s+0x%llx\n", name ? name + 1 : path, (unsigned long long)(at - (uintptr_t)module));
  else
    fprintf(f, "  0x%llx\n", (unsigned long long)at);
}

static void Report(FILE *f, const EXCEPTION_POINTERS *e) {
  const EXCEPTION_RECORD *r = e->ExceptionRecord;
  fprintf(f, "Zelda 3 HD-2D %s crashed\ncode 0x%08lx\n", ZELDA3_VERSION, (unsigned long)r->ExceptionCode);
  if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2)
    fprintf(f, "%s memory at 0x%llx\n", r->ExceptionInformation[0] == 1 ? "writing" : r->ExceptionInformation[0] == 8 ? "running" : "reading",
            (unsigned long long)r->ExceptionInformation[1]);
  fprintf(f, "game: module %d.%d, %s, area 0x%x, room 0x%x, Link at %d,%d\nwhere:\n", main_module_index, submodule_index,
          player_is_indoors ? "indoors" : "outdoors", overworld_area_index, dungeon_room_index, link_x_coord, link_y_coord);
#ifdef _M_X64
#define CRASH_X64
#elif defined(__x86_64__)
#define CRASH_X64
#endif
#ifdef CRASH_X64
  CONTEXT c = *e->ContextRecord;
  for (int i = 0; i < 40 && c.Rip; i++) {
    Place(f, c.Rip);
    DWORD64 base = 0, frame = 0;
    void *data = NULL;
    PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(c.Rip, &base, NULL);
    if (function) {
      RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, function, &c, &data, &frame, NULL);
    } else {  // a function without its own frame: the return address is on top
      if (IsBadReadPtr((void *)c.Rsp, 8)) break;
      c.Rip = *(DWORD64 *)c.Rsp, c.Rsp += 8;
    }
  }
#else
  Place(f, (uintptr_t)r->ExceptionAddress);
#endif
}

static LONG WINAPI Crashed(EXCEPTION_POINTERS *e) {
  static LONG once;
  if (InterlockedExchange(&once, 1) == 0) {
    CreateDirectoryA("saves", NULL);
    FILE *f = fopen("saves/crash.txt", "w");
    if (f) {
      Report(f, e);
      fclose(f);
    }
    Report(stderr, e);
    fflush(stderr);
  }
  return EXCEPTION_CONTINUE_SEARCH;  // it ends as it would have, with the same exit code
}

void CrashReport_Init(void) {
  ULONG room = 65536;  // so there is stack left to write with when the stack was the problem
  SetThreadStackGuarantee(&room);
  SetUnhandledExceptionFilter(Crashed);
  if (getenv("HD2D_CRASH_TEST"))  // for the check on GitHub
    *(volatile int *)0 = 0;
}
#else
void CrashReport_Init(void) {}
#endif
