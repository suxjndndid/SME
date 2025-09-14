#include "sem_index.h"
#include "sem_utils.h"
#include "sem_file.h"   // 引入 save_shm_to_file 函数
#include <stdio.h>
#include <string.h>
#include "log.h"

// ==================================================
// 初始化索引共享内存
// ==================================================
IndexTable* init_index() {
    log_info("[SEM_INDEX] 初始化索引区");
    int shmid;
    IndexTable* index;

    // 创建或获取索引区共享内存
    shmid = create_or_get_shm(SHM_INDEX_KEY, sizeof(IndexTable));

    // 映射到当前进程
    index = (IndexTable*)attach_shm(shmid, sizeof(IndexTable));

    // 如果是新建的索引，初始化 count
    index->count = 0;
    
    log_info("[SEM_INDEX] 索引区已初始化，共 %d 个文件", index->count);
    return index; // 返回索引区指针
}

// ==================================================
// 在索引区注册一个新文件
// ==================================================
FileEntry* register_file(IndexTable* index, const char* filename, key_t shm_key, key_t sem_key, size_t size) {
    log_info("[SEM_INDEX] 注册文件 %s", filename);
    if (index->count >= MAX_FILES) {
        log_error("[SEM_INDEX] 索引区已满，无法注册新文件");
        return NULL;
    }

    // 获取下一个空位
    FileEntry* entry = &index->files[index->count];
    strncpy(entry->filename, filename, sizeof(entry->filename));
    entry->shm_key = shm_key;
    entry->sem_key = sem_key;
    entry->size = size;
    entry->ref_count = 0;  
    
    index->count++; // 总数 +1
    log_info("[SEM_INDEX] 成功注册文件 %s", filename);
    return entry;
}

// ==================================================
// 在索引区删除文件，如果引用数为1就可以删除
// ==================================================
// ==================================================
// 查找文件条目
// ==================================================
FileEntry* find_file(IndexTable* index, const char* filename) {
    log_info("[SEM_INDEX] 查找文件 %s", filename);
    for (int i = 0; i < index->count; i++) {
        if (strcmp(index->files[i].filename, filename) == 0) {
            log_info("[SEM_INDEX] 成功找到文件 %s", filename);
            return &index->files[i];
        }
    }
    log_info("[SEM_INDEX] 未找到文件 %s", filename);
    return NULL; // 未找到
}

// ================================================
// ==================================================
// 引用计数 +1
// ==================================================
void acquire_file(FileEntry* entry) {
    if (entry) {
        entry->ref_count++;
        log_info("[SEM_INDEX] 文件 %s 引用计数增加到 %d", entry->filename, entry->ref_count);
    }
}

// ==================================================
// 引用计数 -1
// 如果 ref_count == 0 需要触发保存到磁盘
// ==================================================
int release_file(FileEntry* entry) {
    if (!entry) return -1;
    if (entry->ref_count > 0) {
        entry->ref_count--;
        log_info("[SEM_INDEX] 文件 %s 引用计数减少到 %d", entry->filename, entry->ref_count);
        if (entry->ref_count == 0) {
            // 使用正确的函数签名
            FileEntry temp_entry = *entry;
            save_shm_to_file(&temp_entry);
            log_info("[SEM_INDEX] 文件 %s 引用计数为0，触发保存到磁盘", entry->filename);
        }
        return entry->ref_count;
    }
    return -1;
}
