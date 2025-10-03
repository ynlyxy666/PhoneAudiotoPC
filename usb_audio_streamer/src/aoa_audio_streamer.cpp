#include "aoa_audio_streamer.h"
#include <iostream>
#include <chrono>
#include <cstring>
#include <atomic>

#ifdef WIN32
    #include <windows.h>
    #include <mmdeviceapi.h>
    #include <audioclient.h>
    #include <functiondiscoverykeys_devpkey.h>
    #pragma comment(lib, "ole32.lib")
    #pragma comment(lib, "winmm.lib")
#endif

/**
 * WASAPI音频流结构体（仅Windows平台）
 */
struct WASAPIAudioStream {
    IMMDeviceEnumerator* enumerator;
    IMMDevice* device;
    IAudioClient* audioClient;
    IAudioRenderClient* renderClient;
    WAVEFORMATEX* waveFormat;
    UINT32 bufferFrameCount;
    HANDLE eventHandle;
    bool isInitialized;

    WASAPIAudioStream() : 
        enumerator(nullptr),
        device(nullptr),
        audioClient(nullptr),
        renderClient(nullptr),
        waveFormat(nullptr),
        bufferFrameCount(0),
        eventHandle(nullptr),
        isInitialized(false) {}

    ~WASAPIAudioStream() {
        if (eventHandle) {
            CloseHandle(eventHandle);
            eventHandle = nullptr;
        }
        if (waveFormat) {
            CoTaskMemFree(waveFormat);
            waveFormat = nullptr;
        }
        if (renderClient) {
            renderClient->Release();
            renderClient = nullptr;
        }
        if (audioClient) {
            audioClient->Stop();
            audioClient->Release();
            audioClient = nullptr;
        }
        if (device) {
            device->Release();
            device = nullptr;
        }
        if (enumerator) {
            enumerator->Release();
            enumerator = nullptr;
        }
    }
};

AOAAudioStreamer::AOAAudioStreamer() : 
    m_usbContext(nullptr),
    m_deviceHandle(nullptr),
    m_isRunning(false),
    m_audioStreamHandle(nullptr),
    m_status(AudioStreamStatus::DISCONNECTED),
    // 初始化音频参数为默认值
    m_sampleRate(DEFAULT_AUDIO_SAMPLE_RATE),
    m_channels(DEFAULT_AUDIO_CHANNELS),
    m_bitDepth(DEFAULT_AUDIO_BIT_DEPTH),
    m_bufferSize(DEFAULT_AUDIO_BUFFER_SIZE),
    m_targetLatency(DEFAULT_TARGET_LATENCY_MS) {
    m_audioBuffer.reserve(m_bufferSize * m_channels * (m_bitDepth / 8));
}

AOAAudioStreamer::~AOAAudioStreamer() {
    stop();
    cleanup();
}

bool AOAAudioStreamer::initialize() {
    // 初始化libusb
    int result = libusb_init(&m_usbContext);
    if (result != LIBUSB_SUCCESS) {
        std::cerr << "libusb初始化失败: " << libusb_strerror(static_cast<libusb_error>(result)) << std::endl;
        return false;
    }
    
    // 设置libusb调试级别
    libusb_set_debug(m_usbContext, LIBUSB_LOG_LEVEL_WARNING);
    
    // 初始化音频系统
    if (!initializeAudioSystem()) {
        std::cerr << "音频系统初始化失败" << std::endl;
        libusb_exit(m_usbContext);
        m_usbContext = nullptr;
        return false;
    }
    
    return true;
}

void AOAAudioStreamer::startMonitoring() {
    if (m_isRunning) {
        LOG_WARNING("监控已在运行，无需再次启动");
        return;
    }
    
    LOG_INFO("启动设备监控线程");
    m_isRunning = true;
    m_monitorThread = std::thread(&AOAAudioStreamer::monitorThreadFunc, this);
}

