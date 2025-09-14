// src/sem_file.c
#include "sem_file.h"
#include "sem_utils.h"
#include "sem_ipc.h"
#include "plugin_loader.h"   // 提供 get_handler_by_ext()
#include "log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/shm.h>

// --------------------------------------------------------------
// 工具：获得文件扩展名（不含点），返回 NULL 表示无扩展名
// --------------------------------------------------------------
static const char* get_extension(const char* filename) {
    if (!filename) return NULL;
    const char *dot = strrchr(filename, '.');
    if (!dot || dot == filename) return NULL;
    return dot + 1;
}

// --------------------------------------------------------------
// 查找插件
// --------------------------------------------------------------
static const FileHandler* find_plugin_for(const char *filename) {
    const FileHandler* handler = get_handler_by_ext(filename);
    if (!handler) {
        log_debug("未找到插件: %s", filename);
        return NULL;
    }
    return handler;
}

// --------------------------------------------------------------
// 从磁盘（或插件）加载文件到共享内存
// --------------------------------------------------------------
int load_file_to_shm(FileEntry* entry) {
    if (!entry || entry->filename[0] == '\0') {
        log_error("加载文件失败: 文件条目或文件名为空");
        return -1;
    }

    log_info("开始加载文件到共享内存: %s", entry->filename);
    log_debug("文件信息 - shm_key: %d, 当前大小: %zu", entry->shm_key, entry->size);

    const FileHandler *plugin = find_plugin_for(entry->filename);
    if (plugin && plugin->open && plugin->read && plugin->close) {
        log_info("使用插件加载文件: %s (类型: %s)", entry->filename, plugin->type);

        // 打开插件上下文
        void *ctx = plugin->open(entry->filename);
        if (!ctx) {
            log_error("插件打开文件失败: %s", entry->filename);
            return -1;
        }
        log_debug("插件上下文创建成功");

        // 计算获取文件大小分配2倍内存
        entry->size  = plugin->get_size(entry->filename) * INITIAL_MULTIPLIER;

        if (entry->size < MIN_SHM_SIZE) entry->size = MIN_SHM_SIZE;
        
        int shmid = create_or_get_shm(entry->shm_key, entry->size);
        if (shmid == -1) {
            log_error("[SEM_FILE] create_or_get_shm 失败");
            plugin->close(ctx);
            return -1;
        }

        char *shmaddr = (char*)attach_shm(shmid, entry->size);
        if (!shmaddr) {
            log_error("[SEM_FILE] attach_shm 失败");
            plugin->close(ctx);
            return -1;
        }

        size_t used = 0;
        char buf[4096];
        size_t n;

        //读取之前指针确保在头位置
        plugin->rewind(ctx);

        while ((n = plugin->read(ctx, buf, sizeof(buf))) > 0) {
            if (used + n + 1 > entry->size) {
                detach_shm(shmaddr, entry->size);
                if (ensure_capacity(entry, used + n + 1) != 0) {
                    log_error("[SEM_FILE] ensure_capacity 失败");
                    plugin->close(ctx);
                    return -1;
                }
                shmid = create_or_get_shm(entry->shm_key, entry->size);
                shmaddr = (char*)attach_shm(shmid, entry->size);
                if (!shmaddr) {
                    log_error("[SEM_FILE] attach_shm 失败(扩容后)");
                    plugin->close(ctx);
                    return -1;
                }
            }
            memcpy(shmaddr + used, buf, n);
            used += n;
        }

        // 以 '\0' 结尾
        shmaddr[(used < entry->size) ? used : entry->size - 1] = '\0';

        detach_shm(shmaddr, entry->size);
        plugin->close(ctx);

        log_info("[SEM_FILE] 插件加载完成: %s (%zu 字节)", entry->filename, used);
        return 0;
    }

    log_debug("[SEM_FILE] 使用默认I/O加载文件: %s", entry->filename);
    // ------------------------
    // 默认文件 I/O
    // ------------------------
    FILE *fp = fopen(entry->filename, "r");
    if (!fp) {
        log_error("[SEM_FILE] fopen 失败: %s", strerror(errno));
        return -1;
    }

    fseek(fp, 0, SEEK_END);
    size_t filesize = (size_t)ftell(fp);
    rewind(fp);
    log_debug("[SEM_FILE] 文件大小: %zu 字节", filesize);

    size_t want = filesize ? filesize * INITIAL_MULTIPLIER : MIN_SHM_SIZE;
    if (entry->size < want) entry->size = want;

    int shmid = create_or_get_shm(entry->shm_key, entry->size);
    if (shmid == -1) {
        fclose(fp);
        log_error("[SEM_FILE] create_or_get_shm 失败");
        return -1;
    }

    char *shmaddr = (char*)attach_shm(shmid, entry->size);
    if (!shmaddr) {
        fclose(fp);
        log_error("[SEM_FILE] attach_shm 失败");
        return -1;
    }

    size_t read_bytes = fread(shmaddr, 1, filesize, fp);
    shmaddr[(read_bytes < entry->size) ? read_bytes : entry->size - 1] = '\0';

    fclose(fp);
    detach_shm(shmaddr, entry->size);

    log_info("[SEM_FILE] 默认I/O 加载完成: %s (%zu 字节)", entry->filename, read_bytes);
    return 0;
}

