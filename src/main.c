/*
 * main.c — DLL entry point and exported functions for SecureOpenDialog
 *
 * Exported functions:
 *   ShowFileDialog(iniPath)              — show dialog, write .status
 *   ShowFileDialogEx(iniPath, buf, size) — show dialog, return filename in buffer
 *   GetSelectedFiles(iniPath, buf, size) — read multiselect results from .status
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "ini_parser.h"
#include "dialog.h"
#include "result_writer.h"

/* ── Exported Functions ────────────────────────────────────────────────────── */

/**
 * ShowFileDialog — Show dialog and write result to .status file
 *
 * @param iniPath  Path to .ini configuration file (ANSI)
 * @return         0=success (file selected), 1=cancelled, negative=error
 */
__declspec(dllexport) int __stdcall ShowFileDialog(const char* iniPath) {
    if (!iniPath || !iniPath[0]) return -1;

    /* Convert to wide string */
    WCHAR iniPathW[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, iniPath, -1, iniPathW, MAX_PATH);

    /* Parse config */
    DialogConfig config;
    if (ParseIniConfig(iniPathW, &config) != 0) {
        return -1;
    }

    /* Show dialog */
    DialogResult result;
    int ret = ShowDialog(&config, &result);
    if (ret != 0) return ret;

    /* Write .status file */
    WriteResult(iniPathW, &result);

    return result.cancelled ? 1 : 0;
}

/**
 * ShowFileDialogEx — Show dialog and return filename directly
 *
 * @param iniPath       Path to .ini configuration file (ANSI)
 * @param resultBuffer  Buffer to receive selected filename
 * @param bufferSize    Size of buffer in bytes
 * @return              0=success, 1=cancelled, negative=error
 */
__declspec(dllexport) int __stdcall ShowFileDialogEx(
    const char* iniPath,
    char* resultBuffer,
    int bufferSize
) {
    if (!iniPath || !resultBuffer || bufferSize < 2) return -1;
    resultBuffer[0] = '\0';

    /* Convert to wide string */
    WCHAR iniPathW[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, iniPath, -1, iniPathW, MAX_PATH);

    /* Parse config */
    DialogConfig config;
    if (ParseIniConfig(iniPathW, &config) != 0) {
        return -1;
    }

    /* Show dialog */
    DialogResult result;
    int ret = ShowDialog(&config, &result);
    if (ret != 0) return ret;

    /* Write .status file */
    WriteResult(iniPathW, &result);

    /* Copy first filename to buffer */
    if (!result.cancelled && result.fileCount > 0) {
        WideCharToMultiByte(CP_ACP, 0, result.files[0], -1,
                            resultBuffer, bufferSize, NULL, NULL);
    }

    return result.cancelled ? 1 : 0;
}

/**
 * GetSelectedFiles — Read multiselect results from .status file
 *
 * @param iniPath       Path to .ini (to derive .status path)
 * @param resultBuffer  Buffer to receive filenames (separated by \n)
 * @param bufferSize    Size of buffer
 * @return              Number of files, or negative on error
 */
__declspec(dllexport) int __stdcall GetSelectedFiles(
    const char* iniPath,
    char* resultBuffer,
    int bufferSize
) {
    if (!iniPath || !resultBuffer || bufferSize < 2) return -1;
    resultBuffer[0] = '\0';

    /* Build .status path */
    char statusPath[MAX_PATH];
    strncpy(statusPath, iniPath, MAX_PATH - 1);
    char* dot = strrchr(statusPath, '.');
    if (dot) strcpy(dot, ".status");
    else strcat(statusPath, ".status");

    if (GetFileAttributesA(statusPath) == INVALID_FILE_ATTRIBUTES)
        return -2;

    /* Read file line by line */
    FILE* f = fopen(statusPath, "r");
    if (!f) return -2;

    int count = 0;
    int offset = 0;
    char line[1024];

    while (fgets(line, sizeof(line), f)) {
        /* Trim newline */
        int len = (int)strlen(line);
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r'))
            line[--len] = '\0';

        /* Check for Filename= or FilenameN= */
        char* eq = strchr(line, '=');
        if (!eq) continue;

        /* Check if key starts with "Filename" and doesn't contain "UNC" */
        if (strncmp(line, "Filename", 8) != 0) continue;
        if (strstr(line, "UNC")) continue;

        char* value = eq + 1;
        if (!value[0]) continue;

        int vlen = (int)strlen(value);
        if (offset + vlen + 1 >= bufferSize) break;

        if (count > 0) resultBuffer[offset++] = '\n';
        memcpy(resultBuffer + offset, value, vlen);
        offset += vlen;
        count++;
    }

    resultBuffer[offset] = '\0';
    fclose(f);
    return count;
}

/* ── Unicode versions ──────────────────────────────────────────────────────── */

__declspec(dllexport) int __stdcall ShowFileDialogW(const wchar_t* iniPath) {
    if (!iniPath || !iniPath[0]) return -1;

    DialogConfig config;
    if (ParseIniConfig(iniPath, &config) != 0) return -1;

    DialogResult result;
    int ret = ShowDialog(&config, &result);
    if (ret != 0) return ret;

    WriteResult(iniPath, &result);
    return result.cancelled ? 1 : 0;
}

__declspec(dllexport) int __stdcall ShowFileDialogExW(
    const wchar_t* iniPath,
    wchar_t* resultBuffer,
    int bufferSize
) {
    if (!iniPath || !resultBuffer || bufferSize < 2) return -1;
    resultBuffer[0] = L'\0';

    DialogConfig config;
    if (ParseIniConfig(iniPath, &config) != 0) return -1;

    DialogResult result;
    int ret = ShowDialog(&config, &result);
    if (ret != 0) return ret;

    WriteResult(iniPath, &result);

    if (!result.cancelled && result.fileCount > 0) {
        wcsncpy(resultBuffer, result.files[0], bufferSize - 1);
        resultBuffer[bufferSize - 1] = L'\0';
    }

    return result.cancelled ? 1 : 0;
}

/* ── DLL Entry Point ───────────────────────────────────────────────────────── */

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
    (void)hModule; (void)reserved;
    return TRUE;
}
