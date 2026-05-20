#ifndef _DRM_MANAGER_H_
#define _DRM_MANAGER_H_

#include <stdint.h>
#include <stddef.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

// 显存结构体 (保持不变)
typedef struct {
    int fd;             // DMA-BUF fd
    void *virt_addr;    // CPU 虚拟地址
    size_t size;
    int handle;         // GEM handle
    int width;
    int height;
    int stride;
    uint32_t fb_id;     // FrameBuffer ID
} drm_buffer_t;

class DrmManager {
public:
    DrmManager();
    ~DrmManager();

    // 初始化 DRM 设备和显示控制器
    int init();
    
    // 申请显存 (RGA/显示专用)
    int alloc_buffer(int width, int height, int bpp, drm_buffer_t *buf);
    
    // 释放显存
    void free_buffer(drm_buffer_t *buf);
    
    // 显示 Buffer 到屏幕
    int show(drm_buffer_t *buf);

private:
    int drm_fd_;
    
    // 显示相关资源
    uint32_t conn_id_;
    uint32_t crtc_id_;
    drmModeModeInfo mode_;
    bool mode_valid_;

    // 内部辅助函数
    int init_display();
};

#endif