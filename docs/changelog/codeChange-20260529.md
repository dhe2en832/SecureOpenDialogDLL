# Code Changes Summary — SecureOpenDialogDLL

## 29 Mei 2026

### 🧪 Tests

#### 1. test/ [20260529_111521]
**Fungsi:** unstaged changes  
**Perubahan:** Pembaruan kode  

---

### 📖 Documentation

#### 1. README.md [20260529_110913]
**Fungsi:** Module README  
**Perubahan:** Tambah IFileDialog COM  
**Lines:** 1-89

```c
// Line 1:
+ # SecureOpenDialogDLL
+ 
+ DLL native Windows yang menampilkan file dialog (Open/Save) menggunakan IFileDialog COM API.
+ Tanpa dependency external — hanya Win32 API murni.
+ 
+ ## Cara Kerja
+ 
+ 1. Caller memanggil `ShowFileDialog("config.ini")` 
+ 2. DLL membaca config.ini → parse parameter
+ 3. DLL menampilkan IFileDialog (native Windows dialog)
+ 4. User memilih file → DLL menulis hasil ke config.status
+ 5. DLL return filename ke caller
+ 
+ ## Fitur
+ 
+ - Mode Open dan Save
+ - File filters (multiple)
+ - Initial directory
+ - Default filename
+ - Multi-select (Open mode)
+ - Custom title
+ - Parent window attachment (modal)
+ - Hasil ditulis ke .status file (format sama dengan OFD.exe)
+ - UNC path resolution untuk network drives
  // ... (truncated)
+ Cancel=N
+ Filename=C:\Users\document.txt
+ ```
+ 
+ ## Build
+ 
+ ```bash
+ # MinGW
+ gcc -shared -o SecureOpenDialog.dll src/main.c src/ini_parser.c src/dialog.c src/result_writer.c -lole32 -loleaut32 -luuid -lshlwapi -lcomdlg32 -static -DUNICODE -D_UNICODE
+ 
+ # MSVC
+ cl /LD /O2 /DUNICODE /D_UNICODE src/main.c src/ini_parser.c src/dialog.c src/result_writer.c /link ole32.lib oleaut32.lib uuid.lib shlwapi.lib comdlg32.lib /DEF:exports.def
+ ```
+ 
+ ## Deployment
+ 
+ ```
+ myapp/
+ ├── SecureOpenDialog.dll   ← DLL ini saja
+ ├── config.ini             ← Konfigurasi
+ └── config.status          ← Hasil (auto-generated)
+ ```
+ 
+ Tidak perlu OFD.exe, Python, Qt, atau dependency lainnya.
+ # SecureOpenDialogDLL
```

---

#### 2. docs/ [20260529_111521]
**Fungsi:** unstaged changes  
**Perubahan:** Pembaruan kode  

---

### ⚙️ Others

#### 1. build.bat [20260529_111521]
**Fungsi:** Build script  
**Perubahan:** Pembaruan kode  

---

#### 2. exports.def [20260529_111521]
**Fungsi:** DLL export definitions  
**Perubahan:** Pembaruan kode  

---

#### 3. src/ [20260529_111521]
**Fungsi:** unstaged changes  
**Perubahan:** Pembaruan kode  

---

## 📊 **Summary**
- **🧪 Tests:** 1 item
- **📖 Documentation:** 2 items
- **⚙️ Others:** 3 items
- **Total Files Modified:** 6
- **Main Focus:** ⚙️ Others
