# -*- coding: utf-8 -*-
"""
ctypes wrapper for libclient.so
- 对应 client.h 中的所有函数，包括回调注册
- 确保 libclient.so 已编译并放在 SME/linux/libclient.so（相对本文件）
- FileEntry 必须和 sem_index.h 完全一致
"""

import os
import ctypes
import logging
from ctypes import (c_char_p, c_int, c_size_t, Structure,
                    POINTER, create_string_buffer, CFUNCTYPE)
from typing import List, Dict, Optional, Callable

# logging 基本配置（调用方也可以另行配置）
logger = logging.getLogger(__name__)
if not logger.handlers:
    logging.basicConfig(level=logging.DEBUG,
                        format='[%(asctime)s][%(levelname)s][client_api] %(message)s',
                        datefmt='%H:%M:%S')

# ---------------------------
# 1) 加载动态库
# ---------------------------
_env_path = os.environ.get("LIBCLIENT_PATH")  # 可用环境变量覆盖
_default_rel_path = os.path.join(os.path.dirname(__file__), "SME", "linux", "libclient.so")
_lib_path = _env_path if _env_path else os.path.abspath(_default_rel_path)
logger.debug("尝试加载 libclient.so: %s", _lib_path)
_client = ctypes.CDLL(_lib_path)

# ---------------------------
# 2) FileEntry 结构体
# ---------------------------
class FileEntry(Structure):
    _fields_ = [
        ("filename", ctypes.c_char * 256),
        ("shm_key",  ctypes.c_int),
        ("sem_key",  ctypes.c_int),
        ("size",     ctypes.c_size_t),
        ("ref_count",ctypes.c_int),
    ]

# ---------------------------
# 3) C 函数声明
# ---------------------------
_client.client_log_init.argtypes = [c_char_p]
_client.client_log_init.restype  = None

_client.client_init.argtypes = [c_char_p]
_client.client_init.restype  = c_int

_client.client_close.argtypes = []
_client.client_close.restype  = None

_client.client_list_files.argtypes = [POINTER(FileEntry), c_int]
_client.client_list_files.restype  = c_int

_client.client_open_file.argtypes = [c_char_p]
_client.client_open_file.restype  = POINTER(FileEntry)

_client.client_edit_file.argtypes = [POINTER(FileEntry), c_char_p, c_char_p]  # 新增编辑器ID参数
_client.client_edit_file.restype  = c_int

_client.client_read_file.argtypes = [POINTER(FileEntry), c_char_p, c_size_t]
_client.client_read_file.restype  = c_int

_client.client_close_file.argtypes = [POINTER(FileEntry)]
_client.client_close_file.restype  = c_int

_client.client_get_plugin_type.argtypes = [c_char_p]
_client.client_get_plugin_type.restype  = c_char_p

# 回调相关
CALLBACK_TYPE = CFUNCTYPE(None, c_char_p, c_char_p)  # 添加编辑器ID参数
_client.client_register_update_callback.argtypes = [CALLBACK_TYPE]
_client.client_register_update_callback.restype  = None

_client.client_start_listener.argtypes = []
_client.client_start_listener.restype  = None

# ---------------------------
# 4) Python 封装
# ---------------------------
def log_init(filename: str) -> None:
    logger.debug("log_init: %s", filename)
    _client.client_log_init(filename.encode())

def init(base_sme_path: Optional[str] = None) -> int:
    """
    初始化。默认把本文件目录下的 SME 传给 C。
    也可以传入 base_sme_path（字符串），直接使用它。
    """
    if base_sme_path is None:
        base_dir = os.path.dirname(os.path.abspath(__file__))
        sme_path = os.path.join(base_dir, "SME")
    else:
        sme_path = base_sme_path
    logger.debug("init 调用，sme_path=%s", sme_path)
    return _client.client_init(sme_path.encode())

def close() -> None:
    logger.debug("close 调用")
    _client.client_close()

