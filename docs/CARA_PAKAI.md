# Cara Pakai SecureOpenDialog.dll

## Ringkasan

SecureOpenDialog.dll adalah DLL native Windows yang menampilkan file dialog (Open/Save) dengan restriction keamanan. Dialog menggunakan IFileDialog (Windows native) dengan tambahan proteksi.

---

## Exported Functions

### 1. ShowFileDialog

```c
int __stdcall ShowFileDialog(const char* iniPath);
```

Tampilkan dialog berdasarkan konfigurasi .ini. Hasil ditulis ke file .status.

**Parameter:**
- `iniPath` — Path lengkap ke file .ini konfigurasi

**Return:**
- `0` — Success (file dipilih, lihat .status)
- `1` — User menekan Cancel
- `-1` — Error (file .ini tidak ditemukan atau dialog gagal)
- `-2` — Error (tidak bisa baca .status)

**Contoh:**
```c
int ret = ShowFileDialog("C:\\myapp\\config.ini");
// Baca hasil dari config.status
```

---

### 2. ShowFileDialogEx

```c
int __stdcall ShowFileDialogEx(
    const char* iniPath,
    char* resultBuffer,
    int bufferSize
);
```

Sama seperti ShowFileDialog, tapi langsung return filename ke buffer.

**Parameter:**
- `iniPath` — Path ke file .ini
- `resultBuffer` — Buffer untuk menerima filename hasil
- `bufferSize` — Ukuran buffer (minimal 512 byte disarankan)

**Return:** Sama seperti ShowFileDialog

**Contoh:**
```c
char result[1024] = "";
int ret = ShowFileDialogEx("config.ini", result, 1024);
if (ret == 0) {
    printf("File dipilih: %s\n", result);
}
```

---

### 3. GetSelectedFiles

```c
int __stdcall GetSelectedFiles(
    const char* iniPath,
    char* resultBuffer,
    int bufferSize
);
```

Baca semua filename dari .status (untuk multiselect).

**Parameter:**
- `iniPath` — Path ke .ini (untuk derive path .status)
- `resultBuffer` — Buffer untuk menerima filenames (dipisah `\n`)
- `bufferSize` — Ukuran buffer

**Return:**
- Positif — Jumlah file yang ditemukan
- Negatif — Error

---

## Format File .ini (Input)

```ini
[Parameters]
Mode=Open
Title=Pilih File
Directory=C:\Users\Documents
FileName=default.txt
FileFilters={{"Text Files (*.txt)","*.txt"},{"All Files (*.*)","*.*"}}
ButtonCaption=Open
MultiSelect=false
```

### Parameter:

| Key | Nilai | Keterangan |
|-----|-------|------------|
| Mode | `Open` atau `Save` | Mode dialog |
| Title | string | Judul window dialog |
| Directory | path | Folder awal saat dialog dibuka |
| FileName | string | Nama file default di field filename |
| FileFilters | format khusus | Filter tipe file (lihat contoh) |
| ButtonCaption | string | Teks tombol aksi (default: "Open") |
| MultiSelect | `true`/`false` | Izinkan pilih banyak file (mode Open) |

### Format FileFilters:

```
{{"Label 1","pattern1"},{"Label 2","pattern2"}}
```

Contoh:
```
{{"BRW Files (*.brw)","*.brw"},{"All Files (*.*)","*.*"}}
```

---

## Format File .status (Output)

Setelah dialog ditutup, DLL menulis file `.status` (nama sama dengan .ini, ekstensi diganti):

**User memilih file:**
```ini
[Result]
Cancel=N
Filename=C:\Users\Documents\report.pdf
```

**User cancel:**
```ini
[Result]
Cancel=Y
Filename=
```

**Multiselect:**
```ini
[Result]
Cancel=N
Filename1=C:\file1.txt
Filename2=C:\file2.txt
Filename3=C:\file3.txt
```

---

## Contoh Pemanggilan dari Berbagai Bahasa

### xHarbour / Harbour

```harbour
DECLARE INTEGER ShowFileDialogEx IN SecureOpenDialog.dll ;
    STRING cIniPath, STRING @cResult, INTEGER nBufSize

FUNCTION OpenFile()
    LOCAL cResult := SPACE(1024)
    LOCAL nRet

    nRet := ShowFileDialogEx("C:\myapp\config.ini", @cResult, 1024)

    DO CASE
    CASE nRet == 0
        ? "File dipilih:", ALLTRIM(cResult)
    CASE nRet == 1
        ? "User membatalkan"
    OTHERWISE
        ? "Error:", nRet
    ENDCASE
RETURN NIL
```

### Delphi / Free Pascal

```pascal
function ShowFileDialogEx(
    iniPath: PAnsiChar;
    resultBuf: PAnsiChar;
    bufSize: Integer
): Integer; stdcall; external 'SecureOpenDialog.dll';

procedure TForm1.BtnOpenClick(Sender: TObject);
var
    buf: array[0..1023] of AnsiChar;
    ret: Integer;
begin
    ret := ShowFileDialogEx('config.ini', @buf[0], SizeOf(buf));
    if ret = 0 then
        ShowMessage('File: ' + String(buf))
    else if ret = 1 then
        ShowMessage('Cancelled');
end;
```

### VB6

```vb
Private Declare Function ShowFileDialogEx Lib "SecureOpenDialog.dll" ( _
    ByVal iniPath As String, _
    ByVal resultBuffer As String, _
    ByVal bufferSize As Long) As Long

Private Sub Command1_Click()
    Dim result As String
    Dim ret As Long
    
    result = Space$(1024)
    ret = ShowFileDialogEx("config.ini", result, 1024)
    
    If ret = 0 Then
        MsgBox "File: " & Trim$(result)
    ElseIf ret = 1 Then
        MsgBox "Cancelled"
    End If
End Sub
```

### C# (.NET)

```csharp
using System.Runtime.InteropServices;
using System.Text;

class SecureDialog
{
    [DllImport("SecureOpenDialog.dll", CallingConvention = CallingConvention.StdCall, CharSet = CharSet.Ansi)]
    static extern int ShowFileDialogEx(string iniPath, StringBuilder resultBuffer, int bufferSize);

    public static string OpenFile(string iniPath)
    {
        var buf = new StringBuilder(1024);
        int ret = ShowFileDialogEx(iniPath, buf, buf.Capacity);
        
        if (ret == 0) return buf.ToString();
        if (ret == 1) return null; // cancelled
        throw new Exception($"Dialog error: {ret}");
    }
}
```

### Python (ctypes)

```python
import ctypes

dll = ctypes.CDLL("SecureOpenDialog.dll")
dll.ShowFileDialogEx.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int]
dll.ShowFileDialogEx.restype = ctypes.c_int

buf = ctypes.create_string_buffer(1024)
ret = dll.ShowFileDialogEx(b"config.ini", buf, 1024)

if ret == 0:
    print(f"File: {buf.value.decode()}")
elif ret == 1:
    print("Cancelled")
```

---

## Error Codes

| Code | Arti |
|------|------|
| 0 | Success — file dipilih |
| 1 | Cancelled — user menekan Cancel |
| -1 | Error — .ini tidak ditemukan atau dialog gagal tampil |
| -2 | Error — tidak bisa baca/tulis .status file |
| -3 | Error — timeout (dialog tidak ditutup dalam 10 menit) |
