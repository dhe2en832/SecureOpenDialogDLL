/*
 * test_dll.c — Test program for SecureOpenDialog.dll
 *
 * Build:
 *   gcc -o test_dll.exe test_dll.c -L.. -lSecureOpenDialog
 *   atau:
 *   gcc -o test_dll.exe test_dll.c (lalu load DLL secara dinamis)
 */

#include <stdio.h>
#include <windows.h>

/* Function pointer types */
typedef int (__stdcall *PFN_ShowFileDialog)(const char* iniPath);
typedef int (__stdcall *PFN_ShowFileDialogEx)(const char* iniPath, char* buf, int size);

int main(int argc, char* argv[]) {
    printf("=== SecureOpenDialog.dll Test ===\n\n");

    /* Load DLL dynamically */
    HMODULE hDll = LoadLibraryA("..\\SecureOpenDialog.dll");
    if (!hDll) {
        printf("ERROR: Cannot load SecureOpenDialog.dll (error %lu)\n", GetLastError());
        printf("Make sure the DLL is in the parent directory.\n");
        return 1;
    }

    printf("DLL loaded successfully!\n\n");

    /* Get function pointers */
    PFN_ShowFileDialogEx pfnShowEx = (PFN_ShowFileDialogEx)GetProcAddress(hDll, "ShowFileDialogEx");
    if (!pfnShowEx) {
        printf("ERROR: Cannot find ShowFileDialogEx function\n");
        FreeLibrary(hDll);
        return 1;
    }

    /* Call the dialog */
    char resultBuffer[512] = "";
    const char* iniPath = "config.ini";

    if (argc > 1) {
        iniPath = argv[1];
    }

    printf("Calling ShowFileDialogEx(\"%s\")...\n", iniPath);
    printf("(Dialog will appear — select a file or cancel)\n\n");

    int ret = pfnShowEx(iniPath, resultBuffer, sizeof(resultBuffer));

    /* Show result */
    switch (ret) {
        case 0:
            printf("Result: SUCCESS\n");
            printf("File:   %s\n", resultBuffer);
            break;
        case 1:
            printf("Result: CANCELLED (user pressed Cancel)\n");
            break;
        case -1:
            printf("Result: ERROR (config not found or dialog failed)\n");
            break;
        case -2:
            printf("Result: ERROR (cannot read .status file)\n");
            break;
        default:
            printf("Result: UNKNOWN (%d)\n", ret);
            break;
    }

    FreeLibrary(hDll);
    printf("\nDone.\n");
    return 0;
}
