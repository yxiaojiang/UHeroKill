@echo off
chcp 65001 >nul
REM 用途：以 UTF-8 编码调用 Ue5Tool.py 执行本机 UE 5.4.3 HeroKillEditor 编译
setlocal
set "PYTHONUTF8=1"
set "PYTHONIOENCODING=utf-8"
pushd "%~dp0..\.."

where python >nul 2>nul
if not errorlevel 1 goto RUN_PYTHON

where py >nul 2>nul
if not errorlevel 1 goto RUN_PY_LAUNCHER

echo [错误] 未找到 Python 3，无法执行 UE5 编译脚本。
set "RESULT=1"
goto FINISH

:RUN_PYTHON
python "Tools\Scripts\Ue5Tool.py" build %*
set "RESULT=%ERRORLEVEL%"
goto FINISH

:RUN_PY_LAUNCHER
py -3 "Tools\Scripts\Ue5Tool.py" build %*
set "RESULT=%ERRORLEVEL%"

:FINISH
popd
exit /b %RESULT%
