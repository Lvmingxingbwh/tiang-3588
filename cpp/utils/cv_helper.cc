#include "cv_helper.h"
#include <stdio.h>

int wrap_mat_to_buffer(const cv::Mat& mat, image_buffer_t& buf, image_format_t fmt)
{
    if (mat.empty()) return -1;

    buf.width = mat.cols;
    buf.height = mat.rows;
    buf.width_stride = mat.cols;
    buf.height_stride = mat.rows;
    buf.format = fmt;
    buf.virt_addr = (unsigned char*)mat.data;
    buf.fd = -1; // CPU 内存，无 fd
    buf.size = mat.total() * mat.elemSize();

    // NV12 高度修正
    if (fmt == IMAGE_FORMAT_YUV420SP_NV12) {
        buf.height = mat.rows * 2 / 3;
        buf.height_stride = buf.height;
    }

    return 0;
}