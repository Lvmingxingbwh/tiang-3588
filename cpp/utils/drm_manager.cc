#include "drm_manager.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>

// 格式定义
#ifndef DRM_FORMAT_ARGB8888
#define DRM_FORMAT_ARGB8888 0x34325241
#endif
#ifndef DRM_FORMAT_XRGB8888
#define DRM_FORMAT_XRGB8888 0x34325258
#endif

DrmManager::DrmManager() : drm_fd_(-1), conn_id_(0), crtc_id_(0), mode_valid_(false) {}

DrmManager::~DrmManager() {
    if (drm_fd_ >= 0) {
        close(drm_fd_);
        drm_fd_ = -1;
    }
}

int DrmManager::init() {
    // 1. 打开设备
    if (drm_fd_ < 0) {
        drm_fd_ = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
        if (drm_fd_ < 0) {
            printf("[DRM] Failed to open /dev/dri/card0\n");
            return -1;
        }
    }
    
    // 2. 初始化显示资源
    return init_display();
}

int DrmManager::init_display() {
    drmModeRes *res = drmModeGetResources(drm_fd_);
    if (!res) return -1;

    // 找 Connector
    drmModeConnector *conn = NULL;
    for (int i = 0; i < res->count_connectors; i++) {
        conn = drmModeGetConnector(drm_fd_, res->connectors[i]);
        if (conn && conn->connection == DRM_MODE_CONNECTED) break;
        if (conn) { drmModeFreeConnector(conn); conn = NULL; }
    }
    if (!conn) { 
        printf("[DRM] No connected display found!\n");
        drmModeFreeResources(res); 
        return -1; 
    }
    conn_id_ = conn->connector_id;

    // 找 Mode (1080P)
    mode_valid_ = false;
    for (int i = 0; i < conn->count_modes; i++) {
        if (conn->modes[i].hdisplay == 1920 && conn->modes[i].vdisplay == 1080) {
            mode_ = conn->modes[i];
            mode_valid_ = true;
            break;
        }
    }
    if (!mode_valid_ && conn->count_modes > 0) {
        mode_ = conn->modes[0];
        mode_valid_ = true;
    }

    // 找 CRTC
    if (conn->encoder_id) {
        drmModeEncoder *enc = drmModeGetEncoder(drm_fd_, conn->encoder_id);
        if (enc) { crtc_id_ = enc->crtc_id; drmModeFreeEncoder(enc); }
    }
    if (crtc_id_ == 0 && res->count_crtcs > 0) crtc_id_ = res->crtcs[0];

    printf("[DRM] Init Done. Mode: %dx%d (CRTC: %d, FD: %d)\n", 
            mode_.hdisplay, mode_.vdisplay, crtc_id_, drm_fd_);
            
    drmModeFreeConnector(conn);
    drmModeFreeResources(res);
    return 0;
}

int DrmManager::alloc_buffer(int width, int height, int bpp, drm_buffer_t *buf) {
    if (drm_fd_ < 0) return -1;

    struct drm_mode_create_dumb alloc_args;
    memset(&alloc_args, 0, sizeof(alloc_args));
    alloc_args.width = width;
    alloc_args.height = height;
    alloc_args.bpp = bpp * 8; 

    if (ioctl(drm_fd_, DRM_IOCTL_MODE_CREATE_DUMB, &alloc_args) < 0) {
        printf("[DRM] Create dumb buffer failed\n");
        return -1;
    }

    buf->handle = alloc_args.handle;
    buf->stride = alloc_args.pitch;
    buf->size = alloc_args.size;
    buf->width = width;
    buf->height = height;
    buf->fb_id = 0; // 初始化

    // Export FD
    struct drm_prime_handle prime_args;
    memset(&prime_args, 0, sizeof(prime_args));
    prime_args.handle = buf->handle;
    prime_args.flags = DRM_CLOEXEC | DRM_RDWR;
    
    if (ioctl(drm_fd_, DRM_IOCTL_PRIME_HANDLE_TO_FD, &prime_args) < 0) {
        free_buffer(buf);
        return -1;
    }
    buf->fd = prime_args.fd;

    // Map
    struct drm_mode_map_dumb map_args;
    memset(&map_args, 0, sizeof(map_args));
    map_args.handle = buf->handle;
    
    if (ioctl(drm_fd_, DRM_IOCTL_MODE_MAP_DUMB, &map_args) < 0) {
        free_buffer(buf);
        return -1;
    }

    buf->virt_addr = mmap(0, buf->size, PROT_READ | PROT_WRITE, MAP_SHARED, drm_fd_, map_args.offset);
    if (buf->virt_addr == MAP_FAILED) {
        free_buffer(buf);
        return -1;
    }
    
    memset(buf->virt_addr, 0, buf->size);
    return 0;
}

void DrmManager::free_buffer(drm_buffer_t *buf) {
    if (buf->virt_addr && buf->virt_addr != MAP_FAILED) munmap(buf->virt_addr, buf->size);
    if (buf->fd >= 0) close(buf->fd);
    
    if (buf->fb_id > 0 && drm_fd_ >= 0) {
        drmModeRmFB(drm_fd_, buf->fb_id);
    }

    if (drm_fd_ >= 0) {
        struct drm_mode_destroy_dumb destroy_args;
        memset(&destroy_args, 0, sizeof(destroy_args));
        destroy_args.handle = buf->handle;
        ioctl(drm_fd_, DRM_IOCTL_MODE_DESTROY_DUMB, &destroy_args);
    }
}

int DrmManager::show(drm_buffer_t *buf) {
    if (drm_fd_ < 0 || !mode_valid_) return -1;

    if (buf->fb_id == 0) {
        uint32_t handles[4] = { (uint32_t)buf->handle, 0, 0, 0 };
        uint32_t pitches[4] = { (uint32_t)buf->stride, 0, 0, 0 };
        uint32_t offsets[4] = { 0, 0, 0, 0 };
        
        int ret = drmModeAddFB2(drm_fd_, buf->width, buf->height, 
                                DRM_FORMAT_ARGB8888, 
                                handles, pitches, offsets, &buf->fb_id, 0);
        
        if (ret) ret = drmModeAddFB2(drm_fd_, buf->width, buf->height, 
                                     DRM_FORMAT_XRGB8888, handles, pitches, offsets, &buf->fb_id, 0);
        if (ret) ret = drmModeAddFB(drm_fd_, buf->width, buf->height, 24, 32, buf->stride, buf->handle, &buf->fb_id);
        
        if (ret) return -1;
    }

    return drmModeSetCrtc(drm_fd_, crtc_id_, buf->fb_id, 0, 0, &conn_id_, 1, &mode_);
}