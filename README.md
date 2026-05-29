# SecureOpenDialogDLL

DLL native Windows yang menampilkan file dialog (Open/Save) menggunakan IFileDialog COM API.
Tanpa dependency external — hanya Win32 API murni.

## Cara Kerja

1. Caller memanggil `ShowFileDialog("config.ini")` 
2. DLL membaca config.ini → parse parameter
3. DLL menampilkan IFileDialog (native Windows dialog)
4. User memilih file → DLL menulis hasil ke config.status
5. DLL return filename ke caller

## Fitur

- Mode Open dan Save
- File filters (multiple)
- Initial directory
- Default filename
- Multi-select (Open mode)
- Custom title
- Parent window attachment (modal)
- Hasil ditulis ke .status file (format sama dengan OFD.exe)
- UNC path resolution untuk network drives

## Exported Functions

```c
// Tampilkan dialog, return filename yang dipilih
// Return: 0=success, 1=cancelled, negative=error
int __stdcall ShowFileDialog(const char* iniPath);

// Sama tapi return filename langsung ke buffer
int __stdcall ShowFileDialogEx(
    const char* iniPath,
    char* resultBuffer,
    int bufferSize
);

// Baca hasil multiselect dari .status file
int __stdcall GetSelectedFiles(
    const char* iniPath,
    char* resultBuffer,
    int bufferSize
);
```

## Format .ini (sama dengan OFD.exe)

```ini
[Parameters]
Mode=Open
Title=Select File
Directory=C:\Users
FileName=default.txt
FileFilters={{"Text Files (*.txt)","*.txt"},{"All Files (*.*)","*.*"}}
ButtonCaption=Open
MultiSelect=false
```

## Format .status (output)

```ini
[Result]
Cancel=N
Filename=C:\Users\document.txt
```

## Build

```bash
# MinGW
gcc -shared -o SecureOpenDialog.dll src/main.c src/ini_parser.c src/dialog.c src/result_writer.c -lole32 -loleaut32 -luuid -lshlwapi -lcomdlg32 -static -DUNICODE -D_UNICODE

# MSVC
cl /LD /O2 /DUNICODE /D_UNICODE src/main.c src/ini_parser.c src/dialog.c src/result_writer.c /link ole32.lib oleaut32.lib uuid.lib shlwapi.lib comdlg32.lib /DEF:exports.def
```

## Deployment

```
myapp/
├── SecureOpenDialog.dll   ← DLL ini saja
├── config.ini             ← Konfigurasi
└── config.status          ← Hasil (auto-generated)
```

Tidak perlu OFD.exe, Python, Qt, atau dependency lainnya.
# SecureOpenDialogDLL
