#include <stdio.h>
#include <sys/time.h>
#include <thread>
#include <vector>
#include <string>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <iostream>
#include <unistd.h>
#include <atomic>
#include <opencv2/opencv.hpp>

#include "yolov5.h"
#include "image_utils.h"
#include "system_monitor.h"
#include "drm_manager.h"  // 【变动】只引这一个头文件
#include "cv_helper.h"

#define INFER_THREAD_NUM 3
#define DISP_WIDTH 1920
#define DISP_HEIGHT 1080
#define MAX_QUEUE_SIZE 5

struct FrameData {
    int cam_id;
    cv::Mat img;
    long frame_id;
    
};

/**
 * @brief 应用程序上下文
 */
struct AppContext {
    std::atomic<bool> running;
    std::atomic<float> fps;
    std::string detect_info;
    
    std::mutex display_mutex;
    
    // 【变动】DRM 管理器放在这里
    DrmManager drm_mgr;
    drm_buffer_t disp_drm;
    cv::Mat disp_mat;
    
    CpuUsage cpu_tracker;
    std::vector<double> last_cpu_data;

    AppContext() : running(true), fps(0.0f) {}
};


class SafeQueue {
    std::queue<FrameData> queue_;
    std::mutex mutex_;
    std::condition_variable cond_;
public:
    void push_drop_old(FrameData data) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (queue_.size() >= MAX_QUEUE_SIZE) queue_.pop();
        queue_.push(data);
        lock.unlock();
        cond_.notify_one();
    }
    bool pop(FrameData& data, AppContext* ctx) {
        std::unique_lock<std::mutex> lock(mutex_);
        cond_.wait(lock, [this, ctx]{ return !queue_.empty() || !ctx->running; });
        if (!ctx->running) return false;
        data = queue_.front();
        queue_.pop();
        return true;
    }
};
SafeQueue task_queue;

// ... (capture_worker 保持完全不变，略去以节省篇幅) ...
/**
 * @brief 
 * 
 * @param input_source 
 * @param ctx 
 */
void capture_worker(std::string input_source, AppContext* ctx) {
    // ... 代码内容与之前完全一致，请直接保留原代码 ...
    // 简单起见，我这里贴出关键部分
    printf("[Capture] 启动...\n");
    cv::VideoCapture capture;
    std::string gst_pipeline = "rtspsrc location=" + input_source + " latency=200 protocols=udp ! decodebin ! queue max-size-buffers=1 leaky=2 ! videoconvert ! video/x-raw,format=NV12 ! appsink max-buffers=1 drop=true sync=false";
    capture.open(gst_pipeline, cv::CAP_GSTREAMER);
    if (!capture.isOpened()) { ctx->running = false; return; }
    cv::Mat frame;
    long frame_counter = 0;
    struct timeval start_time, end_time;
    gettimeofday(&start_time, nullptr);
    while(ctx->running) {
        if (!capture.read(frame)) { usleep(10000); continue; }
        frame_counter++;
        if (frame_counter % 30 == 0) {
            gettimeofday(&end_time, nullptr);
            long duration = (end_time.tv_sec - start_time.tv_sec) * 1000 + (end_time.tv_usec - start_time.tv_usec) / 1000;
            ctx->fps = 30.0f / (duration / 1000.0f);
            gettimeofday(&start_time, nullptr);
        }
        FrameData data; data.cam_id = 0; data.img = frame.clone(); data.frame_id = frame_counter;
        task_queue.push_drop_old(data);
    }
    capture.release();
}