// --------------------------------------------------------------
// 将共享内存数据保存到磁盘（插件优先）
// --------------------------------------------------------------
int save_shm_to_file(FileEntry* entry) {
    if (!entry || entry->filename[0] == '\0') {
        log_error("[SEM_FILE] save_shm_to_file: entry or filename empty");
        return -1;
    }

    log_info("[SEM_FILE] 保存共享内存到文件: %s", entry->filename);

    int shmid = create_or_get_shm(entry->shm_key, entry->size); 
    if (shmid == -1) {
        log_error("[SEM_FILE] create_or_get_shm 失败");
        return -1;
    }
    char *shmaddr = (char*)attach_shm(shmid, entry->size);
    if (!shmaddr) {
        log_error("[SEM_FILE] attach_shm 失败");
        return -1;
    }

    const FileHandler *plugin = find_plugin_for(entry->filename);
    if (plugin && plugin->open && plugin->write && plugin->save && plugin->close) {
        log_info("[SEM_FILE] 使用插件写回: %s", plugin->type);

        void *ctx = plugin->open(entry->filename);
        if (!ctx) {
            log_error("[SEM_FILE] 插件 open 失败(写回)");
            detach_shm(shmaddr, entry->size);
            return -1;
        }
        log_debug("找到对应插件");

        size_t total = strlen(shmaddr);
        const char *p = shmaddr;
        while (total > 0) {
            size_t chunk = (total > 4096) ? 4096 : total;
            size_t wrote = plugin->write(ctx, p, chunk);
            log_debug("写入 %d 字节", wrote);
            if (wrote == 0) {
                log_error("[SEM_FILE] 插件 write 失败");
                plugin->close(ctx);
                detach_shm(shmaddr, entry->size);
                return -1;
            }
            p += wrote;
            total -= wrote;
        }

        int ret = plugin->save(ctx);
        plugin->close(ctx);
        detach_shm(shmaddr, entry->size);

        if (ret != 0) {
            log_error("[SEM_FILE] 插件 save 失败");
            return -1;
        }
        log_info("[SEM_FILE] 插件写回完成: %s", entry->filename);
        return 0;
    }

    // 默认写入
    FILE *fp = fopen(entry->filename, "w");
    if (!fp) {
        log_error("[SEM_FILE] fopen 失败: %s", strerror(errno));
        detach_shm(shmaddr, entry->size);
        return -1;
    }

    size_t len = strlen(shmaddr);
    fwrite(shmaddr, 1, len, fp);
    fclose(fp);
    detach_shm(shmaddr, entry->size);

    log_info("[SEM_FILE] 默认I/O 保存完成: %s (%zu 字节)", entry->filename, len);
    return 0;
}

