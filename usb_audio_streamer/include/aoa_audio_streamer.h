#ifndef AOA_AUDIO_STREAMER_H
#define AOA_AUDIO_STREAMER_H

#include <string>
#include <vector>
#include <memory>
#include <atomic>
#include <thread>
#include <libusb-1.0/libusb.h>
#include "logger.h"
#include "config_manager.h"

// AOA协议相关常量
#define AOA_VID_GOOGLE 0x18D1
#define AOA_PID_AOA_ACC 0x2D00
#define AOA_PID_AOA_ACC_ADB 0x2D01
#define AOA_PID_AOA_AU 0x2D02
#define AOA_PID_AOA_AU_ADB 0x2D03
#define AOA_PID_AOA_ACC_AU 0x2D04
#define AOA_PID_AOA_ACC_AU_ADB 0x2D05

// USB端点定义
#define AOA_BULK_RECV_EP 0x83
#define AOA_BULK_SEND_EP 0x02
#define AOA_INT_RECV_EP 0x81
#define AOA_INT_SEND_EP 0x01

// 默认音频参数（从配置中读取覆盖）
#define DEFAULT_AUDIO_SAMPLE_RATE 44100
#define DEFAULT_AUDIO_CHANNELS 2
#define DEFAULT_AUDIO_BIT_DEPTH 16
#define DEFAULT_AUDIO_BUFFER_SIZE 512
#define DEFAULT_TARGET_LATENCY_MS 5

// AOA协议命令
#define AOA_ACCESSORY_GET_PROTOCOL 51
#define AOA_ACCESSORY_SEND_STRING 52
#define AOA_ACCESSORY_START 53
#define AOA_ACCESSORY_REGISTER_HID 54
#define AOA_ACCESSORY_SET_HID_REPORT_DESC 55
#define AOA_ACCESSORY_SEND_HID_EVENT 56

/**
 * 音频流状态枚举
 */
enum class AudioStreamStatus {
    DISCONNECTED,  // 未连接设备
    CONNECTING,    // 正在连接设备
    CONNECTED,     // 设备已连接
    STREAMING,     // 正在传输音频
    ERROR          // 出现错误
};

/**
 * AOA音频流传输器类
 * 负责实现USB设备模拟为耳机，并接收和播放音频数据
 */
class AOAAudioStreamer {
public:
    /**
     * 构造函数
     */
    AOAAudioStreamer();
    
    /**
     * 析构函数
     */
    ~AOAAudioStreamer();

    /**
     * 初始化USB和音频系统
     * @return 初始化是否成功
     */
    bool initialize();

    /**
     * 开始监听USB设备连接
     */
    void startMonitoring();

    /**
     * 停止监听和流传输
     */
    void stop();

    /**
     * 获取当前流状态
     * @return 当前流状态
     */
    AudioStreamStatus getStatus() const;

    /**
     * 设置状态变化回调函数
     * @param callback 回调函数
     */
    void setStatusCallback(std::function<void(AudioStreamStatus)> callback);
    
    /**
     * 获取当前音频采样率
     * @return 采样率
     */
    int getSampleRate() const { return m_sampleRate; }
    
    /**
     * 获取当前音频声道数
     * @return 声道数
     */
    int getChannels() const { return m_channels; }
    
    /**
     * 获取当前音频位深度
     * @return 位深度
     */
    int getBitDepth() const { return m_bitDepth; }
    
    /**
     * 获取当前音频缓冲区大小
     * @return 缓冲区大小
     */
    int getBufferSize() const { return m_bufferSize; }
    
    /**
     * 获取当前目标延迟
     * @return 目标延迟（毫秒）
     */
    int getTargetLatency() const { return m_targetLatency; }
    
    /**
     * 从配置更新音频参数
     */
    void updateAudioParamsFromConfig();

private:
    // USB设备相关
    libusb_context* m_usbContext;
    libusb_device_handle* m_deviceHandle;
    std::atomic<bool> m_isRunning;
    std::thread m_monitorThread;
    std::thread m_streamThread;

    // 音频相关
    void* m_audioStreamHandle; // 音频流句柄
    std::vector<uint8_t> m_audioBuffer;
    std::atomic<AudioStreamStatus> m_status;
    std::function<void(AudioStreamStatus)> m_statusCallback;
    
    // 音频参数
    int m_sampleRate;     // 采样率
    int m_channels;       // 声道数
    int m_bitDepth;       // 位深度
    int m_bufferSize;     // 缓冲区大小
    int m_targetLatency;  // 目标延迟（毫秒）

    /**
     * USB设备监听线程函数
     */
    void monitorThreadFunc();

    /**
     * 音频流处理线程函数
     */
    void streamThreadFunc();

    /**
     * 尝试将Android设备切换到AOA模式
     * @param device 要切换的设备
     * @return 是否切换成功
     */
    bool switchToAOA(libusb_device* device);

    /**
     * 与AOA设备建立连接
     * @param device 设备
     * @return 是否连接成功
     */
    bool connectToAOADevice(libusb_device* device);

    /**
     * 初始化音频系统
     * @return 是否初始化成功
     */
    bool initializeAudioSystem();

    /**
     * 播放音频数据
     * @param data 音频数据
     * @param size 数据大小
     * @return 是否播放成功
     */
    bool playAudio(const uint8_t* data, size_t size);

    /**
     * 关闭音频系统
     */
    void closeAudioSystem();

    /**
     * 设置当前状态并触发回调
     * @param status 新状态
     */
    void setStatus(AudioStreamStatus status);
    
    /**
     * 清理资源
     * 释放所有已分配的资源，包括USB上下文、音频系统等
     */
    void cleanup();
};

/**
 * 将AudioStreamStatus转换为字符串
 * @param status 音频流状态
 * @return 状态字符串
 */
inline std::string audioStreamStatusToString(AudioStreamStatus status) {
    switch (status) {
        case AudioStreamStatus::DISCONNECTED:
            return "未连接";
        case AudioStreamStatus::CONNECTING:
            return "连接中";
        case AudioStreamStatus::CONNECTED:
            return "已连接";
        case AudioStreamStatus::STREAMING:
            return "传输中";
        case AudioStreamStatus::ERROR:
            return "错误";
        default:
            return "未知";
    }
}

#endif // AOA_AUDIO_STREAMER_H