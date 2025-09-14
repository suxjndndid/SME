#ifndef SEM_IPC_H
#define SEM_IPC_H

#include <sys/types.h>
#include <sys/sem.h>

// =======================
// 信号量操作函数声明
// =======================

// 创建或获取一个信号量
// key: 信号量键值 (和共享内存配合使用)
// init_value: 初始化值 (仅在新建时使用)
// 返回值: 信号量 ID
int create_or_get_sem(key_t key, int init_value);

// P 操作 (等待 / 上锁)
// semid: 信号量 ID
// 返回值: 0 成功, -1 失败
int sem_wait_op(int semid);

// V 操作 (释放 / 解锁)
// semid: 信号量 ID
// 返回值: 0 成功, -1 失败
int sem_post_op(int semid);

// 删除信号量
// semid: 信号量 ID
// 返回值: 0 成功, -1 失败
int remove_sem(int semid);

#endif
