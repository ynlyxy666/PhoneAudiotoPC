#pragma once

#include <string>
#include <fstream>
#include <mutex>
#include <iostream>
#include <chrono>
#include <sstream>
#include <iomanip>

/**
 * 日志级别枚举
 */
enum class LogLevel {
    TRACE = 0,
    DEBUG = 1,
    INFO = 2,
    WARNING = 3,
    ERROR = 4,
    FATAL = 5
};

/**
 * 日志器类
 * 提供线程安全的日志记录功能
 */
class Logger {
public:
    Logger();
    ~Logger();
    
    /**
     * 设置日志级别
     * @param level 日志级别
     */
    void setLogLevel(LogLevel level);
    
    /**
     * 设置日志文件
     * @param filePath 日志文件路径
     * @return 是否设置成功
     */
    bool setLogFile(const std::string& filePath);
    
    /**
     * 启用或禁用控制台输出
     * @param enabled 是否启用
     */
    void setConsoleOutput(bool enabled);
    
    /**
     * 启用或禁用文件输出
     * @param enabled 是否启用
     */
    void setFileOutput(bool enabled);
    
    /**
     * 设置日志时间格式
     * @param format 时间格式字符串
     */
    void setTimeFormat(const std::string& format);
    
    /**
     * 记录TRACE级别的日志
     * @param message 日志消息
     */
    template<typename... Args>
    void trace(const char* format, Args&&... args);
    
    /**
     * 记录DEBUG级别的日志
     * @param message 日志消息
     */
    template<typename... Args>
    void debug(const char* format, Args&&... args);
    
    /**
     * 记录INFO级别的日志
     * @param message 日志消息
     */
    template<typename... Args>
    void info(const char* format, Args&&... args);
    
    /**
     * 记录WARNING级别的日志
     * @param message 日志消息
     */
    template<typename... Args>
    void warning(const char* format, Args&&... args);
    
    /**
     * 记录ERROR级别的日志
     * @param message 日志消息
     */
    template<typename... Args>
    void error(const char* format, Args&&... args);
    
    /**
     * 记录FATAL级别的日志
     * @param message 日志消息
     */
    template<typename... Args>
    void fatal(const char* format, Args&&... args);
    
    /**
     * 获取单例实例
     * @return 日志器单例
     */
    static Logger& getInstance();
    
private:
    // 日志级别
    LogLevel m_logLevel;
    
    // 日志文件流
    std::ofstream m_logFile;
    
    // 互斥锁，保证线程安全
    std::mutex m_mutex;
    
    // 是否启用控制台输出
    bool m_consoleOutput;
    
    // 是否启用文件输出
    bool m_fileOutput;
    
    // 时间格式
    std::string m_timeFormat;
    
    /**
     * 格式化日志消息
     * @param level 日志级别
     * @param message 日志消息
     * @return 格式化后的日志字符串
     */
    std::string formatLog(LogLevel level, const std::string& message);
    
    /**
     * 获取当前时间的格式化字符串
     * @return 格式化的时间字符串
     */
    std::string getCurrentTime();
    
    /**
     * 将日志级别转换为字符串
     * @param level 日志级别
     * @return 日志级别字符串
     */
    std::string logLevelToString(LogLevel level);
    
    /**
     * 输出日志
     * @param level 日志级别
     * @param message 日志消息
     */
    void log(LogLevel level, const std::string& message);
    
    /**
     * 格式化可变参数
     * @param format 格式字符串
     * @param args 可变参数
     * @return 格式化后的字符串
     */
    template<typename... Args>
    std::string formatString(const char* format, Args&&... args);
};

// 模板方法实现

/**
 * 格式化可变参数
 */
template<typename... Args>
std::string Logger::formatString(const char* format, Args&&... args) {
    std::ostringstream stream;
    
    // 使用可变参数格式化字符串
    ((stream << std::forward<Args>(args)), ...);
    
    return stream.str();
}

/**
 * TRACE级别日志
 */
template<typename... Args>
void Logger::trace(const char* format, Args&&... args) {
    log(LogLevel::TRACE, formatString(format, std::forward<Args>(args)...));
}

/**
 * DEBUG级别日志
 */
template<typename... Args>
void Logger::debug(const char* format, Args&&... args) {
    log(LogLevel::DEBUG, formatString(format, std::forward<Args>(args)...));
}

/**
 * INFO级别日志
 */
template<typename... Args>
void Logger::info(const char* format, Args&&... args) {
    log(LogLevel::INFO, formatString(format, std::forward<Args>(args)...));
}

/**
 * WARNING级别日志
 */
template<typename... Args>
void Logger::warning(const char* format, Args&&... args) {
    log(LogLevel::WARNING, formatString(format, std::forward<Args>(args)...));
}

/**
 * ERROR级别日志
 */
template<typename... Args>
void Logger::error(const char* format, Args&&... args) {
    log(LogLevel::ERROR, formatString(format, std::forward<Args>(args)...));
}

/**
 * FATAL级别日志
 */
template<typename... Args>
void Logger::fatal(const char* format, Args&&... args) {
    log(LogLevel::FATAL, formatString(format, std::forward<Args>(args)...));
}

// 便捷宏定义，用于快速记录日志
#define LOG_TRACE(...) Logger::getInstance().trace(__VA_ARGS__)
#define LOG_DEBUG(...) Logger::getInstance().debug(__VA_ARGS__)
#define LOG_INFO(...) Logger::getInstance().info(__VA_ARGS__)
#define LOG_WARNING(...) Logger::getInstance().warning(__VA_ARGS__)
#define LOG_ERROR(...) Logger::getInstance().error(__VA_ARGS__)
#define LOG_FATAL(...) Logger::getInstance().fatal(__VA_ARGS__)