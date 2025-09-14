#ifndef CLIENT_H
#define CLIENT_H

#include "sem_index.h"   // 需要 FileEntry 类型

#ifdef __cplusplus
extern "C" {
#endif

// =======================
// 日志初始化
// =======================
/* 
 * 必须在 client_init() 之前调用。
 * 传入当前进程专用的日志文件名，例如 "gui_A.log"
 * 每个进程只会初始化一次，多次调用无效。
 */
void client_log_init(const char *filename);

// =======================
// 客户端生命周期
// =======================
int  client_init(char *plugin_path);              // 初始化共享内存、信号量、插件
void client_close(void);             // 释放资源

// =======================
// 文件列表 (Index 页面)
// =======================
// 将共享内存中的文件索引拷贝到 out_array，返回实际数量
int client_list_files(FileEntry *out_array, int max_count);

// =======================
// 文件编辑接口 (Editor)
// =======================
FileEntry* client_open_file(const char *filename);
int        client_edit_file(FileEntry *entry, const char *new_content, const char *editor_id);
int        client_read_file(FileEntry *entry, char *buf, size_t sz);
int        client_close_file(FileEntry *entry);

// =======================
// 获取插件类型
// =======================
char* client_get_plugin_type(const char *filename);

// =======================
// 回调端
// =======================
typedef void (*update_callback_t)(const char *filename, const char *editor_id);

// 注册回调函数
void client_register_update_callback(update_callback_t cb);

// 启动监听线程
void client_start_listener();

// 通知文件更新（内部使用）
void notify_file_updated(const char *filename);
void notify_file_updated_with_editor(const char *filename, const char *editor_id);

#ifdef __cplusplus
}
#endif

#endif /* CLIENT_H */
