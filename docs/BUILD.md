# Cara Build SecureOpenDialog.dll

## Prasyarat

Anda membutuhkan **C compiler** — pilih salah satu:

### Opsi 1: MinGW-w64 (Rekomendasi — ringan)

Install via winget:
```cmd
winget install BrechtSanders.WinLibs.POSIX.UCRT
```

Atau download manual dari: https://www.mingw-w64.org/

Setelah install, pastikan `gcc` ada di PATH:
```cmd
gcc --version
```

### Opsi 2: MSVC Build Tools (lebih berat)

Download dari: https://visualstudio.microsoft.com/visual-cpp-build-tools/

Pilih "Desktop development with C++" workload.

---

## Struktur Project

```
SecureOpenDialogDLL/
├── src/
│   ├── main.c              ← Entry point + exported functions
│   ├── ini_parser.c        ← Parse .ini config
│   ├── ini_parser.h
│   ├── dialog.c            ← Custom Win32 dialog (ListView)
│   ├── dialog.h
│   ├── result_writer.c     ← Tulis .status file
│   └── result_writer.h
├── test/
│   ├── test_dll.c          ← Program test
│   ├── test_dll.exe        ← Compiled test
│   └── config.ini          ← Config untuk testing
├── exports.def             ← Nama fungsi yang di-export
├── build.bat               ← Script build otomatis
└── SecureOpenDialog.dll    ← Hasil build
```

---

## Build

### Cara Cepat (Otomatis)

```cmd
build.bat
```

Script ini akan:
1. Detect compiler (gcc atau cl)
2. Compile semua source files
3. Link menjadi SecureOpenDialog.dll
4. Tampilkan ukuran file hasil

### Cara Manual (MinGW)

```cmd
gcc -shared -O2 -o SecureOpenDialog.dll ^
    src/main.c src/ini_parser.c src/dialog.c src/result_writer.c ^
    exports.def ^
    -lole32 -loleaut32 -luuid -lshlwapi -lmpr -lcomctl32 -lshell32 ^
    -static -DUNICODE -D_UNICODE
```

### Cara Manual (MSVC)

Buka "Developer Command Prompt for VS", lalu:
```cmd
cl /LD /O2 /DUNICODE /D_UNICODE ^
    src/main.c src/ini_parser.c src/dialog.c src/result_writer.c ^
    /link /DEF:exports.def ^
    ole32.lib oleaut32.lib uuid.lib shlwapi.lib mpr.lib comctl32.lib shell32.lib
```

---

## Test

### Build test program:

```cmd
gcc -o test\test_dll.exe test\test_dll.c -static
```

### Jalankan test:

```cmd
copy SecureOpenDialog.dll test\
cd test
test_dll.exe config.ini
```

Dialog akan muncul. Pilih file atau Cancel, lalu lihat output di console.

### Verifikasi .status:

```cmd
type test\config.status
```

Harus menampilkan:
```ini
[Result]
Cancel=N
Filename=C:\path\to\selected\file.ext
```

---

## Troubleshooting

### "gcc not found"

MinGW belum di-install atau belum di PATH. Jalankan:
```cmd
winget install BrechtSanders.WinLibs.POSIX.UCRT
```

Lalu restart terminal.

### "undefined reference to ..."

Pastikan semua library di-link:
```
-lole32 -loleaut32 -luuid -lshlwapi -lmpr -lcomctl32 -lshell32
```

### DLL tidak bisa di-load dari bahasa lain

Pastikan:
1. `SecureOpenDialog.dll` ada di folder yang sama dengan .exe caller
2. Atau ada di folder yang ada di PATH
3. Arsitektur cocok: DLL 64-bit hanya bisa di-load oleh app 64-bit

### Dialog muncul tapi kosong

Pastikan `config.ini` ada dan `Directory` yang ditentukan valid/exists.

---

## Catatan

- DLL ini menggunakan **Win32 API murni** — tidak ada dependency external
- Ukuran DLL: ~75KB (sangat kecil)
- Kompatibel dengan Windows 7+ (membutuhkan Common Controls v6)
- Calling convention: `__stdcall` (standar untuk Windows DLL)
- Character set: ANSI untuk exported functions, internal menggunakan Unicode
