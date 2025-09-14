#include "sem_ipc.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/sem.h>
#include "log.h"

// =======================
// 定义联合体 semun (Linux 要手动声明)
// =======================
union semun {
    int                 val;     // 初始化值
    struct semid_ds    *buf;     // 缓冲区
    unsigned short     *array;   // 数组
};

// ==================================================
// 创建或获取信号量
// ==================================================
int create_or_get_sem(key_t key, int init_value) {
    log_info("[SEM_IPC] 创建或获取信号量, key: %d, init_value: %d", key, init_value);
    int semid;
    union semun arg;

    // IPC_CREAT: 不存在则新建
    semid = semget(key, 1, IPC_CREAT | 0666);
    if (semid == -1) {
        log_error("[SEM_IPC] semget failed, errno: %d", errno);
        exit(1);
    }

    // 给信号量初始化 (只在新建时有效)
    arg.val = init_value;
    if (semctl(semid, 0, SETVAL, arg) == -1) {
        log_error("[SEM_IPC] semctl SETVAL failed, errno: %d", errno);
        exit(1);
    }
    log_info("[SEM_IPC] 信号量创建或获取成功, semid: %d", semid);
    return semid; // 返回信号量 ID
}

// ==================================================
// P 操作 (等待 / 上锁)
// ==================================================
int sem_wait_op(int semid) {
    log_info("[SEM_IPC]%d P 操作 (等待 / 上锁)", semid);
    struct sembuf op;

    // sem_op = -1 表示请求资源，如果不可用则阻塞等待
    op.sem_num = 0;
    op.sem_op = -1;
    op.sem_flg = 0;

    if (semop(semid, &op, 1) == -1) {
        log_error("[SEM_IPC] semop P (wait) failed, errno: %d", errno);
        return -1;
    }
    log_info("[SEM_IPC]%d P 操作成功", semid);
    return 0;
}

// ==================================================
// V 操作 (释放 / 解锁)
// ==================================================
int sem_post_op(int semid) {
    log_info("[SEM_IPC]%d V 操作 (释放 / 解锁)", semid);
    struct sembuf op;

    // sem_op = +1 表示释放资源
    op.sem_num = 0;
    op.sem_op = 1;
    op.sem_flg = 0;

    if (semop(semid, &op, 1) == -1) {
        log_error("[SEM_IPC] semop V (post) failed, errno: %d", errno);
        return -1;
    }
    log_info("[SEM_IPC]%d V 操作成功", semid);
    return 0;
}

// ==================================================
// 删除信号量
// ==================================================
int remove_sem(int semid) {
    log_info("[SEM_IPC] 删除信号量, semid: %d", semid);
    if (semctl(semid, 0, IPC_RMID) == -1) {
        log_error("[SEM_IPC] semctl IPC_RMID failed, errno: %d", errno);
        return -1;
    }
    log_info("[SEM_IPC] 信号量删除成功");
    return 0;
}
