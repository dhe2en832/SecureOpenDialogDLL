/*
 * result_writer.c — Write dialog result to .status file
 *
 * Output format (same as OFD.exe):
 *   [Result]
 *   Cancel=Y|N
 *   Filename=C:\path\file.ext
 *   FilenameUNC=\\server\share\path  (optional, for network drives)
 */

#include "result_writer.h"
#include <stdio.h>
#include <string.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "mpr.lib")

/* ── Helper: Build .status path from .ini path ─────────────────────────────── */

static void _buildStatusPath(const WCHAR* iniPath, WCHAR* statusPath, int bufSize) {
    wcsncpy(statusPath, iniPath, bufSize - 1);
    statusPath[bufSize - 1] = L'\0';

    WCHAR* dot = wcsrchr(statusPath, L'.');
    if (dot) {
        wcscpy(dot, L".status");
    } else {
        wcsncat(statusPath, L".status", bufSize - wcslen(statusPath) - 1);
    }
}

/* ── Helper: Resolve UNC path for network drives ───────────────────────────── */

static int _resolveUNC(const WCHAR* filePath, WCHAR* uncPath, int bufSize) {
    uncPath[0] = L'\0';

    if (wcslen(filePath) < 3) return 0;

    /* Get drive letter (e.g. "X:") */
    WCHAR drive[4] = { filePath[0], filePath[1], L'\0', L'\0' };

    /* Check if it's a network drive */
    WCHAR rootPath[4] = { filePath[0], L':', L'\\', L'\0' };
    if (GetDriveTypeW(rootPath) != DRIVE_REMOTE) return 0;

    /* Get UNC path via WNetGetConnection */
    WCHAR uncRoot[512];
    DWORD uncSize = 512;
    DWORD ret = WNetGetConnectionW(drive, uncRoot, &uncSize);
    if (ret != NO_ERROR || !uncRoot[0]) return 0;

    /* Build full UNC path: uncRoot + relative path after drive letter */
    const WCHAR* relPath = filePath + 2;  /* skip "X:" */
    int uncRootLen = (int)wcslen(uncRoot);

    /* Remove trailing backslash from UNC root if present */
    if (uncRootLen > 0 && uncRoot[uncRootLen - 1] == L'\\')
        uncRoot[--uncRootLen] = L'\0';

    _snwprintf(uncPath, bufSize, L"%s%s", uncRoot, relPath);
    return 1;
}

/* ── Public API ────────────────────────────────────────────────────────────── */

int WriteResult(const WCHAR* iniPath, const DialogResult* result) {
    WCHAR statusPath[MAX_PATH];
    _buildStatusPath(iniPath, statusPath, MAX_PATH);

    FILE* f = _wfopen(statusPath, L"w");
    if (!f) return -1;

    fprintf(f, "[Result]\n");
    fprintf(f, "Cancel=%s\n", result->cancelled ? "Y" : "N");

    if (result->cancelled) {
        fprintf(f, "Filename=\n");
    } else if (result->fileCount == 1) {
        /* Single file */
        char pathA[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, result->files[0], -1, pathA, MAX_PATH, NULL, NULL);
        fprintf(f, "Filename=%s\n", pathA);

        /* Try UNC resolution */
        WCHAR uncPath[512];
        if (_resolveUNC(result->files[0], uncPath, 512)) {
            char uncA[512];
            WideCharToMultiByte(CP_UTF8, 0, uncPath, -1, uncA, 512, NULL, NULL);
            fprintf(f, "FilenameUNC=%s\n", uncA);
        }
    } else {
        /* Multi-select */
        for (int i = 0; i < result->fileCount; i++) {
            char pathA[MAX_PATH];
            WideCharToMultiByte(CP_UTF8, 0, result->files[i], -1, pathA, MAX_PATH, NULL, NULL);
            fprintf(f, "Filename%d=%s\n", i + 1, pathA);

            WCHAR uncPath[512];
            if (_resolveUNC(result->files[i], uncPath, 512)) {
                char uncA[512];
                WideCharToMultiByte(CP_UTF8, 0, uncPath, -1, uncA, 512, NULL, NULL);
                fprintf(f, "Filename%dUNC=%s\n", i + 1, uncA);
            }
        }
    }

    fclose(f);
    return 0;
}
