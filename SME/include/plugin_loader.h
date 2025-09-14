#ifndef PLUGIN_LOADER_H
#define PLUGIN_LOADER_H

#include "sem_file.h"

// =======================
// 插件加载接口
// =======================
int          load_plugins(const char *dir);    // 加载指定目录下的所有插件
FileHandler* get_handler_by_ext(const char *ext); // 根据扩展名获取对应的处理器

#endif // PLUGIN_LOADER_H
