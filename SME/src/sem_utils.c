#include "sem_utils.h"
#include "sem_config.h"
#include <sys/ipc.h>
#include <sys/shm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "log.h"
// ==================================================
// 创建或获取共享内存
// ==================================================
int create_or_get_shm(key_t key, size_t size) {
    log_info("[SEM_UTILS]创建或获取共享内存: key=%d, size=%zu", key, size);
    int shmid;

    // 尝试创建共享内存
    // IPC_CREAT: 如果不存在就创建
    // 0666: 权限可读写
    shmid = shmget(key, size, IPC_CREAT | 0666);
    if (shmid < 0) {
        log_error("[SEM_UTILS]创建失败: %s", strerror(errno));
        exit(1);                  // 出错直接退出
    }
    log_info("[SEM_UTILS]创建/获取共享内存成功: shmid=%d", shmid);
    return shmid;                 // 返回共享内存 ID
}


int create_or_get_shm_safe(key_t key, size_t size) {
    log_info("[SEM_UTILS]创建或获取共享内存: key=%d, size=%zu", key, size);
    int shmid;
    struct shmid_ds buf;

    // 尝试获取已存在的共享内存
    shmid = shmget(key, 0, 0666);
    if (shmid >= 0) {
        // 获取共享内存信息
        if (shmctl(shmid, IPC_STAT, &buf) == -1) {
            log_error("[SEM_UTILS]获取共享内存信息失败: %s", strerror(errno));
            exit(1);
        }

        if (buf.shm_segsz < size) {
            // 旧共享内存太小，需要删除
            if (shmctl(shmid, IPC_RMID, NULL) == -1) {
                log_error("[SEM_UTILS]删除旧共享内存失败: %s", strerror(errno));
                exit(1);
            }
            shmid = -1; // 标记需要重新创建
        }
    }

    if (shmid < 0) {
        // 创建新的共享内存
        shmid = shmget(key, size, IPC_CREAT | 0666);
        if (shmid < 0) {
            log_error("[SEM_UTILS]创建失败: %s", strerror(errno));
            exit(1);
        }
    }

    return shmid;
}

// ==================================================
// 将共享内存映射到当前进程
// ==================================================
void* attach_shm(int shmid, size_t size) {
    log_info("[SEM_UTILS]将共享内存映射到当前进程: shmid=%d, size=%zu", shmid, size);
    // shmat: 将共享内存映射到进程虚拟地址空间
    void* shm_addr = shmat(shmid, NULL, 0);
    if (shm_addr == (void*)-1) {
        log_error("[SEM_UTILS]映射失败: %s", strerror(errno));    // 映射失败
        exit(1);
    }
    log_info("[SEM_UTILS]映射成功: shm_addr=%p", shm_addr);
    return shm_addr;               // 返回映射后的指针
}

// ==================================================
// 解除共享内存映射
// ==================================================
int detach_shm(void* shm_addr, size_t size) {
    log_info("[SEM_UTILS]解除共享内存映射: shm_addr=%p, size=%zu", shm_addr, size);
    // shmdt: 解除共享内存映射
    if (shmdt(shm_addr) == -1) {
        log_error("[SEM_UTILS]解除映射失败: %s", strerror(errno));
        return -1;
    }
    log_info("[SEM_UTILS]解除映射成功");
    return 0;
}

// ==================================================
// 删除共享内存
// ==================================================
int remove_shm(int shmid) {
    log_info("[SEM_UTILS]删除共享内存: shmid=%d", shmid);
    // shmctl: 删除共享内存
    if (shmctl(shmid, IPC_RMID, NULL) == -1) {
        log_error("[SEM_UTILS]删除共享内存失败: %s", strerror(errno));
        return -1;
    }
    log_info("[SEM_UTILS]删除共享内存成功");
    return 0;
}   