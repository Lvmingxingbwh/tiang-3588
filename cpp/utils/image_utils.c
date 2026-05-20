#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "im2d.h"
#include "rga.h"
#include "RgaUtils.h"

#include "common.h"
#include "image_utils.h"

// 辅助函数：获取 RGA 格式枚举
static int get_rga_fmt(image_format_t fmt) {
    switch (fmt)
    {
    case IMAGE_FORMAT_RGB888: return RK_FORMAT_RGB_888;
    case IMAGE_FORMAT_BGR888: return RK_FORMAT_BGR_888; 
    case IMAGE_FORMAT_RGBA8888: return RK_FORMAT_RGBA_8888;
    case IMAGE_FORMAT_BGRA8888: return RK_FORMAT_BGRA_8888; // <--- 【新增这一行】
    case IMAGE_FORMAT_YUV420SP_NV12: return RK_FORMAT_YCbCr_420_SP;
    case IMAGE_FORMAT_YUV420SP_NV21: return RK_FORMAT_YCrCb_420_SP;
    default: return -1;
    }
}

int get_image_size(image_buffer_t* image)
{
    if (image == NULL) return 0;
    switch (image->format)
    {
    case IMAGE_FORMAT_RGB888:
    case IMAGE_FORMAT_BGR888:
        return image->width * image->height * 3;    
    case IMAGE_FORMAT_RGBA8888:
    case IMAGE_FORMAT_BGRA8888:  // <--- 【新增这一行】(和 RGBA 一样是 4 字节)
        return image->width * image->height * 4;
    case IMAGE_FORMAT_YUV420SP_NV12:
    case IMAGE_FORMAT_YUV420SP_NV21:
        return image->width * image->height * 3 / 2;
    default:
        return 0;
    }
}

// ... 头文件保持不变 ...

static int convert_image_rga(image_buffer_t* src_img, image_buffer_t* dst_img, image_rect_t* src_box, image_rect_t* dst_box, char color)
{
    // ================== 核心修改开始 ==================
    rga_buffer_t src;
    rga_buffer_t dst;

    // 1. 包装 SRC (优先使用 FD)
    if (src_img->fd > 0) {
        // 使用 wrapbuffer_fd 零拷贝
        src = wrapbuffer_fd(src_img->fd, src_img->width, src_img->height, get_rga_fmt(src_img->format));
        // 如果 common.h 里有 stride 字段建议加上，这里暂时用 width
        // src.stride = src_img->width_stride; 
    } else {
        // 只有虚拟地址 (仅用于小于4G的简单内存，如小图片)
        if (!src_img->virt_addr) return -1;
        src = wrapbuffer_virtualaddr((void*)src_img->virt_addr, src_img->width, src_img->height, get_rga_fmt(src_img->format));
    }

    // 2. 包装 DST (优先使用 FD)
    if (dst_img->fd > 0) {
        dst = wrapbuffer_fd(dst_img->fd, dst_img->width, dst_img->height, get_rga_fmt(dst_img->format));
    } else {
        if (!dst_img->virt_addr) return -1;
        dst = wrapbuffer_virtualaddr((void*)dst_img->virt_addr, dst_img->width, dst_img->height, get_rga_fmt(dst_img->format));
    }
    // ================== 核心修改结束 ==================

    // 3. 设置裁剪/缩放区域 (保持原逻辑不变)
    im_rect srect; 
    memset(&srect, 0, sizeof(srect));
    srect.width = src_img->width;
    srect.height = src_img->height;
    if (src_box != NULL) {
        srect.x = src_box->left;
        srect.y = src_box->top;
        srect.width = src_box->right - src_box->left + 1;
        srect.height = src_box->bottom - src_box->top + 1;
    }

    im_rect drect;
    memset(&drect, 0, sizeof(drect));
    drect.width = dst_img->width;
    drect.height = dst_img->height;
    if (dst_box != NULL) {
        drect.x = dst_box->left;
        drect.y = dst_box->top;
        drect.width = dst_box->right - dst_box->left + 1;
        drect.height = dst_box->bottom - dst_box->top + 1;
    }

    // 4. 执行 (C++ 风格空对象修正为 C 风格)
    rga_buffer_t pat; memset(&pat, 0, sizeof(pat));
    im_rect prect; memset(&prect, 0, sizeof(prect));

    // 调用 librga
    IM_STATUS status = improcess(src, dst, pat, srect, drect, prect, 0);
    
    if (status < 0) {
        printf("[RGA] Error: %s (Code: %d)\n", imStrError(status), status);
        return -1;
    }
    return 0;
}

// Letterbox 逻辑封装
int convert_image_with_letterbox(image_buffer_t* src_image, image_buffer_t* dst_image, letterbox_t* letterbox, char color)
{
    int src_w = src_image->width;
    int src_h = src_image->height;
    int dst_w = dst_image->width;
    int dst_h = dst_image->height;
    int resize_w = dst_w;
    int resize_h = dst_h;

    float scale = 1.0;
    
    // 计算缩放比例
    float _scale_w = (float)dst_w / src_w;
    float _scale_h = (float)dst_h / src_h;
    
    if (_scale_w < _scale_h) {
        scale = _scale_w;
        resize_h = (int)(src_h * scale);
        resize_w = dst_w;
    } else {
        scale = _scale_h;
        resize_w = (int)(src_w * scale);
        resize_h = dst_h;
    }

    // 居中计算
    int padding_w = dst_w - resize_w;
    int padding_h = dst_h - resize_h;
    
    image_rect_t src_box;
    src_box.left = 0;
    src_box.top = 0;
    src_box.right = src_w - 1;
    src_box.bottom = src_h - 1;

    image_rect_t dst_box;
    dst_box.left = padding_w / 2;
    dst_box.top = padding_h / 2;
    
    // RGA 对齐要求
    if (dst_box.left % 2 != 0) dst_box.left -= 1;
    if (dst_box.top % 2 != 0) dst_box.top -= 1;
    
    dst_box.right = dst_box.left + resize_w - 1;
    dst_box.bottom = dst_box.top + resize_h - 1;

    if (letterbox != NULL) {
        letterbox->scale = scale;
        letterbox->x_pad = dst_box.left;
        letterbox->y_pad = dst_box.top;
    }

    return convert_image_rga(src_image, dst_image, &src_box, &dst_box, color);
}
// --- 【新增】通用转换接口 ---
int convert_image(image_buffer_t* src_img, image_buffer_t* dst_img, image_rect_t* src_box, image_rect_t* dst_box, char color)
{
    // 直接调用内部的 RGA 转换函数
    return convert_image_rga(src_img, dst_img, src_box, dst_box, color);
}