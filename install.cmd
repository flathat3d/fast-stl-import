@echo off
rem Install FastSTL for 3ds Max 2023 as a per-user plug-in bundle. No administrator rights needed.
rem Works from the source tree (after build.cmd plugin) or from the unzipped release (FastSTL.bundle next to this file).
rem Remove: delete %APPDATA%\Autodesk\ApplicationPlugins\FastSTL.bundle
setlocal
set HERE=%~dp0
set DST=%APPDATA%\Autodesk\ApplicationPlugins\FastSTL.bundle
tasklist /FI "IMAGENAME eq 3dsmax.exe" | find /i "3dsmax.exe" >nul && ( echo Close 3ds Max first: a running Max keeps the old plug-in locked. & exit /b 1 )
if exist "%HERE%FastSTL.bundle\Contents\bin\FastSTL.dli" (
  xcopy /e /i /y "%HERE%FastSTL.bundle" "%DST%" >nul || exit /b 1
) else (
  if not exist "%HERE%build\FastSTL.dli" ( echo build\FastSTL.dli missing: run build.cmd plugin first & exit /b 1 )
  if not exist "%DST%\Contents\bin" mkdir "%DST%\Contents\bin"
  copy /y "%HERE%bundle\PackageContents.xml" "%DST%\PackageContents.xml" >nul || exit /b 1
  copy /y "%HERE%build\FastSTL.dli" "%DST%\Contents\bin\FastSTL.dli" >nul || exit /b 1
)
echo installed: %DST%
echo Start 3ds Max 2023, then File ^> Import and pick "FastSTL (*.STL)".
