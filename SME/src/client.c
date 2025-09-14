/**
 * client.c
 * 单 GUI 进程同时管理文件列表(Index)与编辑器(Editor)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "sem_utils.h"
#include "sem_ipc.h"
#include "sem_index.h"
#include "sem_file.h"
#include "sem_config.h"
#include "plugin_loader.h"
#include "log.h"
#include "client.h"
#include "update_queue.h"


// #define SEM_UPDATE_KEY 0xABCD  // 修改为新的信号量 key - 已删除，使用 sem_config.h 中的定义

typedef struct {
    int shm_index_id;
    IndexTable *index_table;
    int sem_mutex_id;
    int sem_update_id;
} ClientCtx;

static int log_inited = 0;
static ClientCtx g_ctx = {0};

// 全局回调指针
static update_callback_t g_callback = NULL;

// ---------------------------
// 日志初始化
// ---------------------------
void client_log_init(const char *filename) {
    if (log_inited) return;          // 已经初始化过，直接返回
    log_init(filename);              // 使用你已有的 log_init
    log_inited = 1;
}



int client_init(char *base_path) {
    log_info("客户端开始初始化");
    char plugin_path[512];
    snprintf(plugin_path, sizeof(plugin_path), "%s/plugins", base_path);
    log_debug("插件目录: %s", plugin_path);
    log_debug("正在加载插件系统...");
    if (load_plugins(plugin_path) < 0) {
        log_error("插件加载失败");
        return -1;
    }
    log_debug("插件系统加载完成");

    log_debug("正在初始化共享内存和信号量...");
    g_ctx.shm_index_id = create_or_get_shm(SHM_INDEX_KEY, sizeof(IndexTable));
    g_ctx.index_table  = (IndexTable *)attach_shm(g_ctx.shm_index_id, sizeof(IndexTable));
    g_ctx.sem_mutex_id = create_or_get_sem(SEM_MUTEX_KEY, 1);
    g_ctx.sem_update_id= create_or_get_sem(SEM_UPDATE_KEY, 0);
    
    if (!g_ctx.index_table) {
        log_error("索引表初始化失败");
        return -1;
    }
    
    log_info("客户端初始化完成，索引表地址: %p", g_ctx.index_table);
    log_debug("互斥信号量ID: %d, 更新信号量ID: %d", g_ctx.sem_mutex_id, g_ctx.sem_update_id);
    return 0;
}


int client_list_files(FileEntry *out_array, int max_count) {
    log_debug("请求获取文件列表，最大数量: %d", max_count);
    
    sem_wait_op(g_ctx.sem_mutex_id);
    int n = g_ctx.index_table->count;
    log_debug("当前索引表中有 %d 个文件", n);
    
    if (n > max_count) n = max_count;
    memcpy(out_array, g_ctx.index_table->files, n * sizeof(FileEntry));
    sem_post_op(g_ctx.sem_mutex_id);
    
    log_info("返回文件列表，实际数量: %d", n);
    return n;  // 返回实际文件数量
}

/* 打开文件（编辑器用） */
FileEntry* client_open_file(const char *filename) {
    log_info("请求打开文件: %s", filename);
    
    sem_wait_op(g_ctx.sem_mutex_id);
    FileEntry *entry = find_file(g_ctx.index_table, filename);
    
    if (!entry) {
        log_debug("文件不存在于索引中，正在创建新条目");
        key_t shm_key = ftok(filename,'F');
        key_t sem_key = ftok(filename,'S');
        log_debug("生成的keys - shm_key: %d, sem_key: %d", shm_key, sem_key);
        entry = register_file(g_ctx.index_table, filename, shm_key, sem_key, MIN_SHM_SIZE);
    } else {
        log_debug("文件已存在于索引中");
    }
    
    if (entry && load_file_to_shm(entry) == 0) {
        acquire_file(entry);
        sem_post_op(g_ctx.sem_update_id);
        log_info("文件打开成功: %s", filename);
    } else {
        entry = NULL;
        log_error("文件打开失败: %s", filename);
    }
    
    sem_post_op(g_ctx.sem_mutex_id);
    return entry;
}

