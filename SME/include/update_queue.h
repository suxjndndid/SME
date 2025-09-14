// update_queue.h
#ifndef UPDATE_QUEUE_H
#define UPDATE_QUEUE_H
#include <pthread.h>

#define MAX_EVENTS 128
#define MAX_NAME_LEN 256
#define MAX_EDITOR_ID_LEN 64

// 更新事件结构体，包含编辑器ID信息
typedef struct {
    char filename[MAX_NAME_LEN];
    char editor_id[MAX_EDITOR_ID_LEN];  // 新增：编辑器ID
    double timestamp;                   // 新增：时间戳
} update_event_t;

typedef struct {
    update_event_t events[MAX_EVENTS];
    int head, tail;
    pthread_mutex_t mtx;
    pthread_cond_t  cond;
} update_queue_t;

extern update_queue_t g_update_queue;

void update_queue_init();
void update_queue_push(const char *filename, const char *editor_id);
int  update_queue_pop(update_event_t *out); // return 1 if got event
#endif
