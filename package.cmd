@echo off
rem Make the release zip: dist\FastSTL_<version>_Max2023.zip  (FastSTL.bundle + install.cmd + README.txt)
rem   package.cmd 0.1.0
setlocal
set HERE=%~dp0
set VER=%1
if "%VER%"=="" ( echo usage: package.cmd ^<version^> & exit /b 2 )
if not exist "%HERE%build\FastSTL.dli" ( echo build\FastSTL.dli missing: run build.cmd plugin first & exit /b 1 )
set STAGE=%HERE%build\stage
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%\FastSTL.bundle\Contents\bin"
copy /y "%HERE%bundle\PackageContents.xml" "%STAGE%\FastSTL.bundle\" >nul
copy /y "%HERE%build\FastSTL.dli" "%STAGE%\FastSTL.bundle\Contents\bin\" >nul
copy /y "%HERE%install.cmd" "%STAGE%\" >nul
copy /y "%HERE%bundle\README.txt" "%STAGE%\" >nul
if not exist "%HERE%dist" mkdir "%HERE%dist"
powershell -NoProfile -Command "Compress-Archive -Force -Path '%STAGE%\*' -DestinationPath '%HERE%dist\FastSTL_%VER%_Max2023.zip'" || exit /b 1
echo %HERE%dist\FastSTL_%VER%_Max2023.zip
