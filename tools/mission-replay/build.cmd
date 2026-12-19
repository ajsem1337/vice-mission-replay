@echo off
rem Builds and self-checks MissionReplay.asi with Visual Studio 2022 Build Tools.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /EHsc /std:c++17 /W4 /DMR_SELFTEST MissionReplay.cpp /Fo:build\ /Fe:build\mr_selftest.exe || exit /b 1
build\mr_selftest.exe || exit /b 1
cl /nologo /O2 /EHsc /std:c++17 /W4 /MT /LD MissionReplay.cpp /Fo:build\ /Fe:build\MissionReplay.asi user32.lib shell32.lib || exit /b 1
rem The same plugin, but without the browser, against a fake ViceHook and a fake VISE Menu, for 23 seconds.
if exist build\fake rmdir /s /q build\fake
mkdir build\fake\MissionReplay
cl /nologo /EHsc /std:c++17 /W4 /MT /LD /DMR_NOBROWSER MissionReplay.cpp /Fo:build\ /Fe:build\fake\MissionReplay.asi user32.lib shell32.lib || exit /b 1
cl /nologo /EHsc /std:c++17 /W4 /MT /LD /D_USRDLL fakehost.cpp /Fo:build\ /Fe:build\fake\ViceHook.dll user32.lib gdi32.lib || exit /b 1
cl /nologo /EHsc /std:c++17 /W4 /MT /LD /DFAKE_MENU fakehost.cpp /Fo:build\ /Fe:build\fake\vise-menu.asi || exit /b 1
cl /nologo /EHsc /std:c++17 /W4 /MT fakehost.cpp /Fo:build\ /Fe:build\fake\fakehost.exe || exit /b 1
copy /y ..\stages\stages.txt build\fake\MissionReplay >nul
xcopy /q /y /i ui build\fake\MissionReplay\ui >nul
rem A second run at the same time: an older ViceHook without own fonts, and no pictures.
if exist build\old rmdir /s /q build\old
xcopy /q /y /i /e build\fake build\old >nul
rmdir /s /q build\old\MissionReplay\ui
cl /nologo /EHsc /std:c++17 /W4 /MT /LD /D_USRDLL /DOLD_HOOK fakehost.cpp /Fo:build\ /Fe:build\old\ViceHook.dll user32.lib gdi32.lib || exit /b 1
start "" /b /d build\old cmd /c ".\fakehost.exe > out.txt"
pushd build\fake
.\fakehost.exe || exit /b 1
popd
ping -n 4 127.0.0.1 >nul
findstr /c:"fake game: passed" build\old\out.txt || (type build\old\out.txt & exit /b 1)
rem The scripts that copy the saves and put them back, in a test folder.
powershell -NoProfile -ExecutionPolicy Bypass -File ..\test-saves.ps1 || exit /b 1
