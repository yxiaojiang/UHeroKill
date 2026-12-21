@echo off
chcp 65001 >nul
REM 用途：以 UTF-8 编码调用 StaticGuard.py 执行行数、Core 纯内存与确定性等静态红线检查
setlocal
set "PYTHONUTF8=1"
set "PYTHONIOENCODING=utf-8"
pushd "%~dp0..\.."

where python >nul 2>nul
if not errorlevel 1 goto RUN_PYTHON

where py >nul 2>nul
if not errorlevel 1 goto RUN_PY_LAUNCHER

echo [错误] 未找到 Python 3，无法执行静态红线检查脚本。
set "RESULT=2"
goto FINISH

:RUN_PYTHON
python "Tools\Scripts\StaticGuard.py" %*
set "RESULT=%ERRORLEVEL%"
goto FINISH

:RUN_PY_LAUNCHER
py -3 "Tools\Scripts\StaticGuard.py" %*
set "RESULT=%ERRORLEVEL%"

:FINISH
popd
exit /b %RESULT%
