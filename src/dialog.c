/*
 * dialog.c — Custom secure file dialog using Win32 API
 *
 * Features:
 *   - ListView for file listing (Details view)
 *   - TreeView or simple path navigation
 *   - All destructive operations blocked (delete, rename, copy, paste, drag-drop)
 *   - No context menu
 *   - Read-only file browser
 *
 * Layout:
 *   ┌─────────────────────────────────────────────────┐
 *   │ [Title Bar]                                     │
 *   ├─────────────────────────────────────────────────┤
 *   │ Address: [____path____] [↑]                     │
 *   ├─────────────────────────────────────────────────┤
 *   │                                                 │
 *   │  ListView (Name | Size | Type | Modified)       │
 *   │                                                 │
 *   ├─────────────────────────────────────────────────┤
 *   │ File name: [__________]  [Open/Save] [Cancel]   │
 *   │ Files of type: [dropdown_______]                 │
 *   └─────────────────────────────────────────────────┘
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "dialog.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shlwapi.lib")

/* ── Helper: Find parent window ────────────────────────────────────────────── */

typedef struct {
    const WCHAR* className;
    const WCHAR* titleSubstr;
    HWND result;
} FindWindowData;

static BOOL CALLBACK _enumWindowsProc(HWND hwnd, LPARAM lParam) {
    FindWindowData* data = (FindWindowData*)lParam;
    if (!IsWindowVisible(hwnd)) return TRUE;

    if (data->className[0]) {
        WCHAR cls[256];
        GetClassNameW(hwnd, cls, 256);
        if (wcscmp(cls, data->className) != 0) return TRUE;
    }

    if (data->titleSubstr[0]) {
        WCHAR title[512];
        GetWindowTextW(hwnd, title, 512);
        if (!StrStrIW(title, data->titleSubstr)) return TRUE;
    }

    data->result = hwnd;
    return FALSE;
}

/* ── Control IDs ───────────────────────────────────────────────────────────── */
#define IDC_LISTVIEW      1001
#define IDC_PATH_EDIT     1002
#define IDC_FILENAME_EDIT 1003
#define IDC_FILTER_COMBO  1004
#define IDC_BTN_OK        1005
#define IDC_BTN_CANCEL    1006
#define IDC_BTN_UP        1007
#define IDC_LBL_PATH      1008
#define IDC_LBL_FILENAME  1009
#define IDC_LBL_FILTER    1010

/* ── Dialog state ──────────────────────────────────────────────────────────── */
typedef struct {
    const DialogConfig* config;
    DialogResult* result;
    HWND hDlg;
    HWND hListView;
    HWND hPathEdit;
    HWND hFilenameEdit;
    HWND hFilterCombo;
    WCHAR currentDir[MAX_PATH];
    int currentFilter;
} DlgState;

/* ── Forward declarations ──────────────────────────────────────────────────── */
static void _populateListView(DlgState* state);
static void _navigateTo(DlgState* state, const WCHAR* path);
static void _onListViewDblClick(DlgState* state);
static void _onOk(DlgState* state);
static LRESULT CALLBACK _listViewSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data);
static INT_PTR CALLBACK _dlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam);

/* ── Helper: Match filename against wildcard pattern ───────────────────────── */
static int _matchPattern(const WCHAR* name, const WCHAR* pattern) {
    /* Simple wildcard match: *.ext or *.* */
    if (wcscmp(pattern, L"*.*") == 0) return 1;
    if (wcscmp(pattern, L"*") == 0) return 1;

    /* Pattern like "stock*.brw" or "*.brw" */
    return PathMatchSpecW(name, pattern);
}

/* ── Helper: Format file size ──────────────────────────────────────────────── */
static void _formatSize(ULONGLONG size, WCHAR* buf, int bufLen) {
    if (size < 1024)
        _snwprintf(buf, bufLen, L"%llu B", size);
    else if (size < 1024 * 1024)
        _snwprintf(buf, bufLen, L"%.1f KB", (double)size / 1024.0);
    else if (size < 1024ULL * 1024 * 1024)
        _snwprintf(buf, bufLen, L"%.1f MB", (double)size / (1024.0 * 1024.0));
    else
        _snwprintf(buf, bufLen, L"%.1f GB", (double)size / (1024.0 * 1024.0 * 1024.0));
}

