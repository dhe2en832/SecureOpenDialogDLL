/*
 * ini_parser.c — Parse .ini configuration file for SecureOpenDialog
 *
 * Format:
 *   [Parameters]
 *   Mode=Open|Save
 *   Title=...
 *   Directory=...
 *   FileName=...
 *   FileFilters={{"label","pattern"},{"label2","pattern2"}}
 *   ButtonCaption=...
 *   MultiSelect=true|false
 *   ParentClass=...
 *   ParentTitle=...
 *   ParentDelay=N
 */

#include "ini_parser.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

/* ── Helpers ───────────────────────────────────────────────────────────────── */

static void _trim(WCHAR* s) {
    /* Trim leading whitespace */
    WCHAR* start = s;
    while (*start == L' ' || *start == L'\t') start++;
    if (start != s) wmemmove(s, start, wcslen(start) + 1);

    /* Trim trailing whitespace/newline */
    int len = (int)wcslen(s);
    while (len > 0 && (s[len-1] == L' ' || s[len-1] == L'\t' ||
                       s[len-1] == L'\r' || s[len-1] == L'\n'))
        s[--len] = L'\0';
}

/**
 * Parse FileFilters format:
 * {{"stock BRW files (stock*.brw)","stock*.brw"},{"All Files (*.*)","*.*"}}
 */
static void _parse_filters(const WCHAR* raw, DialogConfig* config) {
    config->filterCount = 0;

    const WCHAR* p = raw;

    /* Skip outer {{ */
    while (*p && *p != L'{') p++;
    if (!*p) return;
    p++; /* skip first { */

    while (*p && config->filterCount < MAX_FILTERS) {
        /* Find next { */
        while (*p && *p != L'{') p++;
        if (!*p) break;
        p++; /* skip { */

        /* Find first quoted string (label) */
        while (*p && *p != L'"') p++;
        if (!*p) break;
        p++; /* skip opening " */

        /* Read label until closing " */
        int i = 0;
        while (*p && *p != L'"' && i < MAX_FILTER_LABEL - 1)
            config->filters[config->filterCount].label[i++] = *p++;
        config->filters[config->filterCount].label[i] = L'\0';
        if (*p == L'"') p++;

        /* Find comma, then second quoted string (pattern) */
        while (*p && *p != L'"') p++;
        if (!*p) break;
        p++; /* skip opening " */

        /* Read pattern until closing " */
        i = 0;
        while (*p && *p != L'"' && i < MAX_FILTER_PATTERN - 1)
            config->filters[config->filterCount].pattern[i++] = *p++;
        config->filters[config->filterCount].pattern[i] = L'\0';
        if (*p == L'"') p++;

        config->filterCount++;

        /* Skip to closing } */
        while (*p && *p != L'}') p++;
        if (*p == L'}') p++;
    }

    /* Default filter if none parsed */
    if (config->filterCount == 0) {
        wcscpy(config->filters[0].label, L"All Files (*.*)");
        wcscpy(config->filters[0].pattern, L"*.*");
        config->filterCount = 1;
    }
}

/* ── Public API ────────────────────────────────────────────────────────────── */

int ParseIniConfig(const WCHAR* iniPath, DialogConfig* config) {
    /* Set defaults */
    memset(config, 0, sizeof(DialogConfig));
    config->mode = 0;  /* Open */
    wcscpy(config->title, L"Select File");
    wcscpy(config->buttonCaption, L"Open");
    config->multiSelect = 0;
    config->parentDelay = 0;
    wcscpy(config->filters[0].label, L"All Files (*.*)");
    wcscpy(config->filters[0].pattern, L"*.*");
    config->filterCount = 1;

    /* Check file exists */
    if (GetFileAttributesW(iniPath) == INVALID_FILE_ATTRIBUTES) {
        return -1;  /* File not found */
    }

    /* Use GetPrivateProfileString to read INI values */
    WCHAR buf[2048];
    const WCHAR* section = L"Parameters";

    /* Mode */
    GetPrivateProfileStringW(section, L"Mode", L"Open", buf, 64, iniPath);
    _trim(buf);
    if (_wcsicmp(buf, L"Save") == 0) {
        config->mode = 1;
        wcscpy(config->buttonCaption, L"Save");
    }

    /* Title */
    GetPrivateProfileStringW(section, L"Title", L"Select File", buf, 256, iniPath);
    _trim(buf);
    wcsncpy(config->title, buf, 255);

    /* Directory */
    GetPrivateProfileStringW(section, L"Directory", L"", buf, MAX_PATH, iniPath);
    _trim(buf);
    if (buf[0] && GetFileAttributesW(buf) != INVALID_FILE_ATTRIBUTES) {
        wcsncpy(config->directory, buf, MAX_PATH - 1);
    }

    /* FileName */
    GetPrivateProfileStringW(section, L"FileName", L"", buf, MAX_PATH, iniPath);
    _trim(buf);
    wcsncpy(config->fileName, buf, MAX_PATH - 1);

    /* FileFilters */
    GetPrivateProfileStringW(section, L"FileFilters", L"", buf, 2048, iniPath);
    _trim(buf);
    if (buf[0]) {
        _parse_filters(buf, config);
    }

    /* ButtonCaption */
    GetPrivateProfileStringW(section, L"ButtonCaption", config->buttonCaption, buf, 64, iniPath);
    _trim(buf);
    if (buf[0]) wcsncpy(config->buttonCaption, buf, 63);

    /* MultiSelect */
    GetPrivateProfileStringW(section, L"MultiSelect", L"false", buf, 16, iniPath);
    _trim(buf);
    config->multiSelect = (_wcsicmp(buf, L"true") == 0) ? 1 : 0;

    /* ParentClass */
    GetPrivateProfileStringW(section, L"ParentClass", L"", buf, 128, iniPath);
    _trim(buf);
    wcsncpy(config->parentClass, buf, 127);

    /* ParentTitle */
    GetPrivateProfileStringW(section, L"ParentTitle", L"", buf, 256, iniPath);
    _trim(buf);
    wcsncpy(config->parentTitle, buf, 255);

    /* ParentDelay */
    GetPrivateProfileStringW(section, L"ParentDelay", L"0", buf, 16, iniPath);
    _trim(buf);
    config->parentDelay = _wtoi(buf);
    if (config->parentDelay < 0) config->parentDelay = 0;

    return 0;
}