void AOAAudioStreamer::stop() {
    if (!m_isRunning) {
        LOG_WARNING("系统已停止，无需再次停止");
        return;
    }
    
    LOG_INFO("停止音频流服务");
    m_isRunning = false;
    
    if (m_monitorThread.joinable()) {
        LOG_DEBUG("等待监控线程结束");
        m_monitorThread.join();
        LOG_INFO("监控线程已结束");
    }
    
    if (m_streamThread.joinable()) {
        LOG_DEBUG("等待音频流线程结束");
        m_streamThread.join();
        LOG_INFO("音频流线程已结束");
    }
    
    if (m_deviceHandle) {
        LOG_DEBUG("关闭USB设备句柄");
        libusb_close(m_deviceHandle);
        m_deviceHandle = nullptr;
    }
    
    LOG_INFO("音频系统已停止，设置状态为断开连接");
    setStatus(AudioStreamStatus::DISCONNECTED);
}

void AOAAudioStreamer::cleanup() {
    LOG_INFO("开始清理资源");
    
    // 关闭音频系统
    if (m_audioStreamHandle) {
        LOG_DEBUG("关闭音频系统");
        closeAudioSystem();
    }
    
    // 释放libusb资源
    if (m_usbContext) {
        LOG_DEBUG("退出libusb上下文");
        libusb_exit(m_usbContext);
        m_usbContext = nullptr;
    }
    
    // 清空音频缓冲区
    if (!m_audioBuffer.empty()) {
        LOG_DEBUG("清空音频缓冲区");
        m_audioBuffer.clear();
    }
    
    LOG_INFO("资源清理完成");
}

AudioStreamStatus AOAAudioStreamer::getStatus() const {
    return m_status;
}

void AOAAudioStreamer::setStatusCallback(std::function<void(AudioStreamStatus)> callback) {
    m_statusCallback = callback;
}

void AOAAudioStreamer::setStatus(AudioStreamStatus status) {
    if (m_status != status) {
        LOG_INFO("状态变更: {} -> {}", 
                audioStreamStatusToString(m_status), 
                audioStreamStatusToString(status));
        m_status = status;
        if (m_statusCallback) {
            m_statusCallback(status);
        }
    }
}

