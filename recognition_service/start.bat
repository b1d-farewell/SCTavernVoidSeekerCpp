@echo off
chcp 65001 >nul
echo ====================================
echo 星际酒馆识别服务启动脚本
echo ====================================
echo.

REM 检查 Python
python --version >nul 2>&1
if errorlevel 1 (
    echo [错误] 未找到 Python，请先安装 Python 3.7+
    pause
    exit /b 1
)

echo [1/3] 检查依赖包...
python -c "import flask" 2>nul
if errorlevel 1 (
    echo [安装] 安装依赖包...
    pip install -r requirements.txt
    if errorlevel 1 (
        echo [错误] 依赖安装失败
        pause
        exit /b 1
    )
) else (
    echo [✓] 依赖包已安装
)

echo.
echo [2/3] 检查模板目录...
if not exist "templates\tavern" (
    echo [创建] 创建模板目录...
    mkdir templates\tavern
)

set /a template_count=0
for %%f in (templates\tavern\*.png templates\tavern\*.jpg) do set /a template_count+=1

if %template_count% EQU 0 (
    echo [警告] templates\tavern\ 目录为空
    echo [提示] 请参考 TEMPLATES_GUIDE.md 制作模板图像
    echo.
) else (
    echo [✓] 找到 %template_count% 个模板图像
)

echo.
echo [3/3] 启动服务...
echo [监听] http://localhost:5000
echo [提示] 按 Ctrl+C 停止服务
echo.
echo ====================================
echo.

python app.py

pause

