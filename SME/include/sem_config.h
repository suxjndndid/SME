#ifndef SEM_CONFIG_H
#define SEM_CONFIG_H

#include <stddef.h>
#include <sys/ipc.h>

// =======================
// 全局配置参数
// =======================

// 索引共享内存固定 key（保存文件索引表）
#define SHM_INDEX_KEY     0xBEEF     

// 文件数据区共享内存起始 key（每个文件不同 = BASE + 文件编号）
#define SHM_FILE_KEY_BASE 0x2000  

// 信号量 key
#define SEM_MUTEX_KEY     0x3000     // 互斥锁（保护共享内存）
#define SEM_UPDATE_KEY    0x3001     // 更新通知（文件修改时通知）

// 支持的最大文件数（索引区大小）
#define MAX_FILES         64             

// 用于调试或者信号量命名的索引共享内存名称
#define INDEX_NAME        "/sem_index"  

// =======================
// 扩容策略参数
// =======================

// 文件数据区初始分配大小 = 文件大小 * INITIAL_MULTIPLIER
#define INITIAL_MULTIPLIER 2

// 当使用率 >= EXPAND_THRESHOLD 时触发扩容
#define EXPAND_THRESHOLD   0.8

// 扩容比例（旧大小 + old*EXPAND_RATIO）
#define EXPAND_RATIO       2

// 默认文件数据区最小大小（1KB）
#define MIN_SHM_SIZE       1024

// 日志路径
#define LOG_PATH           "log/log.txt"

#endif // SEM_CONFIG_H