void AOAAudioStreamer::monitorThreadFunc() {
    LOG_INFO("设备监控线程已启动");
    
    while (m_isRunning) {
        LOG_DEBUG("开始扫描USB设备...");
        // 搜索AOA设备
        libusb_device** devices;
        ssize_t count = libusb_get_device_list(m_usbContext, &devices);
        
        if (count < 0) {
            LOG_ERROR("获取设备列表失败: {}", libusb_error_name(static_cast<int>(count)));
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
            continue;
        }
        
        LOG_DEBUG("发现 {} 个USB设备", count);
        bool found = false;
        
        for (ssize_t i = 0; i < count; ++i) {
            libusb_device* device = devices[i];
            libusb_device_descriptor desc;
            
            if (libusb_get_device_descriptor(device, &desc) != LIBUSB_SUCCESS) {
                LOG_DEBUG("获取设备描述符失败，索引: {}", i);
                continue;
            }
            
            LOG_DEBUG("设备 {}: VID={:04X}, PID={:04X}", i, desc.idVendor, desc.idProduct);
            
            // 检查是否为AOA设备
            if (desc.idVendor == AOA_VID_GOOGLE && 
                (desc.idProduct == AOA_PID_AOA_AU || 
                 desc.idProduct == AOA_PID_AOA_AU_ADB || 
                 desc.idProduct == AOA_PID_AOA_ACC_AU || 
                 desc.idProduct == AOA_PID_AOA_ACC_AU_ADB)) {
                
                LOG_DEBUG("发现AOA设备: VID={:04X}, PID={:04X}", desc.idVendor, desc.idProduct);
                if (!m_deviceHandle) {
                    setStatus(AudioStreamStatus::CONNECTING);
                    if (connectToAOADevice(device)) {
                        found = true;
                        break;
                    }
                }
            } else if (desc.idVendor != AOA_VID_GOOGLE) {
                // 尝试将非AOA设备切换到AOA模式
                LOG_DEBUG("尝试将非AOA设备切换到AOA模式: VID={:04X}, PID={:04X}", desc.idVendor, desc.idProduct);
                if (switchToAOA(device)) {
                    // 设备模式切换后需要等待重新枚举
                    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
                    break;
                }
            }
        }
        
        if (!found && m_deviceHandle) {
            // 之前连接的设备已断开
            LOG_WARNING("AOA设备已断开连接");
            libusb_close(m_deviceHandle);
            m_deviceHandle = nullptr;
            setStatus(AudioStreamStatus::DISCONNECTED);
        }
        
        LOG_DEBUG("释放设备列表");
        libusb_free_device_list(devices, 1);
        
        // 短暂休眠避免CPU占用过高
        LOG_DEBUG("监控线程休眠500毫秒");
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    
    LOG_INFO("设备监控线程已停止");
}

void AOAAudioStreamer::streamThreadFunc() {
    setStatus(AudioStreamStatus::AUDIO_STREAMING);
    LOG_INFO("音频流线程已启动");
    
    // 分配接收缓冲区
    uint8_t buffer[m_bufferSize * 4]; // 使用配置的缓冲区大小，假设每个采样4字节
    
    // 统计信息
    size_t totalBytesReceived = 0;
    size_t totalPacketsReceived = 0;
    size_t errorCount = 0;
    
    auto startTime = std::chrono::steady_clock::now();
    
    while (m_isRunning && m_deviceHandle) {
        int transferred;
        int result = libusb_bulk_transfer(
            m_deviceHandle, 
            AOA_BULK_RECV_EP, 
            buffer, 
            sizeof(buffer), 
            &transferred, 
            100 // 超时时间（毫秒）
        );
        
        if (result == LIBUSB_SUCCESS && transferred > 0) {
            // 播放接收到的音频数据
            if (!playAudio(buffer, transferred)) {
                LOG_WARNING("播放音频数据失败");
                errorCount++;
            }
            
            totalBytesReceived += transferred;
            totalPacketsReceived++;
            
            // 每接收100个数据包记录一次统计信息
            if (totalPacketsReceived % 100 == 0) {
                auto now = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count();
                
                if (elapsed > 0) {
                    double bytesPerSecond = (totalBytesReceived * 1000.0) / elapsed;
                    LOG_DEBUG("音频流统计: 已接收 {} 个数据包，共 {} 字节，速率约为 {:.2f} KB/s", 
                             totalPacketsReceived, totalBytesReceived, bytesPerSecond / 1024.0);
                }
            }
        } else if (result != LIBUSB_ERROR_TIMEOUT) {
            LOG_ERROR("USB传输错误: {}", libusb_strerror(static_cast<libusb_error>(result)));
            errorCount++;
            
            // 错误超过一定次数就断开连接
            if (errorCount > 10) {
                LOG_ERROR("USB传输错误次数过多，停止音频流");
                setStatus(AudioStreamStatus::ERROR_USB_COMMUNICATION);
                break;
            }
            
            // 短暂休眠后继续尝试
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    
    if (m_deviceHandle) {
        LOG_INFO("关闭USB设备连接");
        libusb_close(m_deviceHandle);
        m_deviceHandle = nullptr;
    }
    
    auto endTime = std::chrono::steady_clock::now();
    auto totalDuration = std::chrono::duration_cast<std::chrono::seconds>(endTime - startTime).count();
    
    LOG_INFO("音频流线程已结束，共运行 {} 秒，接收 {} 个数据包，{} 字节，{} 个错误", 
             totalDuration, totalPacketsReceived, totalBytesReceived, errorCount);
    
    setStatus(AudioStreamStatus::DISCONNECTED);
}

bool AOAAudioStreamer::switchToAOA(libusb_device* device) {
    LOG_INFO("尝试将设备切换到AOA模式");
    
    libusb_device_handle* handle = nullptr;
    int result = libusb_open(device, &handle);
    
    if (result != LIBUSB_SUCCESS) {
        LOG_ERROR("无法打开设备: {}", libusb_strerror(static_cast<libusb_error>(result)));
        return false;
    }
    
    // 获取设备描述符用于日志
    libusb_device_descriptor desc;
    if (libusb_get_device_descriptor(device, &desc) == LIBUSB_SUCCESS) {
        LOG_DEBUG("设备信息: VID={:04X}, PID={:04X}", desc.idVendor, desc.idProduct);
    }
    
    // 检查是否支持AOA协议
    int protocol = 0;
    result = libusb_control_transfer(
        handle, 
        LIBUSB_ENDPOINT_IN | LIBUSB_REQUEST_TYPE_VENDOR, 
        AOA_ACCESSORY_GET_PROTOCOL, 
        0, 
        0, 
        reinterpret_cast<unsigned char*>(&protocol), 
        sizeof(protocol), 
        1000
    );
    
    if (result != sizeof(protocol)) {
        LOG_WARNING("设备不支持AOA协议");
        libusb_close(handle);
        return false;
    }
    
    if (protocol < 1) {
        LOG_WARNING("AOA协议版本不兼容: v{}", protocol);
        libusb_close(handle);
        return false;
    }
    
    LOG_INFO("设备支持AOA协议，版本: v{}", protocol);
    
    // 发送配件信息
    const char* manufacturer = "USB Audio Streamer";
    const char* modelName = "Audio Receiver";
    const char* description = "USB Audio Accessory";
    const char* version = "1.0";
    const char* uri = "https://github.com";
    const char* serial = "12345678";
    
    result = libusb_control_transfer(
        handle, 
        LIBUSB_ENDPOINT_OUT | LIBUSB_REQUEST_TYPE_VENDOR, 
        AOA_ACCESSORY_SEND_STRING, 
        0, 
        0, 
        reinterpret_cast<unsigned char*>(const_cast<char*>(manufacturer)), 
        strlen(manufacturer) + 1, 
        1000
    );
    
    if (result < 0) {
        LOG_ERROR("发送制造商信息失败: {}", libusb_strerror(static_cast<libusb_error>(result)));
        libusb_close(handle);
        return false;
    }
    
    // 发送其他字符串信息（略，实际应用中需要完整实现）
    // 为了简化示例，这里省略了其他字符串的发送代码
    
    LOG_DEBUG("配件信息发送完成");
    
    // 启动AOA模式
    result = libusb_control_transfer(
        handle, 
        LIBUSB_ENDPOINT_OUT | LIBUSB_REQUEST_TYPE_VENDOR, 
        AOA_ACCESSORY_START, 
        0, 
        0, 
        nullptr, 
        0, 
        1000
    );
    
    libusb_close(handle);
    
    if (result == 0) {
        LOG_INFO("AOA模式启动成功，设备将重新枚举");
        return true;
    } else {
        LOG_ERROR("AOA模式启动失败: {}", libusb_strerror(static_cast<libusb_error>(result)));
        return false;
    }
}

bool AOAAudioStreamer::connectToAOADevice(libusb_device* device) {
    int result = libusb_open(device, &m_deviceHandle);
    
    if (result != LIBUSB_SUCCESS) {
        LOG_ERROR("无法打开设备: {}", libusb_strerror(static_cast<libusb_error>(result)));
        return false;
    }
    
    // 获取设备描述符
    struct libusb_device_descriptor desc;
    result = libusb_get_device_descriptor(device, &desc);
    if (result == LIBUSB_SUCCESS) {
        LOG_INFO("设备已打开: VID={:04x}, PID={:04x}", desc.idVendor, desc.idProduct);
    }
    
    // 获取设备配置
    libusb_config_descriptor* config = nullptr;
    result = libusb_get_active_config_descriptor(device, &config);
    
    if (result != LIBUSB_SUCCESS) {
        LOG_ERROR("无法获取设备配置: {}", libusb_strerror(static_cast<libusb_error>(result)));
        libusb_close(m_deviceHandle);
        m_deviceHandle = nullptr;
        return false;
    }
    
    // 寻找并声明音频接口
    bool claimed = false;
    int claimedInterfaceIndex = -1;
    
    for (int i = 0; i < config->bNumInterfaces; ++i) {
        const libusb_interface* interface = &config->interface[i];
        
        for (int j = 0; j < interface->num_altsetting; ++j) {
            const libusb_interface_descriptor* ifDesc = &interface->altsetting[j];
            
            LOG_DEBUG("接口 {}:{}, 类: {}, 子类: {}, 协议: {}", 
                     i, j, ifDesc->bInterfaceClass, ifDesc->bInterfaceSubClass, ifDesc->bInterfaceProtocol);
            
            // 检查是否为音频接口
            if (ifDesc->bInterfaceClass == LIBUSB_CLASS_AUDIO) {
                result = libusb_claim_interface(m_deviceHandle, i);
                
                if (result == LIBUSB_SUCCESS) {
                    claimed = true;
                    claimedInterfaceIndex = i;
                    LOG_INFO("成功声明音频接口: {}", i);
                    break;
                } else {
                    LOG_WARNING("声明接口 {} 失败: {}", i, libusb_strerror(static_cast<libusb_error>(result)));
                }
            }
        }
        
        if (claimed) {
            break;
        }
    }
    
    libusb_free_config_descriptor(config);
    
    if (!claimed) {
        LOG_ERROR("无法声明音频接口");
        libusb_close(m_deviceHandle);
        m_deviceHandle = nullptr;
        return false;
    }
    
    setStatus(AudioStreamStatus::DEVICE_CONNECTED);
    
    // 启动音频流线程
    if (m_streamThread.joinable()) {
        LOG_DEBUG("等待之前的音频流线程结束");
        m_streamThread.join();
    }
    
    LOG_INFO("启动新的音频流线程");
    m_streamThread = std::thread(&AOAAudioStreamer::streamThreadFunc, this);
    
    return true;
}

bool AOAAudioStreamer::initializeAudioSystem() {
    LOG_INFO("初始化音频系统");
    
#ifdef WIN32
    // Windows平台使用WASAPI
    WASAPIAudioStream* stream = new WASAPIAudioStream();
    
    // 初始化COM
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr)) {
        LOG_ERROR("COM初始化失败: {}", hr);
        delete stream;
        return false;
    }
    
    // 创建设备枚举器
    hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator),
        nullptr,
        CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator),
        reinterpret_cast<void**>(&stream->enumerator)
    );
    
    if (FAILED(hr)) {
        LOG_ERROR("创建音频设备枚举器失败: {}", hr);
        delete stream;
        CoUninitialize();
        return false;
    }
    
    // 获取默认音频渲染设备
    hr = stream->enumerator->GetDefaultAudioEndpoint(
        eRender, 
        eConsole, 
        &stream->device
    );
    
    if (FAILED(hr)) {
        LOG_ERROR("获取默认音频渲染设备失败: {}", hr);
        delete stream;
        CoUninitialize();
        return false;
    }
    
    // 激活IAudioClient接口
    hr = stream->device->Activate(
        __uuidof(IAudioClient),
        CLSCTX_ALL,
        nullptr,
        reinterpret_cast<void**>(&stream->audioClient)
    );
    
    if (FAILED(hr)) {
        LOG_ERROR("激活IAudioClient接口失败: {}", hr);
        delete stream;
        CoUninitialize();
        return false;
    }
    
    // 获取设备支持的格式
    WAVEFORMATEX* defaultFormat = nullptr;
    hr = stream->audioClient->GetMixFormat(&defaultFormat);
    
    if (FAILED(hr)) {
        LOG_ERROR("获取音频格式失败: {}", hr);
        delete stream;
        CoUninitialize();
        return false;
    }
    
    // 我们需要低延迟，所以设置独占模式
    REFERENCE_TIME hnsRequestedDuration = m_targetLatency * 10000; // 将毫秒转换为100纳秒单位
    
    LOG_INFO("尝试以独占模式初始化音频系统，目标延迟: {}ms", m_targetLatency);
    
    hr = stream->audioClient->Initialize(
        AUDCLNT_SHAREMODE_EXCLUSIVE,  // 独占模式以降低延迟
        0,  // 标志
        hnsRequestedDuration,
        0,  // 刷新率（独占模式下忽略）
        defaultFormat,
        nullptr
    );
    
    if (FAILED(hr)) {
        // 如果独占模式失败，尝试共享模式
        LOG_INFO("独占模式初始化失败，尝试共享模式");
        hr = stream->audioClient->Initialize(
            AUDCLNT_SHAREMODE_SHARED,  // 共享模式
            0, 
            hnsRequestedDuration,
            0,
            defaultFormat,
            nullptr
        );
        
        if (FAILED(hr)) {
            LOG_ERROR("音频系统初始化失败: {}", hr);
            CoTaskMemFree(defaultFormat);
            delete stream;
            CoUninitialize();
            return false;
        }
        LOG_INFO("音频系统以共享模式初始化成功");
    } else {
        LOG_INFO("音频系统以独占模式初始化成功");
    }
    
    // 获取缓冲区大小
    hr = stream->audioClient->GetBufferSize(&stream->bufferFrameCount);
    
    if (FAILED(hr)) {
        LOG_ERROR("获取音频缓冲区大小失败: {}", hr);
        CoTaskMemFree(defaultFormat);
        delete stream;
        CoUninitialize();
        return false;
    }
    
    LOG_INFO("音频缓冲区大小: {} 帧", stream->bufferFrameCount);
    
    // 激活IAudioRenderClient接口
    hr = stream->audioClient->GetService(
        __uuidof(IAudioRenderClient),
        reinterpret_cast<void**>(&stream->renderClient)
    );
    
    if (FAILED(hr)) {
        LOG_ERROR("激活IAudioRenderClient接口失败: {}", hr);
        CoTaskMemFree(defaultFormat);
        delete stream;
        CoUninitialize();
        return false;
    }
    
    stream->waveFormat = defaultFormat;
    stream->isInitialized = true;
    m_audioStreamHandle = stream;
    
    LOG_INFO("音频系统初始化成功，采样率: {}Hz, 声道数: {}, 位深度: {}", 
             stream->waveFormat->nSamplesPerSec, 
             stream->waveFormat->nChannels, 
             stream->waveFormat->wBitsPerSample);
    
    return true;