def _entry_to_dict(entry) -> dict:
    """
    兼容：
      - 已经是 dict 的情况（直接返回）
      - ctypes 指针（POINTER(FileEntry)）
      - ctypes 结构体实例（FileEntry）
    """
    if isinstance(entry, dict):
        return entry

    # 处理 ctypes 指针（有 .contents 属性）
    try:
        contents = getattr(entry, "contents", entry)
    except Exception:
        contents = entry

    try:
        raw_name = contents.filename  # c_char * 256 -> bytes
        if isinstance(raw_name, (bytes, bytearray)):
            name = raw_name.split(b'\x00', 1)[0].decode(errors="ignore")
        else:
            # 保底处理
            name = bytes(raw_name).split(b'\x00', 1)[0].decode(errors="ignore")
        return {
            "filename": name,
            "shm_key": int(contents.shm_key),
            "sem_key": int(contents.sem_key),
            "size": int(contents.size),
            "ref_count": int(contents.ref_count),
        }
    except Exception as e:
        logger.exception("_entry_to_dict 解析失败: %s", e)
        raise ValueError(f"无法解析 entry 类型: {type(entry)}")

def list_files(max_count: int = 128) -> List[Dict]:
    ArrayType = FileEntry * max_count
    buf = ArrayType()
    n = _client.client_list_files(buf, max_count)
    if n < 0:
        raise RuntimeError(f"client_list_files failed with code {n}")
    return [_entry_to_dict(buf[i]) for i in range(n)]

def open_file(path: str) -> Optional[POINTER(FileEntry)]:
    ptr = _client.client_open_file(path.encode())
    if not ptr:
        return None
    return ptr

def edit_file(entry_ptr: POINTER(FileEntry), new_content: str, editor_id: str = None) -> int:
    editor_id_bytes = editor_id.encode() if editor_id else b""
    return _client.client_edit_file(entry_ptr, new_content.encode(), editor_id_bytes)

def read_file(entry_ptr: POINTER(FileEntry), buf_size: int = 65536) -> str:
    buf = create_string_buffer(buf_size)
    ret = _client.client_read_file(entry_ptr, buf, buf_size)
    if ret < 0:
        raise RuntimeError(f"client_read_file failed with code {ret}")
    return buf.raw[:ret].decode(errors="ignore")

def close_file(entry_ptr: POINTER(FileEntry)) -> int:
    return _client.client_close_file(entry_ptr)

def get_plugin_type(filename: str) -> str:
    res = _client.client_get_plugin_type(filename.encode())
    if not res:
        return ""
    return ctypes.string_at(res).decode(errors="ignore")

# ---------------------------
# 5) 回调 & 监听线程封装（精简版）
# ---------------------------
_py_update_callback: Optional[Callable[[str, str], None]] = None
_callback_ref = None  # 保持 CFUNCTYPE 对象，不被 GC

def _internal_callback(filename: c_char_p, editor_id: c_char_p):
    """C 端会传来文件名和编辑器ID。"""
    try:
        if not filename:
            logger.warning("内部回调收到空指针")
            name = ""
        else:
            name = ctypes.cast(filename, c_char_p).value.decode(errors="ignore")
            
        if not editor_id:
            eid = ""
        else:
            eid = ctypes.cast(editor_id, c_char_p).value.decode(errors="ignore")
            
        logger.debug("内部回调触发，文件名: %r, 编辑器ID: %r", name, eid)

        if _py_update_callback:
            _py_update_callback(name, eid)
        else:
            logger.warning("内部回调触发，但未注册 Python 回调")
    except Exception:
        logger.exception("内部回调异常")

def register_update_callback(py_callback: Callable[[str, str], None]):
    """
    注册 Python 回调；C 端监听线程会在文件更新时调用。
    回调函数签名: callback(filename: str, editor_id: str)
    """
    global _py_update_callback, _callback_ref
    _py_update_callback = py_callback
    _callback_ref = CALLBACK_TYPE(_internal_callback)
    _client.client_register_update_callback(_callback_ref)
    setattr(_client, "_py_callback_ref", _callback_ref)  # 防 GC
    logger.debug("已注册 Python 回调，启动 C 端监听线程")
    _client.client_start_listener()


# ---------------------------
# 6) 示例（仅当直接运行 client_api.py 时）
# ---------------------------
if __name__ == "__main__":
    import time

    log_init("gui_example.log")
    rc = init()
    print("client_init rc:", rc)

    files = list_files(64)
    print("files:", files)

    if files:
        first = files[0]["filename"]
        print("plugin type:", get_plugin_type(first))
        ptr = open_file(first)
        if ptr:
            content = read_file(ptr)
            print("content:", content)

            def my_callback(filename: str):
                print("[PY CALLBACK] 文件更新:", repr(filename))

            register_update_callback(my_callback)

            print("等待更新信号（30s）...")
            time.sleep(30)

            close_file(ptr)

    close()
