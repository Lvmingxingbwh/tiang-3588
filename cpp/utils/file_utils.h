#ifndef _RKNN_ZERO_COPY_DEMO_FILE_UTILS_H_
#define _RKNN_ZERO_COPY_DEMO_FILE_UTILS_H_

#include <stdio.h>
#include <stdlib.h>

// 【新增】告诉 C++ 编译器：以下内容按 C 语言规则处理
#ifdef __cplusplus
extern "C" {
#endif

// 加载模型文件
unsigned char* load_model(const char* filename, int* model_size);

// 读取通用二进制数据
int read_data_from_file(const char *path, char **out_data);

// 【新增】结束 extern "C"
#ifdef __cplusplus
}
#endif

#endif