#else
    // Linux/Mac平台可以使用其他音频API，如ALSA、PulseAudio或CoreAudio
    // 这里只是简单返回true，实际应用中需要完整实现
    LOG_INFO("初始化Linux/Mac音频系统");
    return true;
#endif
}

bool AOAAudioStreamer::playAudio(const uint8_t* data, size_t size) {
#ifdef WIN32
    WASAPIAudioStream* stream = static_cast<WASAPIAudioStream*>(m_audioStreamHandle);
    
    if (!stream || !stream->isInitialized || !stream->audioClient || !stream->renderClient) {
        LOG_WARNING("音频系统未初始化或组件缺失");
        return false;
    }
    
    // 获取可用缓冲区空间
    UINT32 padding;
    HRESULT hr = stream->audioClient->GetCurrentPadding(&padding);
    
    if (FAILED(hr)) {
        LOG_ERROR("获取音频缓冲区填充状态失败: {}", hr);
        return false;
    }
    
    UINT32 availableFrames = stream->bufferFrameCount - padding;
    UINT32 framesToWrite = static_cast<UINT32>(size / (stream->waveFormat->nChannels * stream->waveFormat->wBitsPerSample / 8));
    
    if (framesToWrite > availableFrames) {
        LOG_DEBUG("音频缓冲区空间不足，请求: {} 帧，可用: {} 帧，将写入: {} 帧", 
                 framesToWrite, availableFrames, availableFrames);
        framesToWrite = availableFrames;
    }
    
    if (framesToWrite == 0) {
        LOG_DEBUG("音频缓冲区已满，无法写入数据");
        return true;
    }
    
    // 获取缓冲区
    BYTE* buffer;
    hr = stream->renderClient->GetBuffer(framesToWrite, &buffer);
    
    if (FAILED(hr)) {
        LOG_ERROR("获取音频渲染缓冲区失败: {}", hr);
        return false;
    }
    
    // 复制音频数据
    size_t bytesToCopy = framesToWrite * stream->waveFormat->nChannels * stream->waveFormat->wBitsPerSample / 8;
    
    if (bytesToCopy > size) {
        LOG_DEBUG("音频数据不足，需要: {} 字节，实际: {} 字节", bytesToCopy, size);
        bytesToCopy = size;
    }
    
    memcpy(buffer, data, bytesToCopy);
    
    // 如果有剩余空间，填充0
    if (bytesToCopy < framesToWrite * stream->waveFormat->nChannels * stream->waveFormat->wBitsPerSample / 8) {
        size_t bytesToZero = framesToWrite * stream->waveFormat->nChannels * stream->waveFormat->wBitsPerSample / 8 - bytesToCopy;
        memset(buffer + bytesToCopy, 0, bytesToZero);
        LOG_DEBUG("填充零数据: {} 字节", bytesToZero);
    }
    
    // 释放缓冲区
    hr = stream->renderClient->ReleaseBuffer(framesToWrite, 0);
    
    if (FAILED(hr)) {
        LOG_ERROR("释放音频渲染缓冲区失败: {}", hr);
        return false;
    }
    
    // 确保音频流已启动
    static bool isPlaying = false;
    if (!isPlaying) {
        LOG_INFO("启动音频播放");
        hr = stream->audioClient->Start();
        isPlaying = SUCCEEDED(hr);
        
        if (isPlaying) {
            LOG_INFO("音频播放已成功启动");
        } else {
            LOG_ERROR("启动音频播放失败: {}", hr);
        }
    }
    
    return true;
#else
    // Linux/Mac平台的实现
    LOG_DEBUG("在Linux/Mac平台播放音频数据: {} 字节", size);
    return true;
#endif
}

