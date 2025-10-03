#include "logger.h"
#include <stdarg.h>
#include <cstring>

Logger::Logger() : 
    m_logLevel(LogLevel::INFO),
    m_consoleOutput(true),
    m_fileOutput(false),
    m_timeFormat("%Y-%m-%d %H:%M:%S.%f") {
    // 默认初始化
}

Logger::~Logger() {
    if (m_logFile.is_open()) {
        m_logFile.close();
    }
}

void Logger::setLogLevel(LogLevel level) {
    m_logLevel = level;
}

bool Logger::setLogFile(const std::string& filePath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    if (m_logFile.is_open()) {
        m_logFile.close();
    }
    
    m_logFile.open(filePath, std::ios::out | std::ios::app);
    
    if (!m_logFile.is_open()) {
        std::cerr << "无法打开日志文件: " << filePath << std::endl;
        return false;
    }
    
    return true;
}

void Logger::setConsoleOutput(bool enabled) {
    m_consoleOutput = enabled;
}

void Logger::setFileOutput(bool enabled) {
    m_fileOutput = enabled;
}

void Logger::setTimeFormat(const std::string& format) {
    m_timeFormat = format;
}

std::string Logger::formatLog(LogLevel level, const std::string& message) {
    std::ostringstream stream;
    
    // 添加时间戳
    stream << getCurrentTime() << " [";
    
    // 添加日志级别
    stream << logLevelToString(level) << "] ";
    
    // 添加日志消息
    stream << message;
    
    return stream.str();
}

std::string Logger::getCurrentTime() {
    auto now = std::chrono::system_clock::now();
    auto now_c = std::chrono::system_clock::to_time_t(now);
    
    // 获取毫秒部分
    auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()
    ) % 1000;
    
    std::tm tm_now;
    
#ifdef WIN32
    localtime_s(&tm_now, &now_c);
#else
    localtime_r(&now_c, &tm_now);
#endif
    
    char buffer[128];
    
    // 格式化时间
    if (m_timeFormat.find("%f") != std::string::npos) {
        // 处理包含毫秒的格式
        snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d:%02d.%03d",
                 tm_now.tm_year + 1900, tm_now.tm_mon + 1, tm_now.tm_mday,
                 tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec, now_ms.count());
    } else {
        // 标准时间格式
        strftime(buffer, sizeof(buffer), m_timeFormat.c_str(), &tm_now);
    }
    
    return std::string(buffer);
}

std::string Logger::logLevelToString(LogLevel level) {
    switch (level) {
        case LogLevel::TRACE:
            return "TRACE";
        case LogLevel::DEBUG:
            return "DEBUG";
        case LogLevel::INFO:
            return "INFO";
        case LogLevel::WARNING:
            return "WARNING";
        case LogLevel::ERROR:
            return "ERROR";
        case LogLevel::FATAL:
            return "FATAL";
        default:
            return "UNKNOWN";
    }
}

void Logger::log(LogLevel level, const std::string& message) {
    // 检查是否需要记录该级别的日志
    if (level < m_logLevel) {
        return;
    }
    
    // 格式化日志
    std::string formattedLog = formatLog(level, message);
    
    std::lock_guard<std::mutex> lock(m_mutex);
    
    // 输出到控制台
    if (m_consoleOutput) {
        // 根据日志级别设置控制台颜色
        if (level >= LogLevel::ERROR) {
            #ifdef WIN32
            SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_RED | FOREGROUND_INTENSITY);
            #else
            std::cout << "\033[31m";
            #endif
        } else if (level == LogLevel::WARNING) {
            #ifdef WIN32
            SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
            #else
            std::cout << "\033[33m";
            #endif
        } else if (level <= LogLevel::DEBUG) {
            #ifdef WIN32
            SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_BLUE | FOREGROUND_GREEN);
            #else
            std::cout << "\033[32m";
            #endif
        }
        
        std::cout << formattedLog << std::endl;
        
        // 恢复控制台颜色
        #ifdef WIN32
        SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        #else
        std::cout << "\033[0m";
        #endif
    }
    
    // 输出到文件
    if (m_fileOutput && m_logFile.is_open()) {
        m_logFile << formattedLog << std::endl;
        m_logFile.flush();
    }
}

Logger& Logger::getInstance() {
    static Logger instance;
    return instance;
}