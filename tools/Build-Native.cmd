@echo off
setlocal
chcp 65001 >nul
call "%~1" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
set "COMMONLIBF4_ROOT=%~2"
cd /d "%~3"
if /i not "%~5"=="skip-tests" (
    cl /nologo /std:c++latest /utf-8 /EHsc /W4 /WX /I"%~3\src\native\src" "%~3\tests\core_tests.cpp" "%~3\src\native\src\PowerArmorCore\Repository.cpp" "%~3\src\native\src\PowerArmorPersistence\Codec.cpp" /Fo"%~3\build\tests/" /Fe"%~3\build\tests\core_tests.exe"
    if errorlevel 1 exit /b 1
    "%~3\build\tests\core_tests.exe"
    if errorlevel 1 exit /b 1
)
cd /d "%~3\src\native"
xmake f -c -y --toolchain=msvc -m releasedbg
if errorlevel 1 exit /b 1
set "APAM_REBUILD="
if "%~4"=="rebuild" set "APAM_REBUILD=-r"
xmake build -y %APAM_REBUILD% -j2 AozoraPowerArmorManager
if errorlevel 1 exit /b 1
exit /b 0

