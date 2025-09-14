#ifndef LOG_H
#define LOG_H
#include <stdio.h>
#include <stdarg.h>
#include <errno.h>
#include <time.h>
#include <sys/time.h>
#include <unistd.h>

// 日志等级枚举
typedef enum {
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR
} LogLevel;

// 内部日志写入函数（带文件名、函数名、行号）
void _log_write_detailed(LogLevel level, const char *file, const char *func, int line, const char *fmt, ...);

// 初始化日志系统，打开日志文件（每次覆盖写入）
void log_init(const char *filename);
// 关闭日志系统
void log_close();
// 写日志（带等级）
void log_write(LogLevel level, const char *fmt, ...);

// 增强版便捷接口宏（包含文件名、函数名、行号）
#define log_debug(fmt, ...) _log_write_detailed(LOG_DEBUG, __FILE__, __func__, __LINE__, fmt, ##__VA_ARGS__)
#define log_info(fmt, ...)  _log_write_detailed(LOG_INFO,  __FILE__, __func__, __LINE__, fmt, ##__VA_ARGS__)
#define log_warn(fmt, ...)  _log_write_detailed(LOG_WARN,  __FILE__, __func__, __LINE__, fmt, ##__VA_ARGS__)
#define log_error(fmt, ...) _log_write_detailed(LOG_ERROR, __FILE__, __func__, __LINE__, fmt, ##__VA_ARGS__)

// 兼容旧版本的简单接口（不包含位置信息）
void log_debug_simple(const char *fmt, ...);
void log_info_simple(const char *fmt, ...);
void log_warn_simple(const char *fmt, ...);
void log_error_simple(const char *fmt, ...);

#endif // LOG_H
