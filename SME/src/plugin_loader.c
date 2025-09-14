// 包含 sem_file.h 头文件，定义 FileHandler 结构体和相关接口
#include "sem_file.h"
// 包含动态库加载相关头文件
#include <dlfcn.h>
// 包含目录操作相关头文件
#include <dirent.h>
// 标准输入输出头文件
#include <stdio.h>
// 标准库头文件，提供内存分配等功能
#include <stdlib.h>
// 字符串处理相关头文件
#include <string.h>
#include <errno.h>

// 日志
#include "log.h"

// 定义插件目录路径
#define PLUGIN_DIR "./plugins"

// 保存所有已加载插件的 FileHandler 指针数组，最多 20 个
static FileHandler* handlers[20];
// 已加载插件数量
static int          handler_count = 0;

// 加载插件函数，将 plugins 目录下所有 .so 文件动态加载并保存 handler
int load_plugins(const char* plugin_dir) {
    log_info("开始加载插件目录: %s", plugin_dir);

    // 打开插件目录
    DIR *dir = opendir(plugin_dir);
        // 如果打开失败，输出错误信息并返回
    if (!dir) {
        log_error("打开插件目录失败: %s", strerror(errno));
        return -1;
    }
    
    log_debug("插件目录打开成功，开始扫描.so文件");

        // 遍历目录下所有文件
    struct dirent *ent;
    int loaded_count = 0;
    while ((ent = readdir(dir)) != NULL) {
        // 判断文件名是否包含 .so，表示是动态库插件
        if (strstr(ent->d_name, ".so")) {
            log_debug("发现插件文件: %s", ent->d_name);
                // 构造插件文件完整路径
            char path[256];
            snprintf(path, sizeof(path), "%s/%s", plugin_dir, ent->d_name);

            // 加载动态库
            void *handle = dlopen(path, RTLD_NOW);
                // 加载失败则输出错误信息，跳过该插件
            if (!handle) {
                log_error("动态库加载失败: %s - %s", path, dlerror());
                continue;
            }
            log_debug("动态库加载成功: %s", path);

                // 获取插件导出的 get_file_handler 函数指针
            FileHandler* (*get_file_handler)() = dlsym(handle, "get_file_handler");
                // 获取失败则输出错误信息并关闭动态库
            if (!get_file_handler) {
                log_error("获取插件入口函数失败: %s - %s", path, dlerror());
                dlclose(handle);
                continue;
            }
            log_debug("找到插件入口函数: get_file_handler");

                // 调用 get_file_handler 获取插件的 FileHandler
            FileHandler *fh = get_file_handler();
            if (!fh) {
                log_error("插件返回空的FileHandler: %s", path);
                dlclose(handle);
                continue;
            }
            
            handlers[handler_count++] = fh;
            loaded_count++;

            log_info("插件加载成功: %s (类型=%s)", path, fh->type);
        }
    }
        // 关闭目录
    closedir(dir);
    log_info("插件加载完成，成功加载 %d 个插件", loaded_count);
    return 0;
}
// 根据文件名查找对应的插件 handler
FileHandler* get_handler_by_ext(const char *filename) {
    log_debug("查找文件对应的插件: %s", filename);
    
        // 查找文件名中的最后一个点，获取扩展名
    const char *dot = strrchr(filename, '.');
        // 没有扩展名则返回 NULL
    if (!dot) {
        log_debug("文件没有扩展名: %s", filename);
        return NULL;
    }
        // 获取扩展名字符串
    const char *ext = dot + 1;
    log_debug("文件扩展名: %s", ext);

        // 遍历所有已加载的 handler，查找 type 匹配的插件
    for (int i = 0; i < handler_count; i++) {
        log_debug("比较插件类型: %s vs %s", handlers[i]->type, ext);
        if (strcmp(handlers[i]->type, ext) == 0) {
            log_info("找到匹配的插件: %s -> %s", filename, handlers[i]->type);
            return handlers[i];
        }
    }
        // 未找到则返回 NULL
    log_debug("未找到匹配的插件: %s", filename);
    return NULL;
}
