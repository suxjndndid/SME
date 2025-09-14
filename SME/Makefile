# ==========================================================
# Makefile for SME project (Server + libclient.so + Plugins)
# ==========================================================

CC      := gcc
CFLAGS  := -Wall -g -pthread
INCLUDES:= -Iinclude

BIN_DIR = linux

# =========================
# 公共模块
# =========================
SRCS_COMMON = \
    src/log.c \
    src/sem_utils.c \
    src/sem_ipc.c \
    src/sem_index.c \
    src/sem_file.c \
    src/plugin_loader.c

OBJS_COMMON = $(SRCS_COMMON:.c=.o)

# =========================
# 主程序
# =========================
SRCS_SERVER = src/server.c
OBJS_SERVER = $(SRCS_SERVER:.c=.o)

# =========================
# client 编译成动态库
# =========================
SRCS_CLIENT = \
    src/client.c \
    src/update_queue.c      # 新增队列实现文件

OBJS_CLIENT = $(SRCS_CLIENT:.c=.o)
LIB_CLIENT  = $(BIN_DIR)/libclient.so


# =========================
# 插件
# =========================
PLUGIN_SRCS = $(wildcard plugins/*.c)
PLUGIN_SOS  = $(PLUGIN_SRCS:.c=.so)

# =========================
# 默认目标
# =========================
all: $(BIN_DIR) $(BIN_DIR)/server $(LIB_CLIENT) $(PLUGIN_SOS)
	@echo "Build done. Removing intermediate files..."
	@rm -f src/*.o

# =========================
# 创建输出目录
# =========================
$(BIN_DIR):
	mkdir -p $(BIN_DIR)
	mkdir -p log

# =========================
# server
# =========================
$(BIN_DIR)/server: $(OBJS_COMMON) $(OBJS_SERVER)
	$(CC) $(CFLAGS) -o $@ $^ -lrt

# =========================
# client 编译成动态库
# =========================
$(LIB_CLIENT): $(OBJS_CLIENT) $(OBJS_COMMON)
	$(CC) $(CFLAGS) -fPIC -shared -Iinclude -o $@ $^

# =========================
# 插件
# =========================
plugins/%.so: plugins/%.c
	$(CC) $(CFLAGS) -fPIC -shared $(INCLUDES) -o $@ $<

# =========================
# 编译规则
# =========================
src/%.o: src/%.c
	$(CC) $(CFLAGS) -fPIC $(INCLUDES) -c $< -o $@

# =========================
# 清理
# =========================
clean:
	rm -f src/*.o $(BIN_DIR)/server $(BIN_DIR)/libclient.so plugins/*.so

.PHONY: all clean
