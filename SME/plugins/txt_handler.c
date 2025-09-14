#include "../include/sem_file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 文件上下文
typedef struct {
    FILE *fp;
    char filename[256];
} TxtFileContext;

static void* txt_open(const char* filename) {
    TxtFileContext* ctx = (TxtFileContext*)malloc(sizeof(TxtFileContext));
    if (!ctx) return NULL;

    strncpy(ctx->filename, filename, sizeof(ctx->filename));
    ctx->filename[sizeof(ctx->filename)-1] = '\0';

    ctx->fp = fopen(filename, "r+");
    if (!ctx->fp) {
        ctx->fp = fopen(filename, "w+");
        if (!ctx->fp) {
            perror("[TXT] fopen failed");
            free(ctx);
            return NULL;
        }
    }
    return ctx;
}

static size_t txt_read(void* context, char* buffer, size_t size) {
    TxtFileContext* ctx = (TxtFileContext*)context;
    if (!ctx || !ctx->fp) return 0;

    size_t n = fread(buffer, 1, size-1, ctx->fp);
    buffer[n] = '\0';
    return n;
}

static size_t txt_write(void* context, const char* data, size_t size) {
    TxtFileContext* ctx = (TxtFileContext*)context;
    if (!ctx || !ctx->fp) return 0;

    fseek(ctx->fp, 0, SEEK_SET);
    size_t n = fwrite(data, 1, size, ctx->fp);
    fflush(ctx->fp);
    if (ftruncate(fileno(ctx->fp), size) != 0) {
        perror("[TXT] ftruncate");
    }
    return n;
}

static int txt_save(void* context) {
    TxtFileContext* ctx = (TxtFileContext*)context;
    if (!ctx || !ctx->fp) return -1;
    fflush(ctx->fp);
    fsync(fileno(ctx->fp));    // 强制落盘
    return 0;
}


static void txt_close(void* context) {
    TxtFileContext* ctx = (TxtFileContext*)context;
    if (!ctx) return;
    if (ctx->fp) fclose(ctx->fp);
    free(ctx);
}

// 获取文件大小
static size_t txt_get_size(const char* filename) {
    FILE* fp = fopen(filename, "r");
    if (!fp) return 0;
    fseek(fp, 0, SEEK_END);
    size_t size = ftell(fp);
    fclose(fp);
    return size;
}
// 重置文件指针到开头
static int txt_rewind(void* context) {
    TxtFileContext* ctx = (TxtFileContext*)context;
    if (!ctx || !ctx->fp) return -1;
    fseek(ctx->fp, 0, SEEK_SET);
    return 0;
}

__attribute__((visibility("default")))
FileHandler* get_file_handler() {
    static FileHandler handler = {
        .type = "txt",
        .open = txt_open,
        .read = txt_read,
        .write = txt_write,
        .save = txt_save,
        .close = txt_close,
        .get_size = txt_get_size,
        .rewind = txt_rewind
    };
    return &handler;
}
