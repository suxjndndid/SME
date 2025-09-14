#ifndef SEM_FILE_H
#define SEM_FILE_H

#include <stddef.h>
#include "sem_index.h"

// =======================
// 插件接口定义
// =======================
typedef struct FileHandler {
    const char* type;
    void*       (*open)(const char* filename);
    size_t      (*read)(void* ctx, char* buffer, size_t size);
    size_t      (*write)(void* ctx, const char* data, size_t size);
    int         (*save)(void* ctx);
    void        (*close)(void* ctx);
    size_t      (*get_size)(const char* filename); 
    int         (*rewind)(void* ctx);  
} FileHandler;

// =======================
// 文件操作函数声明（直接使用，无冗余包装）
// =======================

// 从磁盘加载文件到共享内存
int load_file_to_shm(FileEntry* entry);

// 读取文件内容从共享内存
int read_file_content(FileEntry* entry, char* buffer, size_t buffer_size);

// 写入内容到共享内存
int write_file_content(FileEntry* entry, const char* content);

// 从共享内存保存文件到磁盘
int save_shm_to_file(FileEntry* entry);

// 自动检测扩容函数
int ensure_capacity(FileEntry *entry, size_t required_size);

#endif
