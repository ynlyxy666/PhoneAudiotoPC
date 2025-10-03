# USB音频流传输器

本项目旨在实现通过USB将手机音频数据串流至电脑并进行低延迟播放的功能。该软件使电脑模拟为有线耳机设备，以"欺骗"手机直接发送音频数据，并将延迟控制在尽可能低的水平（理想情况下不超过5ms）。

## 项目结构

- `src/`: 源代码目录
- `include/`: 头文件目录
- `libs/`: 第三方库目录
- `build/`: 编译输出目录

## 技术栈

- C++
- libusb: 用于USB设备通信
- Windows音频API (WASAPI) 或 ASIO: 用于低延迟音频播放
- Android Open Accessory (AOA) 协议: 用于与Android设备通信

## 依赖项

1. libusb: 可从 [官方网站](https://libusb.info/) 下载或通过包管理器安装
2. Windows SDK: 提供WASAPI接口
3. 可选：ASIO SDK (如需要ASIO支持)

## 编译方法

```bash
cd build
cmake ..
cmake --build .
```

## 使用说明

1. 将Android手机通过USB连接到电脑
2. 确保手机已启用开发者选项和USB调试模式
3. 运行编译好的程序
4. 程序会将电脑模拟为USB音频设备，手机应自动识别并开始发送音频数据
5. 音频数据将在电脑上进行低延迟播放

## 延迟优化

- 使用WASAPI独占模式或ASIO驱动
- 优化音频缓冲区大小
- 使用多线程处理音频数据
- 确保USB传输使用高速模式

## 注意事项

- 目前仅支持Android设备
- 需要Windows 10或更高版本
- 某些设备可能需要特殊的驱动程序支持