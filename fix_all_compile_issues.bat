@echo off
REM 修复所有编译问题的批处理脚本
REM 适用于Windows 11 24H2系统

setlocal enabledelayedexpansion

REM 项目根目录
set PROJECT_ROOT=f:\音频互转\usb_audio_streamer

REM ============== 步骤1：修复文件编码问题 ==============
echo 正在修复所有源文件的字符编码问题...

REM 使用PowerShell将所有源文件转换为UTF-8编码
powershell -Command "
$files = Get-ChildItem -Path '%PROJECT_ROOT%\src', '%PROJECT_ROOT%\include' -Recurse -Include *.cpp, *.h
foreach ($file in $files) {
    Write-Host '正在处理: ' $file.FullName
    $content = Get-Content -Path $file.FullName -Raw
    [System.IO.File]::WriteAllText($file.FullName, $content, [System.Text.Encoding]::UTF8)
}
"

REM ============== 步骤2：修复libusb库文件结构 ==============
echo.
echo 正在创建正确的libusb库文件结构...

REM 创建必要的目录结构
mkdir "%PROJECT_ROOT%\libs\libusb\include\libusb-1.0" 2>nul
mkdir "%PROJECT_ROOT%\libs\libusb\lib" 2>nul

REM 检查是否已有libusb头文件
if exist "%PROJECT_ROOT%\libs\libusb-1.0\libusb.h" (
    echo 发现已存在的libusb头文件，正在复制...
    copy "%PROJECT_ROOT%\libs\libusb-1.0\libusb.h" "%PROJECT_ROOT%\libs\libusb\include\libusb-1.0\libusb.h"
) else (
    echo 警告：未找到libusb头文件！请从官网下载并放置到正确位置。
    echo 下载地址：https://libusb.info/
    echo 请将下载的libusb-1.0头文件复制到：%PROJECT_ROOT%\libs\libusb\include\libusb-1.0\libusb.h
)

REM 检查常见的libusb库文件路径
set LIBUSB_DLL_PATHS=
set LIBUSB_DLL_PATHS=%LIBUSB_DLL_PATHS%;"%PROJECT_ROOT%\libs\libusb-1.0\x64\dll\libusb-1.0.dll"
set LIBUSB_DLL_PATHS=%LIBUSB_DLL_PATHS%;"%PROJECT_ROOT%\libs\libusb-1.0\MS64\dll\libusb-1.0.dll"
set LIBUSB_DLL_PATHS=%LIBUSB_DLL_PATHS%;"%PROJECT_ROOT%\libs\libusb-1.0\Win64\dll\libusb-1.0.dll"
set LIBUSB_DLL_PATHS=%LIBUSB_DLL_PATHS%;"%PROJECT_ROOT%\libs\libusb-1.0\dll\libusb-1.0.dll"

set LIBUSB_LIB_PATHS=
set LIBUSB_LIB_PATHS=%LIBUSB_LIB_PATHS%;"%PROJECT_ROOT%\libs\libusb-1.0\x64\lib\libusb-1.0.lib"
set LIBUSB_LIB_PATHS=%LIBUSB_LIB_PATHS%;"%PROJECT_ROOT%\libs\libusb-1.0\MS64\lib\libusb-1.0.lib"
set LIBUSB_LIB_PATHS=%LIBUSB_LIB_PATHS%;"%PROJECT_ROOT%\libs\libusb-1.0\Win64\lib\libusb-1.0.lib"
set LIBUSB_LIB_PATHS=%LIBUSB_LIB_PATHS%;"%PROJECT_ROOT%\libs\libusb-1.0\lib\libusb-1.0.lib"

REM 复制DLL文件
for %%f in (%LIBUSB_DLL_PATHS%) do (
    if exist %%f (
        echo 发现libusb-1.0.dll，正在复制...
        copy %%f "%PROJECT_ROOT%\libs\libusb\lib\"
        goto dll_found
    )
)

echo 警告：未找到libusb-1.0.dll文件！
:dll_found

REM 复制LIB文件
for %%f in (%LIBUSB_LIB_PATHS%) do (
    if exist %%f (
        echo 发现libusb-1.0.lib，正在复制...
        copy %%f "%PROJECT_ROOT%\libs\libusb\lib\"
        goto lib_found
    )
)

echo 警告：未找到libusb-1.0.lib文件！
:lib_found

REM ============== 步骤3：清理并重新编译项目 ==============
echo.
echo 正在清理并准备重新编译项目...

REM 清理build目录
if exist "%PROJECT_ROOT%\build" (
    rd /s /q "%PROJECT_ROOT%\build"
)

mkdir "%PROJECT_ROOT%\build"

REM 生成Visual Studio解决方案
powershell -Command "Set-Location -Path '%PROJECT_ROOT%\build'; cmake .. -G 'Visual Studio 17 2022' -A x64"

REM 编译项目（可选，您也可以手动在Visual Studio中打开解决方案进行编译）
REM powershell -Command "Set-Location -Path '%PROJECT_ROOT%\build'; cmake --build . --config Release"

REM ============== 完成信息 ==============
echo.
echo =======================================================
echo 编译问题修复脚本执行完成！
echo.
echo 主要完成了以下工作：
echo 1. 修复了所有源文件的字符编码问题（转换为UTF-8）
echo 2. 创建了正确的libusb库文件结构

echo 请检查以下事项：
echo - 确保libusb头文件已正确放置在：%PROJECT_ROOT%\libs\libusb\include\libusb-1.0\libusb.h

echo - 确保libusb库文件已正确放置在：%PROJECT_ROOT%\libs\libusb\lib\

echo 如果libusb文件缺失，请从官网下载并手动放置到正确位置：
echo 官网地址：https://libusb.info/

echo 重新编译项目的方法：
echo 1. 自动编译：
echo    cd %PROJECT_ROOT%\build

echo    cmake --build . --config Release

echo 2. 手动编译：
echo    打开 %PROJECT_ROOT%\build\USB_Audio_Streamer.sln

echo    在Visual Studio中选择Release配置，然后生成解决方案

echo 编译成功后，可执行文件将位于 %PROJECT_ROOT%\build\Release\ 目录下

echo =======================================================

pause