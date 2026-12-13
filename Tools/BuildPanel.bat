@echo off
chcp 65001 >nul
REM 用途：以 UTF-8 编码启动 HeroKill 本地回环构建面板
setlocal
set "PYTHONUTF8=1"
set "PYTHONIOENCODING=utf-8"
pushd "%~dp0.."

where python >nul 2>nul
if not errorlevel 1 goto RUN_PYTHON

where py >nul 2>nul
if not errorlevel 1 goto RUN_PY_LAUNCHER

echo [错误] 未找到 Python 3，请安装 Python 3 后重试。
popd
pause
exit /b 1

:RUN_PYTHON
python Tools\Scripts\BuildPanelServer.py
set "RESULT=%ERRORLEVEL%"
goto FINISH

:RUN_PY_LAUNCHER
py -3 Tools\Scripts\BuildPanelServer.py
set "RESULT=%ERRORLEVEL%"

:FINISH
popd
if not "%RESULT%"=="0" pause
exit /b %RESULT%
