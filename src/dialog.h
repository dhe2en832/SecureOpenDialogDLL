#ifndef DIALOG_H
#define DIALOG_H

#include "ini_parser.h"

#define MAX_RESULT_FILES 100
#define MAX_RESULT_PATH  MAX_PATH

typedef struct {
    int cancelled;
    int fileCount;
    WCHAR files[MAX_RESULT_FILES][MAX_RESULT_PATH];
} DialogResult;

/**
 * Show custom secure file dialog.
 * All filesystem operations (delete, rename, copy, paste) are blocked.
 * Returns 0 on success, negative on error.
 */
int ShowDialog(const DialogConfig* config, DialogResult* result);

#endif /* DIALOG_H */