void AOAAudioStreamer::closeAudioSystem() {
#ifdef WIN32
    WASAPIAudioStream* stream = static_cast<WASAPIAudioStream*>(m_audioStreamHandle);
    
    if (stream) {
        delete stream;
        m_audioStreamHandle = nullptr;
        CoUninitialize();
    }
#endif
}

// 获取音频参数
size_t AOAAudioStreamer::getSampleRate() const {
    return m_sampleRate;
}

size_t AOAAudioStreamer::getChannels() const {
    return m_channels;
}

size_t AOAAudioStreamer::getBitDepth() const {
    return m_bitDepth;
}

size_t AOAAudioStreamer::getBufferSize() const {
    return m_bufferSize;
}

size_t AOAAudioStreamer::getTargetLatency() const {
    return m_targetLatency;
}

// 从配置更新音频参数
void AOAAudioStreamer::updateAudioParamsFromConfig() {
    // 从配置管理器获取音频参数
    m_sampleRate = CONFIG->getInt("audio.sample_rate", DEFAULT_AUDIO_SAMPLE_RATE);
    m_channels = CONFIG->getInt("audio.channels", DEFAULT_AUDIO_CHANNELS);
    m_bitDepth = CONFIG->getInt("audio.bit_depth", DEFAULT_AUDIO_BIT_DEPTH);
    m_bufferSize = CONFIG->getInt("audio.buffer_size", DEFAULT_AUDIO_BUFFER_SIZE);
    m_targetLatency = CONFIG->getInt("audio.target_latency", DEFAULT_TARGET_LATENCY_MS);
    
    // 调整音频缓冲区大小
    m_audioBuffer.reserve(m_bufferSize * m_channels * (m_bitDepth / 8));
    
    // 如果音频系统已经初始化，重新初始化以应用新参数
    if (m_audioStreamHandle) {
        closeAudioSystem();
        initializeAudioSystem();
    }
}

// 将AudioStreamStatus枚举转换为字符串
std::string AOAAudioStreamer::audioStreamStatusToString(AudioStreamStatus status) {
    switch (status) {
        case AudioStreamStatus::DISCONNECTED:
            return "未连接";
        case AudioStreamStatus::DEVICE_FOUND:
            return "设备已找到";
        case AudioStreamStatus::DEVICE_CONNECTED:
            return "设备已连接";
        case AudioStreamStatus::AOA_MODE_ACTIVATED:
            return "AOA模式已激活";
        case AudioStreamStatus::AUDIO_STREAMING:
            return "音频流传输中";
        case AudioStreamStatus::ERROR_DEVICE_NOT_SUPPORTED:
            return "设备不支持";
        case AudioStreamStatus::ERROR_AOA_PROTOCOL:
            return "AOA协议错误";
        case AudioStreamStatus::ERROR_AUDIO_SYSTEM:
            return "音频系统错误";
        case AudioStreamStatus::ERROR_USB_COMMUNICATION:
            return "USB通信错误";
        default:
            return "未知状态";
    }
}