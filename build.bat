@echo off
echo ============================================
echo   Building SecureOpenDialog.dll
echo ============================================
echo.

:: Try MinGW first
where gcc >nul 2>&1
if %ERRORLEVEL% == 0 (
    echo Compiler: MinGW (gcc)
    echo.
    gcc -shared -O2 -o SecureOpenDialog.dll ^
        src/main.c src/ini_parser.c src/dialog.c src/result_writer.c ^
        exports.def ^
        -lole32 -loleaut32 -luuid -lshlwapi -lmpr -lcomdlg32 ^
        -static -DUNICODE -D_UNICODE
    if %ERRORLEVEL% == 0 (
        echo.
        echo ============================================
        echo   SUCCESS: SecureOpenDialog.dll created!
        echo ============================================
        dir SecureOpenDialog.dll
    ) else (
        echo.
        echo FAILED: Compilation error
    )
    goto :done
)

:: Try MSVC
where cl >nul 2>&1
if %ERRORLEVEL% == 0 (
    echo Compiler: MSVC (cl)
    echo.
    cl /LD /O2 /DUNICODE /D_UNICODE ^
        src/main.c src/ini_parser.c src/dialog.c src/result_writer.c ^
        /link /DEF:exports.def ^
        ole32.lib oleaut32.lib uuid.lib shlwapi.lib mpr.lib comdlg32.lib
    if %ERRORLEVEL% == 0 (
        echo.
        echo ============================================
        echo   SUCCESS: SecureOpenDialog.dll created!
        echo ============================================
    ) else (
        echo.
        echo FAILED: Compilation error
    )
    goto :done
)

echo ERROR: No C compiler found!
echo.
echo Install one of:
echo   - MinGW-w64: https://www.mingw-w64.org/
echo   - MSVC Build Tools: https://visualstudio.microsoft.com/visual-cpp-build-tools/
echo.

:done
echo.
pause
