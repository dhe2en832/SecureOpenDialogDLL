#ifndef INI_PARSER_H
#define INI_PARSER_H

#include <windows.h>

#define MAX_FILTERS 20
#define MAX_FILTER_LABEL 128
#define MAX_FILTER_PATTERN 64

typedef struct {
    WCHAR label[MAX_FILTER_LABEL];
    WCHAR pattern[MAX_FILTER_PATTERN];
} FileFilter;

typedef struct {
    int mode;               /* 0=Open, 1=Save */
    WCHAR title[256];
    WCHAR directory[MAX_PATH];
    WCHAR fileName[MAX_PATH];
    WCHAR buttonCaption[64];
    int multiSelect;        /* 0=false, 1=true */
    WCHAR parentClass[128];
    WCHAR parentTitle[256];
    int parentDelay;

    FileFilter filters[MAX_FILTERS];
    int filterCount;
} DialogConfig;

/* Parse .ini file into DialogConfig struct */
int ParseIniConfig(const WCHAR* iniPath, DialogConfig* config);

#endif /* INI_PARSER_H */