int client_edit_file(FileEntry *entry, const char *new_content, const char *editor_id) {
    if (!entry) {
        log_error("编辑文件失败: 文件条目为空");
        return -1;
    }
    
    log_info("编辑文件: %s, 内容长度: %zu, 编辑器ID: %s", 
             entry->filename, strlen(new_content), editor_id ? editor_id : "NULL");
    log_debug("新内容预览: %.50s%s", new_content, strlen(new_content) > 50 ? "..." : "");
    
    sem_wait_op(g_ctx.sem_mutex_id);
    int r = write_file_content(entry, new_content);
    if (r == 0) {
        log_debug("文件内容写入成功，通知监听者");
        // 通知文件更新：入队 + 发送信号量，传递编辑器ID
        notify_file_updated_with_editor(entry->filename, editor_id);
    } else {
        log_error("文件内容写入失败");
    }
    sem_post_op(g_ctx.sem_mutex_id);
    return r;
}

int client_read_file(FileEntry *entry, char *buf, size_t sz) {
    if (!entry) {
        log_error("读取文件失败: 文件条目为空");
        return -1;
    }
    
    log_debug("读取文件: %s, 缓冲区大小: %zu", entry->filename, sz);
    
    sem_wait_op(g_ctx.sem_mutex_id);
    int r = read_file_content(entry, buf, sz);
    sem_post_op(g_ctx.sem_mutex_id);
    
    if (r >= 0) {
        log_info("文件读取成功: %s, 读取字节数: %d", entry->filename, r);
    } else {
        log_error("文件读取失败: %s", entry->filename);
    }
    
    return r;
}

int client_close_file(FileEntry *entry) {
    if (!entry) {
        log_error("关闭文件失败: 文件条目为空");
        return -1;
    }
    
    log_info("关闭文件: %s", entry->filename);
    
    sem_wait_op(g_ctx.sem_mutex_id);
    int ref = release_file(entry);
    log_debug("文件引用计数降低至: %d", ref);
    
    if (ref == 0) {
        log_info("文件引用计数为0，触发保存到磁盘");
        save_shm_to_file(entry);

    }
    
    sem_post_op(g_ctx.sem_mutex_id);
    return 0;
}
void client_close(void) {
    log_info("客户端正在关闭...");
    
    if (g_ctx.index_table) {
        log_debug("正在分离索引表共享内存");
        detach_shm(g_ctx.index_table, sizeof(IndexTable));
        g_ctx.index_table = NULL;
    }
    
    log_info("客户端关闭完成");
}


// ---------------------------
// 获取插件类型
// ---------------------------
char* client_get_plugin_type(const char *filename) {
    FileHandler *handler = get_handler_by_ext(filename);
    if (handler) return handler->type;
    return NULL;
}




// ==================================================
// 通知更新：任何需要触发更新的地方调用
// ==================================================
void notify_file_updated(const char *filename) {
    log_debug("客户端收到更新通知：%s,入队操作", filename);
    // 1. 入队（暂时不传编辑器ID，因为这里没有这个信息）
    update_queue_push(filename, NULL);
    // 2. 信号量 +1 让监听线程被唤醒
    int sem_update_id = create_or_get_sem(SEM_UPDATE_KEY, 0);
    sem_post_op(sem_update_id);
}

// 带编辑器ID的通知函数
void notify_file_updated_with_editor(const char *filename, const char *editor_id) {
    log_debug("客户端收到更新通知：%s, 编辑器ID: %s", filename, editor_id ? editor_id : "NULL");
    // 1. 入队，传递编辑器ID
    update_queue_push(filename, editor_id);
    // 2. 信号量 +1 让监听线程被唤醒
    int sem_update_id = create_or_get_sem(SEM_UPDATE_KEY, 0);
    sem_post_op(sem_update_id);
}

// ==================================================
// 注册回调（Python 端用 ctypes 调用）
// ==================================================
void client_register_update_callback(update_callback_t cb) {
    g_callback = cb;
}

// ==================================================
// 监听线程：从队列中取文件名并触发回调
// ==================================================
static void* listen_updates(void* arg) {
    int sem_update_id = create_or_get_sem(SEM_UPDATE_KEY, 0);
    update_event_t event;

    while(1) {
        // 等待信号量
        sem_wait_op(sem_update_id);
        if (!g_callback) continue;

        // 从队列取事件信息
        if (update_queue_pop(&event)) {
            g_callback(event.filename, event.editor_id);  // 调用 Python 注册的回调，传递编辑器ID
        }

        log_info("检测到文件更新，更新文件名字： %s",event.filename);
        printf("检测到文件更新，更新文件名字： %s",event.filename);
        fflush(stdout);
    }
    return NULL;
}

// ==================================================
// 启动监听线程
// ==================================================
void client_start_listener(void) {
    log_info("监听线程初始化");
    // ⚠️ 只初始化一次队列
    update_queue_init();

    pthread_t tid;
    pthread_create(&tid, NULL, listen_updates, NULL);
    pthread_detach(tid);
}