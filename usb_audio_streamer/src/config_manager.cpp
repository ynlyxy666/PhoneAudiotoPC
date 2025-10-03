#include "config_manager.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <algorithm>
#include <cctype>

#ifdef WIN32
    #include <windows.h>
    #include <shlobj.h>
    #pragma comment(lib, "shell32.lib")
#else
    #include <unistd.h>
    #include <pwd.h>
    #include <sys/types.h>
#endif

ConfigManager::ConfigManager() {
    // 初始化默认配置
    setInt("usb.timeout", 100);
    setInt("audio.sample_rate", 44100);
    setInt("audio.channels", 2);
    setInt("audio.bit_depth", 16);
    setInt("audio.buffer_size", 512);
    setInt("audio.latency_ms", 5);
    setBool("debug.enabled", false);
    setInt("debug.log_level", 1);
}

ConfigManager::~ConfigManager() {
    // 析构函数无需特殊操作
}

bool ConfigManager::loadConfig(const std::string& configFile) {
    std::ifstream file(configFile);
    
    if (!file.is_open()) {
        std::cerr << "无法打开配置文件: " << configFile << std::endl;
        return false;
    }
    
    std::string line;
    
    while (std::getline(file, line)) {
        // 去除行首和行尾的空白字符
        line = std::string(line.begin(), std::find_if_not(line.begin(), line.end(), ::isspace));
        
        // 跳过空行和注释行
        if (line.empty() || line[0] == '#') {
            continue;
        }
        
        // 查找等号
        size_t pos = line.find('=');
        
        if (pos == std::string::npos) {
            continue;
        }
        
        // 提取键和值
        std::string key_var = std::string(line.begin(), line.begin() + pos);
        std::string value = std::string(line.begin() + pos + 1, line.end());
        
        // 去除键和值中的空白字符
        key_var = std::string(key_var.begin(), std::find_if_not(key_var.begin(), key_var.end(), ::isspace));
        key_var = std::string(key_var.begin(), std::find_if_not(key_var.rbegin(), key_var.rend(), ::isspace).base());
        
        value = std::string(value.begin(), std::find_if_not(value.begin(), value.end(), ::isspace));
        value = std::string(value.begin(), std::find_if_not(value.rbegin(), value.rend(), ::isspace).base());
        
        // 存储配置
        setString(key_var, value);
    }
    
    file.close();
    return true;
}

bool ConfigManager::saveConfig(const std::string& configFile) const {
    std::ofstream file(configFile);
    
    if (!file.is_open()) {
        std::cerr << "无法保存配置文件: " << configFile << std::endl;
        return false;
    }
    
    // 写入注释
    file << "# USB音频流配置文件\n";
    file << "# 最后修改时间: " << "TODO: 添加时间" << "\n";
    file << "\n";
    file << "# USB设置\n";
    
    // 写入配置项
    std::lock_guard<std::mutex> lock(m_mutex);
    
    for (const auto& pair : m_configs) {
        file << pair.first << " = " << pair.second << "\n";
    }
    
    file.close();
    return true;
}

int ConfigManager::getInt(const std::string& key, int defaultValue) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_configs.find(key);
    
    if (it != m_configs.end()) {
        try {
            return std::stoi(it->second);
        } catch (const std::exception&) {
            return defaultValue;
        }
    }
    
    return defaultValue;
}

std::string ConfigManager::getString(const std::string& key, const std::string& defaultValue) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_configs.find(key);
    
    if (it != m_configs.end()) {
        return it->second;
    }
    
    return defaultValue;
}

bool ConfigManager::getBool(const std::string& key, bool defaultValue) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_configs.find(key);
    
    if (it != m_configs.end()) {
        return stringToBool(it->second);
    }
    
    return defaultValue;
}

void ConfigManager::setInt(const std::string& key, int value) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_configs[key] = std::to_string(value);
}

void ConfigManager::setString(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_configs[key] = value;
}

void ConfigManager::setBool(const std::string& key, bool value) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_configs[key] = value ? "true" : "false";
}

bool ConfigManager::hasKey(const std::string& key) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_configs.find(key) != m_configs.end();
}

void ConfigManager::clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_configs.clear();
}

bool ConfigManager::stringToBool(const std::string& str) const {
    std::string lowerStr = str;
    std::transform(lowerStr.begin(), lowerStr.end(), lowerStr.begin(), ::tolower);
    
    return lowerStr == "true" || lowerStr == "yes" || lowerStr == "1" || lowerStr == "on";
}

std::string ConfigManager::getAppDataDirectory() {
#ifdef WIN32
    wchar_t path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, path))) {
        std::wstring wPath(path);
        std::string appDataDir(wPath.begin(), wPath.end());
        return appDataDir + "\\USBAudioStreamer";
    }
    
    return "";
#else
    const char* homeDir = getenv("HOME");
    
    if (!homeDir) {
        struct passwd* pw = getpwuid(getuid());
        if (pw) {
            homeDir = pw->pw_dir;
        }
    }
    
    if (homeDir) {
        return std::string(homeDir) + "/.usbaudiostreamer";
    }
    
    return ".";
#endif
}

std::string ConfigManager::getDefaultConfigPath() {
    std::string appDataDir = getAppDataDirectory();
    
#ifdef WIN32
    // 创建目录
    CreateDirectoryA(appDataDir.c_str(), NULL);
    return appDataDir + "\\config.ini";
#else
    // 创建目录
    std::string mkdirCmd = "mkdir -p " + appDataDir;
    system(mkdirCmd.c_str());
    return appDataDir + "/config.ini";
#endif
}

ConfigManager& ConfigManager::getInstance() {
    static ConfigManager instance;
    return instance;
}