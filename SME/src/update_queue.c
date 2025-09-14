// update_queue.c
#include "update_queue.h"
#include <string.h>
#include <sys/time.h>

update_queue_t g_update_queue;

// 获取当前时间戳
static double get_current_timestamp() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec / 1000000.0;
}

void update_queue_init() {
    g_update_queue.head = g_update_queue.tail = 0;
    pthread_mutex_init(&g_update_queue.mtx, NULL);
    pthread_cond_init(&g_update_queue.cond, NULL);
}

void update_queue_push(const char *filename, const char *editor_id) {
    pthread_mutex_lock(&g_update_queue.mtx);
    int next = (g_update_queue.tail + 1) % MAX_EVENTS;
    if (next != g_update_queue.head) { // 队列不满
        // 填充事件信息
        strncpy(g_update_queue.events[g_update_queue.tail].filename, filename, MAX_NAME_LEN-1);
        g_update_queue.events[g_update_queue.tail].filename[MAX_NAME_LEN-1] = '\0';
        
        if (editor_id) {
            strncpy(g_update_queue.events[g_update_queue.tail].editor_id, editor_id, MAX_EDITOR_ID_LEN-1);
            g_update_queue.events[g_update_queue.tail].editor_id[MAX_EDITOR_ID_LEN-1] = '\0';
        } else {
            g_update_queue.events[g_update_queue.tail].editor_id[0] = '\0'; // 空字符串
        }
        
        g_update_queue.events[g_update_queue.tail].timestamp = get_current_timestamp();
        
        g_update_queue.tail = next;
        pthread_cond_signal(&g_update_queue.cond);
    }
    pthread_mutex_unlock(&g_update_queue.mtx);
}

int update_queue_pop(update_event_t *out) {
    pthread_mutex_lock(&g_update_queue.mtx);
    while (g_update_queue.head == g_update_queue.tail) {
        pthread_cond_wait(&g_update_queue.cond, &g_update_queue.mtx);
    }
    
    // 复制事件信息
    *out = g_update_queue.events[g_update_queue.head];
    g_update_queue.head = (g_update_queue.head + 1) % MAX_EVENTS;
    
    pthread_mutex_unlock(&g_update_queue.mtx);
    return 1;
}
