@echo off
REM 安装libusb库并修复编译错误的批处理脚本
REM 适用于Windows 11 24H2系统

setlocal enabledelayedexpansion

REM 项目根目录
set PROJECT_ROOT=f:\音频互转\usb_audio_streamer

REM 创建必要的目录结构
mkdir "%PROJECT_ROOT%\libs\libusb\include" 2>nul
mkdir "%PROJECT_ROOT%\libs\libusb\lib" 2>nul

REM 检查是否已有libusb头文件
if exist "%PROJECT_ROOT%\libs\libusb-1.0\libusb.h" (
    echo 发现已存在的libusb头文件，正在复制...
    copy "%PROJECT_ROOT%\libs\libusb-1.0\libusb.h" "%PROJECT_ROOT%\libs\libusb\include\libusb-1.0\libusb.h" 2>nul
    if errorlevel 1 (
        mkdir "%PROJECT_ROOT%\libs\libusb\include\libusb-1.0" 2>nul
        copy "%PROJECT_ROOT%\libs\libusb-1.0\libusb.h" "%PROJECT_ROOT%\libs\libusb\include\libusb-1.0\libusb.h"
    )
) else (
    echo 提示：未找到libusb头文件，请从libusb官网下载Windows二进制发行版。
    echo 下载地址：https://libusb.info/
    echo 下载后解压并将头文件复制到：%PROJECT_ROOT%\libs\libusb\include\libusb-1.0\
    echo 将库文件复制到：%PROJECT_ROOT%\libs\libusb\lib\
)

REM 检查是否已有libusb库文件
if exist "%PROJECT_ROOT%\libs\libusb-1.0\x64\dll\libusb-1.0.dll" (
    echo 发现已存在的libusb库文件，正在复制...
    copy "%PROJECT_ROOT%\libs\libusb-1.0\x64\dll\libusb-1.0.dll" "%PROJECT_ROOT%\libs\libusb\lib\"
    copy "%PROJECT_ROOT%\libs\libusb-1.0\x64\lib\libusb-1.0.lib" "%PROJECT_ROOT%\libs\libusb\lib\"
)

if exist "%PROJECT_ROOT%\libs\libusb-1.0\MS64\dll\libusb-1.0.dll" (
    copy "%PROJECT_ROOT%\libs\libusb-1.0\MS64\dll\libusb-1.0.dll" "%PROJECT_ROOT%\libs\libusb\lib\"
    copy "%PROJECT_ROOT%\libs\libusb-1.0\MS64\lib\libusb-1.0.lib" "%PROJECT_ROOT%\libs\libusb\lib\"
)

REM 修复config_manager.cpp中的语法错误
set CONFIG_FILE=%PROJECT_ROOT%\src\config_manager.cpp

REM 检查文件是否存在
if not exist "%CONFIG_FILE%" (
    echo 错误：未找到config_manager.cpp文件
    pause
    exit /b 1
)

REM 创建备份
copy "%CONFIG_FILE%" "%CONFIG_FILE%.bak" >nul

REM 修复语法错误（主要是修复字符编码问题）
REM 这里我们使用PowerShell来进行更复杂的文本处理
echo 正在修复config_manager.cpp中的语法错误...
powershell -Command "
$content = Get-Content -Path '%CONFIG_FILE%' -Encoding UTF8
$content = $content -replace '\\xE4\\xB8\\xAD\\xE6\\x96\\x87', ''
$content = $content -replace '\xef\xbb\xbf', ''
Set-Content -Path '%CONFIG_FILE%' -Value $content -Encoding UTF8
"

REM 显示完成信息
echo.
echo =======================================================
echo libusb库安装和编译错误修复脚本执行完成

echo 请检查以下事项：
echo 1. 确保libusb头文件已正确放置在：%PROJECT_ROOT%\libs\libusb\include\libusb-1.0\libusb.h

echo 2. 确保libusb库文件已正确放置在：%PROJECT_ROOT%\libs\libusb\lib\

echo 3. config_manager.cpp文件已修复可能的语法错误

echo 如果仍有编译错误，请尝试以下操作：
echo - 确保已安装Visual Studio（推荐2022或更高版本）
echo - 确保已安装CMake（推荐3.15或更高版本）
echo - 从官网下载最新的libusb Windows二进制发行版

echo 要重新编译项目，请在build目录中运行：
echo cmake --build . --config Release

echo =======================================================
pause