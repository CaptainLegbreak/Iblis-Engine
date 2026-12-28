@echo off
rem Builds Iblis Engine with the Adventure Mode patches (branch shopkeepers-0716) and puts it here as IblisEngine64-Uber.exe.
rem Needs Git, Python 3, and Visual Studio 2022 with "Desktop development with C++" (it brings CMake and Ninja).
setlocal
if not defined BRANCH set "BRANCH=shopkeepers-0716"
set "HERE=%~dp0"
set "SRC=%USERPROFILE%\Iblis-Engine-uber"
if not exist "%HERE%d2data.mpq" echo Put this file in your Diablo II folder, the one with d2data.mpq. & goto fail
where git >nul 2>nul || (echo Git isn't installed. & goto fail)
rem the patches are applied with "patch", which comes with Git
set "GITBIN="
for /f "delims=" %%G in ('where git') do if exist "%%~dpG..\usr\bin\patch.exe" set "GITBIN=%%~dpG..\usr\bin"
if not defined GITBIN (echo Can't find patch.exe, which comes with Git for Windows. & goto fail)
set "PY=python"
where py >nul 2>nul && set "PY=py -3"
rem Visual Studio's compiler, CMake and Ninja. Ninja, because the engine's build doesn't work from a Visual Studio project
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS="
if exist "%VSW%" for /f "usebackq delims=" %%V in (`"%VSW%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%V"
if not defined VS echo Visual Studio 2022 with "Desktop development with C++" wasn't found. & goto fail
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || goto fail
set "PATH=%PATH%;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"
where cl >nul 2>nul || (echo The C++ compiler wasn't found. Install "Desktop development with C++" in Visual Studio. & goto fail)
where cmake >nul 2>nul || (echo CMake wasn't found. Add "C++ CMake tools for Windows" in the Visual Studio Installer. & goto fail)
where ninja >nul 2>nul || (echo Ninja wasn't found. Add "C++ CMake tools for Windows" in the Visual Studio Installer. & goto fail)

if exist "%SRC%\.git" (
  git -C "%SRC%" fetch origin %BRANCH% || goto fail
  git -C "%SRC%" checkout -f -B %BRANCH% FETCH_HEAD || goto fail
) else (
  git clone -c core.autocrlf=false --depth 1 --branch %BRANCH% https://github.com/CaptainLegbreak/Iblis-Engine.git "%SRC%" || goto fail
)
cd /d "%SRC%" || goto fail
rem Git's own patch before any other, for this step alone: its folder has a link.exe too
setlocal
set "PATH=%GITBIN%;%PATH%"
%PY% tools\x64_apply.py
if errorlevel 1 (endlocal & goto fail)
endlocal
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -S . -B build-uber || goto fail
cmake --build build-uber --target Game || goto fail
if not exist "build-uber\Game.exe" echo The build ended without a Game.exe. & goto fail
copy /y "build-uber\Game.exe" "%HERE%IblisEngine64-Uber.exe" || goto fail
echo.
echo Done. Start "Play Uber Iblis.cmd".
pause
exit /b 0

:fail
echo.
echo It stopped. Copy the lines above and send them to Claude.
pause
exit /b 1
