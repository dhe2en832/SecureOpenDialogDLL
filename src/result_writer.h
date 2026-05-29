#ifndef RESULT_WRITER_H
#define RESULT_WRITER_H

#include "dialog.h"

/**
 * Write dialog result to .status file.
 * Status file path = iniPath with extension changed to .status
 *
 * Format:
 *   [Result]
 *   Cancel=Y|N
 *   Filename=C:\path\to\file.ext
 *   FilenameUNC=\\server\share\path  (if network drive)
 *
 * Returns 0 on success, -1 on error.
 */
int WriteResult(const WCHAR* iniPath, const DialogResult* result);

#endif /* RESULT_WRITER_H */
