#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include "client.h"
#include "log.h"
#include "sem_utils.h"
#include "sem_ipc.h"
#include "sem_config.h"
#include "sem_index.h"  // 提供 find_file / IndexTable

// 全局索引表指针
static IndexTable *g_index_table = NULL;

// ========================
// 监听线程：检测文件更新
// ========================
static void* listen_updates(void* arg) {
    int sem_update_id = create_or_get_sem(SEM_UPDATE_KEY, 0);
    while (1) {
        // 阻塞等待信号量
        sem_wait_op(sem_update_id);
        log_info("[LISTENER] 文件有更新，刷新内容");
        printf("\n[Listener] 检测到文件更新\n> ");
        fflush(stdout);
    }
    return NULL;
}

int main(void) {
    // 日志初始化
    client_log_init("log/test_client.log");

    if (client_init() != 0) {
        fprintf(stderr, "client_init failed\n");
        return 1;
    }

    // 获取共享内存索引表
    int shm_index_id = create_or_get_shm(SHM_INDEX_KEY, sizeof(IndexTable));
    g_index_table = (IndexTable *)attach_shm(shm_index_id, sizeof(IndexTable));
    if (!g_index_table) {
        fprintf(stderr, "Failed to attach index table\n");
        return 1;
    }

    // 启动监听线程
    pthread_t tid;
    pthread_create(&tid, NULL, listen_updates, NULL);

    printf("===== SME Test Client =====\n");
    printf("命令:\n");
    printf("  list                   列出文件\n");
    printf("  open <file>            打开文件\n");
    printf("  read <file>            读取文件\n");
    printf("  edit <file>            编辑文件\n");
    printf("  close <file>           关闭文件(测试关闭)\n");
    printf("  quit                   退出\n");

    char cmd[256];
    char filename[128];
    while (1) {
        printf("> ");
        fflush(stdout);
        if (!fgets(cmd, sizeof(cmd), stdin)) break;

        if (strncmp(cmd, "list", 4) == 0) {
            FileEntry arr[32];
            int n = client_list_files(arr, 32);
            printf("文件列表(%d):\n", n);
            for (int i=0; i<n; i++)
                printf("  %s\n", arr[i].filename);

        } else if (sscanf(cmd, "open %127s", filename) == 1) {
            FileEntry *entry = client_open_file(filename);
            if (entry) printf("已打开文件: %s\n", entry->filename);
            else      printf("打开失败: %s\n", filename);

        } else if (sscanf(cmd, "read %127s", filename) == 1) {
            FileEntry *entry = find_file(g_index_table, filename);
            if (!entry) {
                printf("文件不存在或未打开: %s\n", filename);
                continue;
            }
            char buf[1024] = {0};
            if (client_read_file(entry, buf, sizeof(buf)) >= 0)
                printf("内容:\n%s\n", buf);
            else
                printf("读取失败\n");

        } else if (sscanf(cmd, "edit %127s", filename) == 1) {
            FileEntry *entry = find_file(g_index_table, filename);
            if (!entry) {
                printf("文件不存在或未打开: %s\n", filename);
                continue;
            }
            printf("输入新内容(结束请回车):\n");
            char newc[512];
            if (fgets(newc, sizeof(newc), stdin))
                client_edit_file(entry, newc);

        } else if (sscanf(cmd, "close %127s", filename) == 1) {
            FileEntry *entry = find_file(g_index_table, filename);
            if (!entry) {
                printf("文件未打开: %s\n", filename);
                continue;
            }
            if (client_close_file(entry) == 0)
                printf("已关闭文件: %s\n", filename);
            else
                printf("关闭失败: %s\n", filename);

        } else if (strncmp(cmd, "quit", 4) == 0) {
            break;
        } else {
            printf("未知命令\n");
        }
    }

    // 清理
    if (g_index_table) detach_shm(g_index_table, sizeof(IndexTable));
    client_close();
    log_close();
    return 0;
}