void inference_worker(int thread_id, const char* model_path, AppContext* ctx) 
{
    printf("[Infer %d] 启动...\n", thread_id);
    rknn_app_context_t app_ctx;
    memset(&app_ctx, 0, sizeof(rknn_app_context_t));
    if (init_yolov5_model(model_path, &app_ctx) != 0) return;

    drm_buffer_t thread_input_drm;
    // 【变动】使用 ctx->drm_mgr 调用
    if (ctx->drm_mgr.alloc_buffer(1920, 1080, 2, &thread_input_drm) < 0) return;

    FrameData data;
    image_buffer_t src_image; 
    object_detect_result_list od_results;

    while(ctx->running) {
        if (!task_queue.pop(data, ctx)) break;

        wrap_mat_to_buffer(data.img, src_image, IMAGE_FORMAT_YUV420SP_NV12);
        inference_yolov5_model(&app_ctx, &src_image, &od_results);

        // 1. 生成检测报告
        std::string temp_log = "";
        if (od_results.count > 0) {
            char line_buf[128];
            for(int i=0; i<od_results.count; i++) {
                object_detect_result *det = &(od_results.results[i]);
                sprintf(line_buf, " %2d. %-10s (%2.0f%%)  Pos:[%4d,%4d] Size:[%3dx%3d]\033[K", 
                        i+1, coco_cls_to_name(det->cls_id), det->prop * 100,
                        det->box.left, det->box.top, det->box.right - det->box.left, det->box.bottom - det->box.top);
                temp_log += std::string(line_buf);
                if (i < od_results.count - 1) temp_log += "\n";
            }
        } else {
            temp_log = " -- No Object Detected --\033[K";
        }

        // 2. 显示处理
        {
            size_t copy_size = data.img.total() * data.img.elemSize();
            if (copy_size <= thread_input_drm.size) memcpy(thread_input_drm.virt_addr, data.img.data, copy_size);

            image_buffer_t rga_src; memset(&rga_src, 0, sizeof(image_buffer_t));
            rga_src.fd = thread_input_drm.fd;
            rga_src.width = data.img.cols;
            rga_src.height = data.img.rows * 2 / 3; 
            rga_src.format = IMAGE_FORMAT_YUV420SP_NV12;

            image_buffer_t rga_dst; memset(&rga_dst, 0, sizeof(image_buffer_t));
            
            {
                std::unique_lock<std::mutex> lock(ctx->display_mutex);
                ctx->detect_info = temp_log;

                rga_dst.fd = ctx->disp_drm.fd;
                rga_dst.width = ctx->disp_drm.width;
                rga_dst.height = ctx->disp_drm.height;
                rga_dst.format = IMAGE_FORMAT_BGRA8888;

                convert_image(&rga_src, &rga_dst, NULL, NULL, 0);

                cv::Scalar color_list[] = { cv::Scalar(255, 0, 0), cv::Scalar(0, 255, 0), cv::Scalar(0, 0, 255), cv::Scalar(255, 255, 0), cv::Scalar(0, 255, 255) };
                for (int i = 0; i < od_results.count; i++) {
                    object_detect_result *det = &(od_results.results[i]);
                    cv::Scalar color = color_list[det->cls_id % 5];
                    float scale_x = (float)ctx->disp_drm.width / src_image.width;
                    float scale_y = (float)ctx->disp_drm.height / src_image.height;
                    int x1 = det->box.left * scale_x; int y1 = det->box.top * scale_y;
                    int x2 = det->box.right * scale_x; int y2 = det->box.bottom * scale_y;

                    cv::rectangle(ctx->disp_mat, cv::Point(x1, y1), cv::Point(x2, y2), color, 3);
                    char text[64];
                    sprintf(text, "%s %.0f%%", coco_cls_to_name(det->cls_id), det->prop * 100);
                    cv::putText(ctx->disp_mat, text, cv::Point(x1, y1 - 10), cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 0, 255), 2);
                }

                char osd_buf[64];
                double avg_cpu = 0;
                if (!ctx->last_cpu_data.empty()) avg_cpu = ctx->last_cpu_data[0];
                sprintf(osd_buf, "FPS: %.0f  CPU: %.0f%%", (float)ctx->fps, avg_cpu);
                cv::putText(ctx->disp_mat, osd_buf, cv::Point(40, 60), cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 255, 255), 2);
            }
        }
    }
    // 【变动】使用 ctx->drm_mgr 释放
    ctx->drm_mgr.free_buffer(&thread_input_drm);
    release_yolov5_model(&app_ctx);
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("Usage: %s <model> <rtsp>\n", argv[0]); return -1; }
    
    // 1. 初始化上下文
    AppContext ctx;

    // 2. 初始化 DRM (集成在一起了)
    if (ctx.drm_mgr.init() < 0) {
        printf("DRM Manager Init Failed!\n");
        return -1;
    }

    // 3. 申请显示 Buffer
    if (ctx.drm_mgr.alloc_buffer(DISP_WIDTH, DISP_HEIGHT, 4, &ctx.disp_drm) < 0) {
        printf("Alloc Display Buffer Failed!\n");
        return -1;
    }
    printf("[System] Global Display Buffer Allocated (FD: %d)\n", ctx.disp_drm.fd);

    ctx.disp_mat = cv::Mat(DISP_HEIGHT, DISP_WIDTH, CV_8UC4, ctx.disp_drm.virt_addr, ctx.disp_drm.stride);

    init_post_process();
    std::vector<std::thread> workers;
    for(int i=0; i<INFER_THREAD_NUM; i++) 
        workers.push_back(std::thread(inference_worker, i, argv[1], &ctx));
    workers.push_back(std::thread(capture_worker, std::string(argv[2]), &ctx));

    int loop_idx = 0;
    printf("\033[2J");

    while(ctx.running) {
        if (loop_idx % 30 == 0) { 
             std::vector<double> usages = ctx.cpu_tracker.get_all_usage();
             if (!usages.empty()) {
                 ctx.last_cpu_data = usages;
                 printf("\033[H"); 
                 printf("================ System Monitor ================\033[K\n");
                 printf(" FPS: %-5.1f  |  Avg CPU: %-5.1f%%\033[K\n", (float)ctx.fps, usages[0]);
                 printf("------------------------------------------------\033[K\n");
                 printf(" CPU Cores Usage:\033[K\n");
                 printf("  [0-3]: %3.0f%% %3.0f%% %3.0f%% %3.0f%%\033[K\n", usages[1], usages[2], usages[3], usages[4]);
                 printf("  [4-7]: %3.0f%% %3.0f%% %3.0f%% %3.0f%%\033[K\n", usages[5], usages[6], usages[7], usages[8]);
                 printf("------------------------------------------------\033[K\n");
                 printf(" Hardware Load:\033[K\n");
                 printf("  %s\033[K\n", get_npu_load_str().c_str());
                 printf("  %s\033[K\n", get_rga_load_str().c_str());
                 printf("------------------------------------------------\033[K\n");
                 printf(" Detection List:\033[K\n");
                 printf("\033[1;32m%s\033[0m\n", ctx.detect_info.c_str()); 
                 printf("================================================\033[K\n");
                 printf("\033[J"); 
                 fflush(stdout);
             }
        }

        {
            std::unique_lock<std::mutex> lock(ctx.display_mutex);
            if (!ctx.disp_mat.empty()) {
                // 【变动】使用 ctx->drm_mgr 显示
                int ret = ctx.drm_mgr.show(&ctx.disp_drm);
                if (ret < 0) usleep(5000); 
            }
        }
        
        usleep(5000); 
        loop_idx++;
    }

    ctx.running = false;
    for(auto &t : workers) if(t.joinable()) t.join();
    
    // 【变动】统一释放
    ctx.drm_mgr.free_buffer(&ctx.disp_drm);
    // DrmManager 析构时会自动 close(fd)，不需要手动 deinit
    
    return 0;
}