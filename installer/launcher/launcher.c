/* The launcher exes: Astral Chain-Setup.exe starts python\pythonw.exe -m installer.gui, and Astral
   Chain-Preparar.exe (built with -DPREPARE_LAUNCHER) starts -m installer.prepare_gui instead; both with
   this exe's folder as the working directory. Before starting python, the launcher also applies a
   staged python/ self-update when installer/selfupdate.py left one in actualizacion\ (see below).

   No console window. The two message strings come from the catalog (installer/text/<lang>.json, ids launcher.title and
   launcher.python_missing); tools/make_release.py writes them into launcher_text.h before it compiles this file.
   Build: llvm/bin/llvm-windres -I runtime -O coff launcher.rc -o launcher_rc.o, then
   llvm/bin/clang -O2 -mwindows launcher.c launcher_rc.o -o Astral Chain-Setup.exe */
#include <windows.h>
#include <wchar.h>

#include "launcher_text.h"

#ifdef PREPARE_LAUNCHER
#define LAUNCHER_MODULE L"installer.prepare_gui"   /* la ventana de preparación (Astral Chain-Preparar.exe) */
#else
#define LAUNCHER_MODULE L"installer.gui"           /* la ventana del Setup (Astral Chain-Setup.exe) */
#endif

#define LANGID_ITALIAN 0x10     /* primary language id */
#define LANGID_RUSSIAN 0x19     /* primary language id */
#define LANGID_PT_BR 0x0416     /* the whole LANGID: Portugal's Portuguese stays English */
#define PATH_CHARS (MAX_PATH * 2)

/* The language of the window (installer/guilogic.py ui_language_for_langid): Italian, Russian, Simplified Chinese
   (zh-CN and zh-SG; the Traditional Chinese regions get English, as the window has no Traditional Chinese), else
   English. */
static void fail(void)
{
    LANGID ui = GetUserDefaultUILanguage();
    int italian = (ui & 0x3ff) == LANGID_ITALIAN, russian = (ui & 0x3ff) == LANGID_RUSSIAN,
        brazilian = ui == LANGID_PT_BR;
    int chinese = ui == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED) ||
                  ui == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SINGAPORE);
    MessageBoxW(NULL,
                italian    ? LAUNCHER_PYTHON_MISSING_IT
                : russian  ? LAUNCHER_PYTHON_MISSING_RU
                : brazilian ? LAUNCHER_PYTHON_MISSING_PT_BR
                : chinese   ? LAUNCHER_PYTHON_MISSING_ZH_HANS
                            : LAUNCHER_PYTHON_MISSING_EN,
                italian ? LAUNCHER_TITLE_IT : russian ? LAUNCHER_TITLE_RU
                : brazilian ? LAUNCHER_TITLE_PT_BR : chinese ? LAUNCHER_TITLE_ZH_HANS : LAUNCHER_TITLE_EN,
                MB_OK | MB_ICONERROR);
}

/* A staged python/ update (installer/selfupdate.py): the running pythonw cannot replace its own
   folder, so the verified python zip waits in actualizacion\ with an aplicar.json marker, and this
   launcher — the one program of the folder that runs before python and exits as soon as it starts —
   applies it: tar.exe (in every Windows since 10 1803) unpacks it over the folder, the staged
   manifiesto-nuevo.json takes manifiesto.json's place, and the marker goes away. When the unpacking
   fails the zip, the manifest and the marker all stay, python starts with the old folder, and the
   next start tries again. */
static void apply_staged(const wchar_t *folder)
{
    wchar_t staging[PATH_CHARS], marker[PATH_CHARS], zip[PATH_CHARS], nuevo[PATH_CHARS],
        destino[PATH_CHARS], tar[PATH_CHARS], command[PATH_CHARS * 3 + 128];
    if (swprintf(staging, PATH_CHARS, L"%ls\\actualizacion", folder) < 0) return;
    if (swprintf(marker, PATH_CHARS, L"%ls\\aplicar.json", staging) < 0 ||
        GetFileAttributesW(marker) == INVALID_FILE_ATTRIBUTES) return;
    if (swprintf(zip, PATH_CHARS, L"%ls\\Astral.Chain-Setup-python.zip", staging) >= 0 &&
        GetFileAttributesW(zip) != INVALID_FILE_ATTRIBUTES) {
        int applied = 0;
        if (GetSystemWindowsDirectoryW(tar, PATH_CHARS) &&
            swprintf(tar + wcslen(tar), PATH_CHARS - wcslen(tar), L"\\System32\\tar.exe") >= 0 &&
            swprintf(command, sizeof command / sizeof *command, L"\"%ls\" -xf \"%ls\" -C \"%ls\"",
                     tar, zip, folder) >= 0) {
            STARTUPINFOW si = { sizeof si };
            PROCESS_INFORMATION pi;
            if (CreateProcessW(NULL, command, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, folder,
                               &si, &pi)) {
                DWORD code = 1;
                WaitForSingleObject(pi.hProcess, INFINITE);
                GetExitCodeProcess(pi.hProcess, &code);
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                applied = code == 0;
            }
        }
        if (!applied) return;   /* the zip stays for the next start, and the manifest with it */
        DeleteFileW(zip);
    }
    if (swprintf(nuevo, PATH_CHARS, L"%ls\\manifiesto-nuevo.json", staging) >= 0 &&
        swprintf(destino, PATH_CHARS, L"%ls\\manifiesto.json", folder) >= 0 &&
        GetFileAttributesW(nuevo) != INVALID_FILE_ATTRIBUTES)
        MoveFileExW(nuevo, destino, MOVEFILE_REPLACE_EXISTING);
    DeleteFileW(marker);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show)
{
    wchar_t folder[PATH_CHARS], python[PATH_CHARS], command[PATH_CHARS + 64];
    DWORD n = GetModuleFileNameW(NULL, folder, PATH_CHARS);
    STARTUPINFOW si = { sizeof si };
    PROCESS_INFORMATION pi;
    (void)instance; (void)previous; (void)command_line; (void)show;
    if (n == 0 || n >= PATH_CHARS) { fail(); return 1; }
    while (n > 0 && folder[n - 1] != L'\\') n--;
    folder[n > 0 ? n - 1 : 0] = 0;
    apply_staged(folder);
    if (swprintf(python, PATH_CHARS, L"%ls\\python\\pythonw.exe", folder) < 0 ||
        GetFileAttributesW(python) == INVALID_FILE_ATTRIBUTES) { fail(); return 1; }
    if (swprintf(command, PATH_CHARS + 64, L"\"%ls\" -m " LAUNCHER_MODULE, python) < 0) { fail(); return 1; }
    if (!CreateProcessW(python, command, NULL, NULL, FALSE, 0, NULL, folder, &si, &pi)) { fail(); return 1; }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
