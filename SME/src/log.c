#include "log.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <unistd.h>

static FILE *log_fp = NULL;

// 日志等级字符串
static const char *level_str[] = {"DEBUG", "INFO", "WARN", "ERROR"};

// 获取当前时间戳
static void get_timestamp(char *buffer, size_t size) {
    struct timeval tv;
    struct tm *tm_info;
    
    gettimeofday(&tv, NULL);
    tm_info = localtime(&tv.tv_sec);
    
    snprintf(buffer, size, "%04d-%02d-%02d %02d:%02d:%02d.%03ld",
             tm_info->tm_year + 1900, tm_info->tm_mon + 1, tm_info->tm_mday,
             tm_info->tm_hour, tm_info->tm_min, tm_info->tm_sec,
             tv.tv_usec / 1000);
}

// 提取文件名（去掉路径）
static const char* get_filename(const char* path) {
    const char* filename = strrchr(path, '/');
    return filename ? filename + 1 : path;
}

// 初始化日志，只在程序启动时调用一次
void log_init(const char *filename) {
    if (log_fp) fclose(log_fp);
    log_fp = fopen(filename, "w"); // 启动时清空日志
    if (log_fp) {
        char timestamp[32];
        get_timestamp(timestamp, sizeof(timestamp));
        fprintf(log_fp, "=== 程序启动日志 [PID:%d] %s ===\n", getpid(), timestamp);
        fflush(log_fp);
    }
}

// 关闭日志
void log_close() {
    if (log_fp) {
        fclose(log_fp);
        log_fp = NULL;
    }
}

// 增强版日志写入函数（包含详细位置信息）
void _log_write_detailed(LogLevel level, const char *file, const char *func, int line, const char *fmt, ...) {
    if (!log_fp) return;
    
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    
    // 输出格式: [TIMESTAMP] [PID] [LEVEL] [FILE:FUNC:LINE] MESSAGE
    fprintf(log_fp, "[%s] [PID:%d] [%s] [%s:%s:%d] ", 
            timestamp, getpid(), level_str[level], get_filename(file), func, line);
    
    va_list args;
    va_start(args, fmt);
    vfprintf(log_fp, fmt, args);
    va_end(args);
    
    fprintf(log_fp, "\n");
    fflush(log_fp);
}

// 简单版日志写入函数（兼容旧版本）
void log_write(LogLevel level, const char *fmt, ...) {
    if (!log_fp) return;
    
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    
    fprintf(log_fp, "[%s] [PID:%d] [%s] ", timestamp, getpid(), level_str[level]);
    
    va_list args;
    va_start(args, fmt);
    vfprintf(log_fp, fmt, args);
    va_end(args);
    
    fprintf(log_fp, "\n");
    fflush(log_fp);
}

// 兼容旧版本的简单日志函数（不包含详细位置信息）
void log_debug_simple(const char *fmt, ...) {
    if (!log_fp) return;
    va_list args;
    va_start(args, fmt);
    
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    fprintf(log_fp, "[%s] [PID:%d] [DEBUG] ", timestamp, getpid());
    vfprintf(log_fp, fmt, args);
    fprintf(log_fp, "\n");
    fflush(log_fp);
    
    va_end(args);
}

void log_info_simple(const char *fmt, ...) {
    if (!log_fp) return;
    va_list args;
    va_start(args, fmt);
    
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    fprintf(log_fp, "[%s] [PID:%d] [INFO] ", timestamp, getpid());
    vfprintf(log_fp, fmt, args);
    fprintf(log_fp, "\n");
    fflush(log_fp);
    
    va_end(args);
}

void log_warn_simple(const char *fmt, ...) {
    if (!log_fp) return;
    va_list args;
    va_start(args, fmt);
    
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    fprintf(log_fp, "[%s] [PID:%d] [WARN] ", timestamp, getpid());
    vfprintf(log_fp, fmt, args);
    fprintf(log_fp, "\n");
    fflush(log_fp);
    
    va_end(args);
}

void log_error_simple(const char *fmt, ...) {
    if (!log_fp) return;
    va_list args;
    va_start(args, fmt);
    
    char timestamp[32];
    get_timestamp(timestamp, sizeof(timestamp));
    fprintf(log_fp, "[%s] [PID:%d] [ERROR] ", timestamp, getpid());
    vfprintf(log_fp, fmt, args);
    fprintf(log_fp, "\n");
    fflush(log_fp);
    
    va_end(args);
}
