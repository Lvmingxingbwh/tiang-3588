cmake_minimum_required(VERSION 3.4.1)
project(rknn_yolov5_demo)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_FLAGS "-pthread")

# 1. 寻找系统库
find_package(OpenCV REQUIRED)

# 2. 头文件路径
include_directories(${CMAKE_CURRENT_SOURCE_DIR})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/utils)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/rknpu2)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
# 为了防止找不到 drm.h，添加系统默认的 drm 头文件路径 (可选，通常系统自带)
include_directories(/usr/include/libdrm) 

# 3. 源码文件列表 
set(SRC_FILES
    main.cc
    postprocess.cc
    rknpu2/yolov5.cc
    utils/file_utils.c
    utils/image_utils.c
    utils/system_monitor.cc
    utils/cv_helper.cc
    utils/drm_manager.cc   # <--- 【新增】
)

# 4. 生成可执行文件
add_executable(rknn_yolov5_demo ${SRC_FILES})

# 5. 链接库
target_link_libraries(rknn_yolov5_demo
    ${OpenCV_LIBS}
    rknnrt
    rga
    drm                        # <--- 【建议新增】链接 DRM 库
)

# 6. 安装规则
install(TARGETS rknn_yolov5_demo DESTINATION ./)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../model DESTINATION ./)