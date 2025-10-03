cmake_minimum_required(VERSION 3.10)
project(USB_Audio_Streamer)

# 设置C++标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 输出目录设置
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# 包含头文件目录
include_directories(
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/libs/libusb/include
)

# 链接库目录
link_directories(
    ${PROJECT_SOURCE_DIR}/libs/libusb/lib
)

# 搜索源文件
file(GLOB SOURCES "${PROJECT_SOURCE_DIR}/src/*.cpp")

# 添加可执行文件
add_executable(usb_audio_streamer ${SOURCES})

# 根据平台添加不同的库依赖
if(WIN32)
    # Windows平台
    target_link_libraries(usb_audio_streamer
        libusb-1.0
        winmm
        ole32
        setupapi
    )
    
    # 添加Windows定义
    target_compile_definitions(usb_audio_streamer PRIVATE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
else()
    # Linux/Mac平台
    target_link_libraries(usb_audio_streamer
        usb-1.0
        pthread
    )
endif()

# 添加编译选项
if(CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
    # MSVC编译器选项
    target_compile_options(usb_audio_streamer PRIVATE
        /W4
        /WX
        /O2  # 优化编译
    )
else()
    # GCC/Clang编译器选项
    target_compile_options(usb_audio_streamer PRIVATE
        -Wall
        -Wextra
        -Werror
        -O3  # 优化编译
        -march=native  # 使用本地CPU架构优化
    )
endif()

# 安装配置
install(TARGETS usb_audio_streamer
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

# 复制所需的DLL文件到输出目录（仅Windows平台）
if(WIN32)
    add_custom_command(TARGET usb_audio_streamer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/libs/libusb/bin/libusb-1.0.dll"
        $<TARGET_FILE_DIR:usb_audio_streamer>
    )
endif()