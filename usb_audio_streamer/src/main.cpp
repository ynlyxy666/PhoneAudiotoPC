#include <iostream>
#include <string>
#include <thread>
#include "aoa_audio_streamer.h"
#include "logger.h"
#include "config_manager.h"

/**
 * 显示帮助信息
 */
void showHelp() {
    std::cout << "\n使用说明:\n";
    std::cout << "  h - 显示帮助信息\n";
    std::cout << "  s - 显示当前状态\n";
    std::cout << "  c - 显示当前配置\n";
    std::cout << "  r - 重新加载配置\n";
    std::cout << "  d - 启用/禁用调试模式\n";
    std::cout << "  q - 退出程序\n";
    std::cout << "  按Enter键刷新状态\n";
}

/**
 * 显示当前配置
 */
void showConfig() {
    std::cout << "\n当前配置:\n";
    std::cout << "  USB超时时间:         " << CONFIG.getInt("usb.timeout") << " ms\n";
    std::cout << "  音频采样率:          " << CONFIG.getInt("audio.sample_rate") << " Hz\n";
    std::cout << "  音频声道数:          " << CONFIG.getInt("audio.channels") << "\n";
    std::cout << "  音频位深度:          " << CONFIG.getInt("audio.bit_depth") << " bit\n";
    std::cout << "  音频缓冲区大小:      " << CONFIG.getInt("audio.buffer_size") << " 帧\n";
    std::cout << "  目标延迟:            " << CONFIG.getInt("audio.latency_ms") << " ms\n";
    std::cout << "  调试模式:            " << (CONFIG.getBool("debug.enabled") ? "启用" : "禁用") << "\n";
    std::cout << "  日志级别:            " << CONFIG.getInt("debug.log_level") << "\n";
}

/**
 * 显示当前状态
 */
void showStatus(const AOAAudioStreamer& streamer) {
    std::cout << "\n当前状态:\n";
    
    switch (streamer.getStatus()) {
        case AudioStreamStatus::DISCONNECTED:
            std::cout << "  设备状态: 未连接" << std::endl;
            std::cout << "  提示: 请将手机通过USB连接到电脑" << std::endl;
            break;
        case AudioStreamStatus::CONNECTING:
            std::cout << "  设备状态: 正在连接..." << std::endl;
            std::cout << "  提示: 请稍候，正在与设备建立连接" << std::endl;
            break;
        case AudioStreamStatus::CONNECTED:
            std::cout << "  设备状态: 已连接" << std::endl;
            std::cout << "  提示: 准备开始音频流传输" << std::endl;
            break;
        case AudioStreamStatus::STREAMING:
            std::cout << "  设备状态: 正在传输音频" << std::endl;
            std::cout << "  提示: 音频数据正在通过USB传输并播放" << std::endl;
            break;
        case AudioStreamStatus::ERROR:
            std::cout << "  设备状态: 出现错误" << std::endl;
            std::cout << "  提示: 请检查设备连接和libusb安装" << std::endl;
            break;
        default:
            std::cout << "  设备状态: 未知状态" << std::endl;
            std::cout << "  提示: 请尝试重新连接设备" << std::endl;
            break;
    }
}

int main() {
    // 初始化日志系统
    Logger::getInstance().setLogLevel(LogLevel::INFO);
    Logger::getInstance().setConsoleOutput(true);
    
    // 初始化配置管理器
    std::string configPath = ConfigManager::getDefaultConfigPath();
    if (!CONFIG.loadConfig(configPath)) {
        LOG_WARNING("无法加载配置文件，使用默认配置");
        // 保存默认配置
        CONFIG.saveConfig(configPath);
    }
    
    // 根据配置设置日志级别
    if (CONFIG.getBool("debug.enabled")) {
        Logger::getInstance().setLogLevel(static_cast<LogLevel>(CONFIG.getInt("debug.log_level")));
        // 启用文件日志
        std::string logPath = CONFIG.getAppDataDirectory() + (CONFIG.getInt("debug.log_level") == 0 ? "/debug.log" : "/app.log");
        Logger::getInstance().setLogFile(logPath);
        Logger::getInstance().setFileOutput(true);
    }
    
    // 打印程序信息
    std::cout << "==========================================" << std::endl;
    std::cout << "          USB音频流传输器 v1.0            " << std::endl;
    std::cout << "  将手机音频通过USB传输到电脑播放       " << std::endl;
    std::cout << "  配置文件位置: " << configPath << std::endl;
    std::cout << "==========================================" << std::endl;
    
    // 创建AOAAudioStreamer实例
    AOAAudioStreamer streamer;
    
    // 初始化
    if (!streamer.initialize()) {
        LOG_ERROR("初始化失败，请检查libusb库是否正确安装");
        std::cerr << "初始化失败，请检查libusb库是否正确安装" << std::endl;
        return 1;
    }
    
    // 设置状态回调
    streamer.setStatusCallback([](AudioStreamStatus status) {
        switch (status) {
            case AudioStreamStatus::DISCONNECTED:
                LOG_INFO("未连接设备");
                std::cout << "[状态] 未连接设备" << std::endl;
                break;
            case AudioStreamStatus::CONNECTING:
                LOG_INFO("正在连接设备...");
                std::cout << "[状态] 正在连接设备..." << std::endl;
                break;
            case AudioStreamStatus::CONNECTED:
                LOG_INFO("设备已连接");
                std::cout << "[状态] 设备已连接" << std::endl;
                break;
            case AudioStreamStatus::STREAMING:
                LOG_INFO("正在流式传输音频...");
                std::cout << "[状态] 正在流式传输音频..." << std::endl;
                break;
            case AudioStreamStatus::ERROR:
                LOG_ERROR("出现错误");
                std::cout << "[状态] 出现错误" << std::endl;
                break;
            default:
                LOG_WARNING("未知状态");
                std::cout << "[状态] 未知状态" << std::endl;
                break;
        }
    });
    
    // 开始监控设备
    streamer.startMonitoring();
    
    LOG_INFO("已开始监控USB设备");
    std::cout << "已开始监控USB设备。请将手机通过USB连接到电脑。" << std::endl;
    std::cout << "输入 'h' 查看帮助..." << std::endl;
    
    // 命令处理循环
    bool running = true;
    while (running) {
        std::string line;
        std::cout << ">> ";
        std::getline(std::cin, line);
        
        if (line.empty()) {
            showStatus(streamer);
            continue;
        }
        
        char command = line[0];
        
        switch (command) {
            case 'h':
            case 'H':
                showHelp();
                break;
            case 's':
            case 'S':
                showStatus(streamer);
                break;
            case 'c':
            case 'C':
                showConfig();
                break;
            case 'r':
            case 'R':
                if (CONFIG.loadConfig(configPath)) {
                    LOG_INFO("配置已重新加载");
                    std::cout << "配置已重新加载" << std::endl;
                } else {
                    LOG_ERROR("配置加载失败");
                    std::cout << "配置加载失败" << std::endl;
                }
                break;
            case 'd':
            case 'D':
                CONFIG.setBool("debug.enabled", !CONFIG.getBool("debug.enabled"));
                CONFIG.saveConfig(configPath);
                std::cout << "调试模式已" << (CONFIG.getBool("debug.enabled") ? "启用" : "禁用") << std::endl;
                break;
            case 'q':
            case 'Q':
                running = false;
                break;
            default:
                std::cout << "未知命令。输入 'h' 查看帮助。" << std::endl;
                break;
        }
    }
    
    // 停止并清理资源
    streamer.stop();
    
    LOG_INFO("程序已退出");
    std::cout << "程序已退出" << std::endl;
    
    return 0;
}