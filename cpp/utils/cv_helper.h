#ifndef _CV_HELPER_H_
#define _CV_HELPER_H_

#include <opencv2/opencv.hpp>
#include "common.h"

// 确保声明存在
int wrap_mat_to_buffer(const cv::Mat& mat, image_buffer_t& buf, image_format_t fmt);

#endif