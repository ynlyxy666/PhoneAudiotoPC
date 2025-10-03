#pragma once

#include <string>
#include <unordered_map>
#include <mutex>

/**
 * 配置管理器类
 * 负责加载、保存和管理应用程序配置
 */
class ConfigManager {
public:
    ConfigManager();
    ~ConfigManager();
    
    /**
     * 从文件加载配置
     * @param configFile 配置文件路径
     * @return 是否加载成功
     */
    bool loadConfig(const std::string& configFile);
    
    /**
     * 保存配置到文件
     * @param configFile 配置文件路径
     * @return 是否保存成功
     */
    bool saveConfig(const std::string& configFile) const;
    
    /**
     * 获取整数类型配置值
     * @param key 配置项名称
     * @param defaultValue 默认值
     * @return 配置值或默认值
     */
    int getInt(const std::string& key, int defaultValue = 0) const;
    
    /**
     * 获取字符串类型配置值
     * @param key 配置项名称
     * @param defaultValue 默认值
     * @return 配置值或默认值
     */
    std::string getString(const std::string& key, const std::string& defaultValue = "") const;
    
    /**
     * 获取布尔类型配置值
     * @param key 配置项名称
     * @param defaultValue 默认值
     * @return 配置值或默认值
     */
    bool getBool(const std::string& key, bool defaultValue = false) const;
    
    /**
     * 设置整数类型配置值
     * @param key 配置项名称
     * @param value 配置值
     */
    void setInt(const std::string& key, int value);
    
    /**
     * 设置字符串类型配置值
     * @param key 配置项名称
     * @param value 配置值
     */
    void setString(const std::string& key, const std::string& value);
    
    /**
     * 设置布尔类型配置值
     * @param key 配置项名称
     * @param value 配置值
     */
    void setBool(const std::string& key, bool value);
    
    /**
     * 检查配置项是否存在
     * @param key 配置项名称
     * @return 是否存在
     */
    bool hasKey(const std::string& key) const;
    
    /**
     * 清除所有配置
     */
    void clear();
    
    /**
     * 获取默认配置文件路径
     * @return 默认配置文件路径
     */
    static std::string getDefaultConfigPath();
    
    /**
     * 获取单例实例
     * @return 配置管理器单例
     */
    static ConfigManager& getInstance();
    
private:
    // 配置项存储
    std::unordered_map<std::string, std::string> m_configs;
    
    // 互斥锁，保证线程安全
    mutable std::mutex m_mutex;
    
    // 从字符串转换为布尔值
    bool stringToBool(const std::string& str) const;
    
    // 获取应用程序数据目录
    static std::string getAppDataDirectory();
};

// 便捷宏定义，用于访问配置
#define CONFIG ConfigManager::getInstance()