@echo off
rem Build FastSTL with the compiler the 3ds Max 2023 SDK asks for (Visual Studio 2019, v142 / MSVC 14.29).
rem   build.cmd bench   -> build\stl_bench.exe  (stand-alone check, no Max needed)
rem   build.cmd plugin  -> build\FastSTL.dli    (3ds Max 2023 import plug-in)
rem Needs: 3ds Max 2023 SDK in its default folder, VS 2019 Build Tools with the v142 toolset.
setlocal
set HERE=%~dp0
if not defined MAXSDK set MAXSDK=C:\Program Files\Autodesk\3ds Max 2023 SDK\maxsdk
if not defined VCVARS set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat
call "%VCVARS%" -vcvars_ver=14.29 >nul || exit /b 1
if not exist "%HERE%build" mkdir "%HERE%build"
cd /d "%HERE%build"
set COMMON=/nologo /utf-8 /O2 /MD /EHa /GR /std:c++17 /fp:precise /W3 /DUNICODE /D_UNICODE /DNDEBUG /DWIN32 /DWIN64 /D_WINDOWS /D_CRT_SECURE_NO_DEPRECATE /wd4244 /wd4018 /wd4819

if /i "%1"=="bench" (
  cl %COMMON% /I"%HERE%src" "%HERE%tools\stl_bench.cpp" /Fe:stl_bench.exe || exit /b 1
  exit /b 0
)
if /i "%1"=="plugin" (
  cl %COMMON% /LD /D_USRDLL /D_ADESK_3DSMAX_WINDOWS_ /DWINVER=0x0601 /D_WIN32_WINNT=0x0601 /DISOLATION_AWARE_ENABLED=1 /DMODULE_NAME=FastSTL.dli ^
     /I"%MAXSDK%\include" /I"%MAXSDK%\include\geom" "%HERE%src\faststl_max.cpp" ^
     /Fe:FastSTL.dli /link /DEF:"%HERE%src\faststl_max.def" /LIBPATH:"%MAXSDK%\lib\x64\Release" ^
     core.lib geom.lib mesh.lib maxutil.lib user32.lib || exit /b 1
  exit /b 0
)
echo usage: build.cmd bench^|plugin
exit /b 2
