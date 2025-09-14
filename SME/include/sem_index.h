#ifndef SEM_INDEX_H
#define SEM_INDEX_H

#include <stddef.h>
#include <sys/types.h>
#include "sem_config.h"

// =======================
// 文件信息结构体
// =======================
typedef struct {
    char   filename[256];    // 文件名
    key_t  shm_key;          // 该文件对应的数据区共享内存 key
    key_t  sem_key;          // 该文件对应的信号量 key
    size_t size;             // 当前共享内存大小
    int    ref_count;        // 当前使用该文件的进程数
} FileEntry;

// =======================
// 索引区结构体
// =======================
typedef struct {
    FileEntry files[MAX_FILES];  // 文件信息数组
    int       count;             // 当前打开文件数
} IndexTable;

// ==================================================
// 索引区操作函数声明
// ==================================================

// 初始化索引共享内存 (如果不存在则新建)
// 返回值: 索引区指针
IndexTable* init_index();

// 在索引区注册一个新文件
// filename: 文件名
// shm_key/sem_key: 对应的键值
// size: 初始大小
// 返回值: 成功返回文件条目的指针，失败返回 NULL
FileEntry* register_file(IndexTable* index, const char* filename, key_t shm_key, key_t sem_key, size_t size);

// 根据文件名查找文件条目
FileEntry* find_file(IndexTable* index, const char* filename);

// 引用计数 +1
void acquire_file(FileEntry* entry);

// 引用计数 -1
// 如果 ref_count == 0 需要触发保存到磁盘
int release_file(FileEntry* entry);

#endif
