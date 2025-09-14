#ifndef SEM_UTILS_H
#define SEM_UTILS_H

#include <stddef.h>
#include <sys/types.h>

// =======================
// 共享内存操作工具函数声明
// =======================

// 创建或获取指定 key 的共享内存
// size: 初始大小，如果已存在则返回已有内存
// 返回值：共享内存 ID (shmid)
int  create_or_get_shm(key_t key, size_t size);

// 将共享内存映射到进程地址空间
// shmid: 共享内存 ID
// size: 映射大小
// 返回值：映射后的内存指针
void* attach_shm(int shmid, size_t size);

// 解除共享内存映射
// shm_addr: 内存指针
// size: 映射大小
// 返回值：0 成功，-1 失败
int  detach_shm(void* shm_addr, size_t size);

// 删除共享内存
// shmid: 共享内存 ID
// 返回值：0 成功，-1 失败
int  remove_shm(int shmid);

#endif