/* ── Helper: Format FILETIME to string ─────────────────────────────────────── */
static void _formatTime(const FILETIME* ft, WCHAR* buf, int bufLen) {
    SYSTEMTIME st;
    FileTimeToLocalFileTime(ft, (FILETIME*)ft);  /* Convert to local */
    FileTimeToSystemTime(ft, &st);
    _snwprintf(buf, bufLen, L"%04d-%02d-%02d %02d:%02d",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
}

/* ── Populate ListView with files from currentDir ──────────────────────────── */
static void _populateListView(DlgState* state) {
    ListView_DeleteAllItems(state->hListView);

    WCHAR searchPath[MAX_PATH];
    _snwprintf(searchPath, MAX_PATH, L"%s\\*", state->currentDir);

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(searchPath, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    int index = 0;
    const WCHAR* pattern = state->config->filters[state->currentFilter].pattern;

    do {
        /* Skip "." */
        if (wcscmp(fd.cFileName, L".") == 0) continue;

        int isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;

        /* For files, apply filter pattern */
        if (!isDir && !_matchPattern(fd.cFileName, pattern)) continue;

        /* Column 0: Name */
        LVITEMW lvi;
        memset(&lvi, 0, sizeof(lvi));
        lvi.mask = LVIF_TEXT | LVIF_PARAM;
        lvi.iItem = index;
        lvi.pszText = fd.cFileName;
        lvi.lParam = isDir ? 1 : 0;  /* lParam: 1=dir, 0=file */
        ListView_InsertItem(state->hListView, &lvi);

        /* Column 1: Size */
        WCHAR sizeBuf[32] = L"";
        if (!isDir) {
            ULONGLONG size = ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            _formatSize(size, sizeBuf, 32);
        }
        ListView_SetItemText(state->hListView, index, 1, sizeBuf);

        /* Column 2: Type */
        WCHAR* typeBuf = isDir ? L"Folder" : L"File";
        if (!isDir) {
            WCHAR* ext = PathFindExtensionW(fd.cFileName);
            if (ext && ext[0]) {
                static WCHAR typeStr[32];
                _snwprintf(typeStr, 32, L"%s File", ext + 1);
                _wcsupr(typeStr);
                typeBuf = typeStr;
            }
        }
        ListView_SetItemText(state->hListView, index, 2, typeBuf);

        /* Column 3: Modified */
        WCHAR timeBuf[32];
        FILETIME localFt;
        FileTimeToLocalFileTime(&fd.ftLastWriteTime, &localFt);
        SYSTEMTIME st;
        FileTimeToSystemTime(&localFt, &st);
        _snwprintf(timeBuf, 32, L"%04d-%02d-%02d %02d:%02d",
                   st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
        ListView_SetItemText(state->hListView, index, 3, timeBuf);

        index++;
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

/* ── Navigate to a directory ───────────────────────────────────────────────── */
static void _navigateTo(DlgState* state, const WCHAR* path) {
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return;
    if (!(GetFileAttributesW(path) & FILE_ATTRIBUTE_DIRECTORY)) return;

    wcsncpy(state->currentDir, path, MAX_PATH - 1);
    SetWindowTextW(state->hPathEdit, state->currentDir);
    _populateListView(state);
}

/* ── ListView double-click handler ─────────────────────────────────────────── */
static void _onListViewDblClick(DlgState* state) {
    int sel = ListView_GetNextItem(state->hListView, -1, LVNI_SELECTED);
    if (sel < 0) return;

    /* Get item text and lParam */
    WCHAR name[MAX_PATH];
    LVITEMW lvi;
    memset(&lvi, 0, sizeof(lvi));
    lvi.mask = LVIF_TEXT | LVIF_PARAM;
    lvi.iItem = sel;
    lvi.pszText = name;
    lvi.cchTextMax = MAX_PATH;
    ListView_GetItem(state->hListView, &lvi);

    if (lvi.lParam == 1) {
        /* Directory — navigate into it */
        WCHAR newPath[MAX_PATH];
        if (wcscmp(name, L"..") == 0) {
            /* Go up */
            wcsncpy(newPath, state->currentDir, MAX_PATH);
            PathRemoveFileSpecW(newPath);
            if (wcslen(newPath) < 3) {
                /* Root of drive */
                newPath[0] = state->currentDir[0];
                newPath[1] = L':';
                newPath[2] = L'\\';
                newPath[3] = L'\0';
            }
        } else {
            _snwprintf(newPath, MAX_PATH, L"%s\\%s", state->currentDir, name);
        }
        _navigateTo(state, newPath);
    } else {
        /* File — select it and close */
        WCHAR fullPath[MAX_PATH];
        _snwprintf(fullPath, MAX_PATH, L"%s\\%s", state->currentDir, name);
        wcsncpy(state->result->files[0], fullPath, MAX_RESULT_PATH - 1);
        state->result->fileCount = 1;
        state->result->cancelled = 0;
        EndDialog(state->hDlg, IDOK);
    }
}

/* ── OK button handler ─────────────────────────────────────────────────────── */
static void _onOk(DlgState* state) {
    /* Get filename from edit */
    WCHAR filename[MAX_PATH];
    GetWindowTextW(state->hFilenameEdit, filename, MAX_PATH);

    if (!filename[0]) {
        /* Try selected item in ListView */
        int sel = ListView_GetNextItem(state->hListView, -1, LVNI_SELECTED);
        if (sel >= 0) {
            LVITEMW lvi;
            memset(&lvi, 0, sizeof(lvi));
            lvi.mask = LVIF_TEXT | LVIF_PARAM;
            lvi.iItem = sel;
            lvi.pszText = filename;
            lvi.cchTextMax = MAX_PATH;
            ListView_GetItem(state->hListView, &lvi);

            if (lvi.lParam == 1) {
                /* It's a directory — navigate */
                WCHAR newPath[MAX_PATH];
                _snwprintf(newPath, MAX_PATH, L"%s\\%s", state->currentDir, filename);
                _navigateTo(state, newPath);
                return;
            }
        } else {
            return;  /* Nothing selected */
        }
    }

    /* Build full path */
    WCHAR fullPath[MAX_PATH];
    if (PathIsRelativeW(filename)) {
        _snwprintf(fullPath, MAX_PATH, L"%s\\%s", state->currentDir, filename);
    } else {
        wcsncpy(fullPath, filename, MAX_PATH - 1);
    }

    wcsncpy(state->result->files[0], fullPath, MAX_RESULT_PATH - 1);
    state->result->fileCount = 1;
    state->result->cancelled = 0;
    EndDialog(state->hDlg, IDOK);
}

/* ── ListView subclass: Block all destructive keys ─────────────────────────── */
static LRESULT CALLBACK _listViewSubclassProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR id, DWORD_PTR data
) {
    (void)id; (void)data;

    switch (msg) {
        case WM_KEYDOWN:
            /* Block: Delete, F2 (rename), Ctrl+C, Ctrl+X, Ctrl+V */
            if (wParam == VK_DELETE || wParam == VK_F2) return 0;
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                if (wParam == 'C' || wParam == 'X' || wParam == 'V' ||
                    wParam == 'A') return 0;
            }
            break;

        case WM_CONTEXTMENU:
            /* Block right-click context menu */
            return 0;

        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
            /* Block right mouse button */
            return 0;

        case WM_DROPFILES:
            /* Block drag-drop */
            return 0;
    }

    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

/* ── Dialog Procedure ──────────────────────────────────────────────────────── */
static INT_PTR CALLBACK _dlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    DlgState* state = (DlgState*)GetWindowLongPtrW(hDlg, GWLP_USERDATA);

    switch (msg) {
    case WM_INITDIALOG:
        state = (DlgState*)lParam;
        state->hDlg = hDlg;
        SetWindowLongPtrW(hDlg, GWLP_USERDATA, (LONG_PTR)state);

        /* Set title */
        SetWindowTextW(hDlg, state->config->title);

        /* Get control handles */
        state->hListView = GetDlgItem(hDlg, IDC_LISTVIEW);
        state->hPathEdit = GetDlgItem(hDlg, IDC_PATH_EDIT);
        state->hFilenameEdit = GetDlgItem(hDlg, IDC_FILENAME_EDIT);
        state->hFilterCombo = GetDlgItem(hDlg, IDC_FILTER_COMBO);

        /* Setup ListView columns */
        {
            LVCOLUMNW col;
            memset(&col, 0, sizeof(col));
            col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

            col.cx = 220; col.pszText = L"Name"; col.iSubItem = 0;
            ListView_InsertColumn(state->hListView, 0, &col);

            col.cx = 80; col.pszText = L"Size"; col.iSubItem = 1;
            ListView_InsertColumn(state->hListView, 1, &col);

            col.cx = 80; col.pszText = L"Type"; col.iSubItem = 2;
            ListView_InsertColumn(state->hListView, 2, &col);

            col.cx = 130; col.pszText = L"Modified"; col.iSubItem = 3;
            ListView_InsertColumn(state->hListView, 3, &col);
        }

        /* ListView: full row select, no edit */
        ListView_SetExtendedListViewStyle(state->hListView,
            LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

        /* Subclass ListView to block destructive operations */
        SetWindowSubclass(state->hListView, _listViewSubclassProc, 1, 0);

        /* Disable drag-drop on ListView */
        {
            LONG_PTR style = GetWindowLongPtrW(state->hListView, GWL_STYLE);
            style &= ~LVS_EDITLABELS;  /* No label editing */
            SetWindowLongPtrW(state->hListView, GWL_STYLE, style);
        }
        DragAcceptFiles(state->hListView, FALSE);
        DragAcceptFiles(hDlg, FALSE);

        /* Populate filter combo */
        for (int i = 0; i < state->config->filterCount; i++) {
            SendMessageW(state->hFilterCombo, CB_ADDSTRING, 0,
                         (LPARAM)state->config->filters[i].label);
        }
        SendMessageW(state->hFilterCombo, CB_SETCURSEL, 0, 0);
        state->currentFilter = 0;

        /* Set default filename */
        if (state->config->fileName[0]) {
            SetWindowTextW(state->hFilenameEdit, state->config->fileName);
        }

        /* Set button caption */
        SetDlgItemTextW(hDlg, IDC_BTN_OK, state->config->buttonCaption);

        /* Navigate to initial directory */
        if (state->config->directory[0]) {
            _navigateTo(state, state->config->directory);
        } else {
            WCHAR home[MAX_PATH];
            if (GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH))
                _navigateTo(state, home);
        }

        /* Path edit: read-only */
        SendMessageW(state->hPathEdit, EM_SETREADONLY, TRUE, 0);

        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
            case IDC_BTN_OK:
                _onOk(state);
                return TRUE;

            case IDC_BTN_CANCEL:
                state->result->cancelled = 1;
                state->result->fileCount = 0;
                EndDialog(hDlg, IDCANCEL);
                return TRUE;

            case IDC_BTN_UP: {
                WCHAR parent[MAX_PATH];
                wcsncpy(parent, state->currentDir, MAX_PATH);
                PathRemoveFileSpecW(parent);
                if (wcslen(parent) >= 3) {
                    _navigateTo(state, parent);
                }
                return TRUE;
            }

            case IDC_FILTER_COMBO:
                if (HIWORD(wParam) == CBN_SELCHANGE) {
                    state->currentFilter = (int)SendMessageW(
                        state->hFilterCombo, CB_GETCURSEL, 0, 0);
                    _populateListView(state);
                }
                return TRUE;
        }
        break;

    case WM_NOTIFY: {
        NMHDR* nmhdr = (NMHDR*)lParam;
        if (nmhdr->idFrom == IDC_LISTVIEW) {
            if (nmhdr->code == NM_DBLCLK) {
                _onListViewDblClick(state);
                return TRUE;
            }
            if (nmhdr->code == LVN_ITEMCHANGED) {
                /* Update filename edit when selection changes */
                NMLISTVIEW* nmlv = (NMLISTVIEW*)lParam;
                if (nmlv->uNewState & LVIS_SELECTED) {
                    WCHAR name[MAX_PATH];
                    ListView_GetItemText(state->hListView, nmlv->iItem, 0, name, MAX_PATH);
                    /* Only update for files, not directories */
                    LVITEMW lvi;
                    memset(&lvi, 0, sizeof(lvi));
                    lvi.mask = LVIF_PARAM;
                    lvi.iItem = nmlv->iItem;
                    ListView_GetItem(state->hListView, &lvi);
                    if (lvi.lParam == 0) {  /* file */
                        SetWindowTextW(state->hFilenameEdit, name);
                    }
                }
                return TRUE;
            }
            /* Block right-click on ListView */
            if (nmhdr->code == NM_RCLICK) return TRUE;
        }
        break;
    }

    case WM_CLOSE:
        state->result->cancelled = 1;
        state->result->fileCount = 0;
        EndDialog(hDlg, IDCANCEL);
        return TRUE;

    case WM_CONTEXTMENU:
        /* Block context menu on dialog itself */
        return TRUE;
    }

    return FALSE;
}

/* ── Build dialog template in memory ───────────────────────────────────────── */

/*
 * We create the dialog template dynamically in memory because
 * we don't want to depend on a .rc resource file.
 */

#define DLG_W  540
#define DLG_H  340

static LPWORD _alignDword(LPWORD p) {
    ULONG_PTR ul = (ULONG_PTR)p;
    ul = (ul + 3) & ~3;
    return (LPWORD)ul;
}

static LPWORD _addDlgItem(LPWORD p, DWORD style, short x, short y, short cx, short cy,
                           WORD id, const WCHAR* className, const WCHAR* text) {
    p = _alignDword(p);

    /* DLGITEMTEMPLATE */
    DLGITEMTEMPLATE* item = (DLGITEMTEMPLATE*)p;
    item->style = style | WS_CHILD | WS_VISIBLE;
    item->dwExtendedStyle = 0;
    item->x = x; item->y = y;
    item->cx = cx; item->cy = cy;
    item->id = id;
    p = (LPWORD)(item + 1);

    /* Class (unicode string) */
    int classLen = (int)wcslen(className) + 1;
    memcpy(p, className, classLen * sizeof(WCHAR));
    p += classLen;

    /* Title/text (unicode string) */
    int textLen = (int)wcslen(text) + 1;
    memcpy(p, text, textLen * sizeof(WCHAR));
    p += textLen;

    /* Extra data (0 bytes) */
    *p++ = 0;

    return p;
}

int ShowDialog(const DialogConfig* config, DialogResult* result) {
    memset(result, 0, sizeof(DialogResult));
    result->cancelled = 1;

    /* Initialize common controls */
    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);

    /* Build dialog template in memory */
    BYTE buffer[4096];
    memset(buffer, 0, sizeof(buffer));
    LPWORD p = (LPWORD)buffer;

    /* DLGTEMPLATE */
    DLGTEMPLATE* dlg = (DLGTEMPLATE*)p;
    dlg->style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | DS_MODALFRAME | DS_CENTER;
    dlg->dwExtendedStyle = 0;
    dlg->cdit = 10;  /* number of controls */
    dlg->x = 0; dlg->y = 0;
    dlg->cx = DLG_W; dlg->cy = DLG_H;
    p = (LPWORD)(dlg + 1);

    /* Menu (none) */
    *p++ = 0;
    /* Class (default) */
    *p++ = 0;
    /* Title (empty — set in WM_INITDIALOG) */
    *p++ = 0;

    /* ── Controls ──────────────────────────────────────────── */

    /* Label "Address:" */
    p = _addDlgItem(p, SS_LEFT, 6, 6, 36, 10, IDC_LBL_PATH,
                    L"Static", L"Address:");

    /* Path edit (read-only) */
    p = _addDlgItem(p, ES_AUTOHSCROLL | ES_READONLY | WS_BORDER,
                    44, 4, DLG_W - 80, 14, IDC_PATH_EDIT,
                    L"Edit", L"");

    /* Up button */
    p = _addDlgItem(p, BS_PUSHBUTTON, DLG_W - 32, 4, 26, 14, IDC_BTN_UP,
                    L"Button", L"\x2191");  /* ↑ */

    /* ListView */
    p = _addDlgItem(p, WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL,
                    6, 22, DLG_W - 12, DLG_H - 80, IDC_LISTVIEW,
                    L"SysListView32", L"");

    /* Label "File name:" */
    p = _addDlgItem(p, SS_LEFT, 6, DLG_H - 52, 50, 10, IDC_LBL_FILENAME,
                    L"Static", L"File name:");

    /* Filename edit */
    p = _addDlgItem(p, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                    60, DLG_H - 54, DLG_W - 150, 14, IDC_FILENAME_EDIT,
                    L"Edit", L"");

    /* OK button */
    p = _addDlgItem(p, BS_DEFPUSHBUTTON | WS_TABSTOP,
                    DLG_W - 84, DLG_H - 54, 78, 14, IDC_BTN_OK,
                    L"Button", L"Open");

    /* Label "Files of type:" */
    p = _addDlgItem(p, SS_LEFT, 6, DLG_H - 34, 50, 10, IDC_LBL_FILTER,
                    L"Static", L"Files of type:");

    /* Filter combo */
    p = _addDlgItem(p, CBS_DROPDOWNLIST | WS_TABSTOP,
                    60, DLG_H - 36, DLG_W - 150, 100, IDC_FILTER_COMBO,
                    L"ComboBox", L"");

    /* Cancel button */
    p = _addDlgItem(p, BS_PUSHBUTTON | WS_TABSTOP,
                    DLG_W - 84, DLG_H - 36, 78, 14, IDC_BTN_CANCEL,
                    L"Button", L"Cancel");

    /* ── Show dialog ───────────────────────────────────────── */
    DlgState state;
    memset(&state, 0, sizeof(state));
    state.config = config;
    state.result = result;

    /* Find parent window */
    HWND hwndParent = NULL;
    if (config->parentClass[0] || config->parentTitle[0]) {
        FindWindowData fwd;
        fwd.className = config->parentClass;
        fwd.titleSubstr = config->parentTitle;
        fwd.result = NULL;
        EnumWindows(_enumWindowsProc, (LPARAM)&fwd);
        hwndParent = fwd.result;
    }

    INT_PTR dlgResult = DialogBoxIndirectParamW(
        GetModuleHandleW(NULL),
        (DLGTEMPLATE*)buffer,
        hwndParent,
        _dlgProc,
        (LPARAM)&state
    );

    (void)dlgResult;
    return 0;
}