// --------------------------------------------------------------
// 读取文件内容从共享内存
// --------------------------------------------------------------
int read_file_content(FileEntry* entry, char* buffer, size_t buffer_size) {
    if (!entry || !buffer || buffer_size == 0) {
        log_error("[SEM_FILE] read_file_content: invalid parameters");
        return -1;
    }

    int shmid = create_or_get_shm(entry->shm_key, entry->size);
    if (shmid == -1) {
        log_error("[SEM_FILE] create_or_get_shm 失败");
        return -1;
    }

    char *shmaddr = (char*)attach_shm(shmid, entry->size);
    if (!shmaddr) {
        log_error("[SEM_FILE] attach_shm 失败");
        return -1;
    }

    size_t len = strlen(shmaddr);
    size_t copy_len = (len < buffer_size - 1) ? len : buffer_size - 1;
    
    strncpy(buffer, shmaddr, copy_len);
    buffer[copy_len] = '\0';
    
    detach_shm(shmaddr, entry->size);
    
    log_info("[SEM_FILE] 成功读取文件内容: %s (%zu 字节)", entry->filename, copy_len);
    return copy_len;
}

// --------------------------------------------------------------
// 写入内容到共享内存
// --------------------------------------------------------------
int write_file_content(FileEntry* entry, const char* content) {
    if (!entry || !content) {
        log_error("[SEM_FILE] write_file_content: invalid parameters");
        return -1;
    }

    size_t content_len = strlen(content) + 1;
    
    // 自动扩容
    if (ensure_capacity(entry, content_len) < 0) {
        log_error("[SEM_FILE] 自动扩容失败: %s", entry->filename);
        return -1;
    }

    int shmid = create_or_get_shm(entry->shm_key, entry->size);
    if (shmid == -1) {
        log_error("[SEM_FILE] create_or_get_shm 失败");
        return -1;
    }

    char *shmaddr = (char*)attach_shm(shmid, entry->size);
    if (!shmaddr) {
        log_error("[SEM_FILE] attach_shm 失败");
        return -1;
    }

    strncpy(shmaddr, content, entry->size - 1);
    shmaddr[entry->size - 1] = '\0';
    
    detach_shm(shmaddr, entry->size);
    
    log_info("[SEM_FILE] 成功写入文件内容: %s (%zu 字节)", entry->filename, content_len - 1);
    return 0;
}

// --------------------------------------------------------------
// 关闭文件
// --------------------------------------------------------------
int close_file(FileEntry* entry) { 
    log_info("关闭文件运行");
    const FileHandler *plugin = find_plugin_for(entry->filename);
    
}


int ensure_capacity(FileEntry *entry, size_t required_size) {
    if (!entry) return -1;
    if (required_size <= entry->size) return 0;

    log_info("[SEM_FILE] 文件 %s 触发扩容: 当前 %zu, 需求 %zu",
             entry->filename, entry->size, required_size);

    size_t new_size = (size_t)(entry->size * EXPAND_RATIO);
    if (new_size < required_size * INITIAL_MULTIPLIER)
        new_size = (size_t)(required_size * INITIAL_MULTIPLIER);
    if (new_size == 0) new_size = INITIAL_MULTIPLIER * 4096;

    int old_shm_id = create_or_get_shm(entry->shm_key, entry->size);
    char *old_data = (char *)attach_shm(old_shm_id, entry->size);
    if (!old_data) {
        log_error("[SEM_FILE] attach old shared memory failed");
        return -1;
    }

    char *buffer = (char *)malloc(entry->size+10);
    if (!buffer) {
        detach_shm(old_data, entry->size);
        log_error("[SEM_FILE] malloc failed for expansion buffer");
        return -1;
    }
    memcpy(buffer, old_data, entry->size);

    detach_shm(old_data, entry->size);
    remove_shm(old_shm_id);

    int new_shm_id = shmget(entry->shm_key, new_size, IPC_CREAT | 0666);
    if (new_shm_id == -1) {
        free(buffer);
        log_error("[SEM_FILE] shmget 扩容失败: %s", strerror(errno));
        return -1;
    }

    char *new_data = (char *)attach_shm(new_shm_id, new_size);
    if (!new_data) {
        free(buffer);
        log_error("[SEM_FILE] attach new shared memory failed");
        return -1;
    }

    memcpy(new_data, buffer, entry->size);
    free(buffer);

    entry->size = new_size;

    detach_shm(new_data, new_size);

    log_info("[SEM_FILE] 扩容完成: 文件 %s 新大小 %zu", entry->filename, new_size);
    return 0;
}
