@echo off
rem Runs mcg on a private desktop through bgrun (docs/running.md).
rem   tools\run_visible.cmd [bgrun options] -- [mcg options]
rem BGRUN names the bgrun launcher (a file or its folder); without it, ..\bgrun beside this checkout is used.
rem MCG names the program (default build\mcg.exe), MCG_GAME the game folder (default game\install),
rem MCG_WRITE_DIR the folder the game writes to (default: a new one under %TEMP%).
setlocal EnableDelayedExpansion
set "HERE=%~dp0.."
if not defined BGRUN set "BGRUN=%HERE%\..\bgrun"
if exist "%BGRUN%\bgrun" set "BGRUN=%BGRUN%\bgrun"
if not exist "%BGRUN%" (
  echo run_visible: bgrun not found: set BGRUN to its launcher or folder, or clone it beside this checkout 1>&2
  exit /b 2
)
if not defined MCG set "MCG=%HERE%\build\mcg.exe"
if not defined MCG_GAME set "MCG_GAME=%HERE%\game\install"
if not defined MCG_WRITE_DIR set "MCG_WRITE_DIR=%TEMP%\mcg-visible-%RANDOM%%RANDOM%"
set "OPTS="
:opts
if "%~1"=="" goto run
if "%~1"=="--" (
  shift
  goto run
)
set "OPTS=!OPTS! %1"
shift
goto opts
:run
set "REST="
:rest
if "%~1"=="" goto go
set "REST=!REST! %1"
shift
goto rest
:go
python "%BGRUN%" !OPTS! -- "%MCG%" --game "%MCG_GAME%" --write-dir "%MCG_WRITE_DIR%" !REST!
exit /b %ERRORLEVEL%
