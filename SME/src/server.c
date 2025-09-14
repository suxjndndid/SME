/**
 * server.c
 *
 * 初始化索引共享内存和信号量
 * 当最后一个文件引用数为 0 时保存到磁盘
 */

#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include "sem_utils.h"
#include "sem_ipc.h"
#include "sem_index.h"
#include "sem_file.h"
#include "sem_config.h"
#include "log.h"

static int shm_index_id = -1;
static IndexTable *index_table = NULL;
static int sem_mutex_id = -1;
static int sem_update_id = -1;

// 捕获 Ctrl+C
void handle_sigint(int sig) {
    printf("\n[SERVER] 捕获 Ctrl+C，正在退出...\n");
    if (index_table) {
        for (int i = 0; i < index_table->count; i++) {
            FileEntry *entry = &index_table->files[i];
            int shm_id = create_or_get_shm(entry->shm_key, entry->size);
            char *data = (char *)attach_shm(shm_id, entry->size);
            if (data) {
                save_shm_to_file(entry);
                detach_shm(data, entry->size);
            }
            printf("[SERVER] 文件 %s 已保存\n", entry->filename);
        }
    }

    if (index_table) detach_shm(index_table, sizeof(IndexTable));
    if (shm_index_id != -1) remove_shm(shm_index_id);
    if (sem_mutex_id != -1) remove_sem(sem_mutex_id);
    if (sem_update_id != -1) remove_sem(sem_update_id);

    exit(0);
}

int main() {
    log_init("log/server.log");

    printf("[SERVER] 启动服务端...\n");

    signal(SIGINT, handle_sigint);

    shm_index_id = create_or_get_shm(SHM_INDEX_KEY, sizeof(IndexTable));
    index_table = (IndexTable *)attach_shm(shm_index_id, sizeof(IndexTable));

    // 初始化索引
    if (index_table->count == 0) index_table->count = 0;

    sem_mutex_id = create_or_get_sem(SEM_MUTEX_KEY, 1);
    sem_update_id = create_or_get_sem(SEM_UPDATE_KEY, 0);

    printf("[SERVER] 初始化完成，等待客户端连接...\n");

    while (1) pause();

    return 0;
}
