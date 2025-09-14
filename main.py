#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import os
os.environ["QT_QPA_PLATFORM"] = "xcb"

import sys, time, logging, uuid
from ctypes import POINTER
from collections import deque
from typing import Callable, Optional
from PySide6.QtGui import QAction, QFont
from PySide6.QtWidgets import (
    QApplication, QMainWindow, QToolBar, QTreeWidget, QTreeWidgetItem,
    QDialog, QVBoxLayout, QPlainTextEdit, QPushButton, QLabel, QMessageBox, 
    QInputDialog, QFileDialog,QHeaderView
)
from PySide6.QtCore import Qt, QSize, Signal, QObject, QTimer

# --------------------------- 日志 ---------------------------
logging.basicConfig(level=logging.DEBUG,
                    format='[%(asctime)s][%(levelname)s] %(message)s',
                    datefmt='%H:%M:%S')

# --------------------------- 导入 client_api ---------------------------
import client_api as client
from client_api import FileEntry, POINTER

# --------------------------- 信号处理器 ---------------------------
class UpdateSignalHandler(QObject):
    # 定义信号，用于线程安全的GUI更新
    file_updated = Signal(str)

# --------------------------- 编辑上下文管理器 ---------------------------
class EditContextManager:
    """管理编辑上下文，使用更精确的指针匹配"""
    def __init__(self):
        self.active_edits = {}  # {filename: {editor_id: timestamp}}
        self.lock = QTimer()  # 用于线程安全
        
    def record_edit(self, editor_id: str, filename: str):
        """记录编辑操作"""
        import time
        if filename not in self.active_edits:
            self.active_edits[filename] = {}
        self.active_edits[filename][editor_id] = time.time()
        logging.debug(f"[EditContext] 记录编辑: {editor_id} -> {filename}")
        
    def should_skip_update(self, editor_id: str, filename: str, tolerance=1.0) -> bool:
        """判断是否跳过更新"""
        import time
        current_time = time.time()
        
        # 清理过期记录
        self._cleanup_expired(current_time, tolerance)
        
        # 检查该编辑器是否最近编辑了该文件
        if (filename in self.active_edits and 
            editor_id in self.active_edits[filename] and
            current_time - self.active_edits[filename][editor_id] <= tolerance):
            logging.debug(f"[EditContext] 跳过更新: {editor_id} -> {filename}")
            return True
        return False
        
    def _cleanup_expired(self, current_time: float, tolerance: float):
        """清理过期记录"""
        files_to_remove = []
        for filename, editors in self.active_edits.items():
            editors_to_remove = []
            for editor_id, timestamp in editors.items():
                if current_time - timestamp > tolerance:
                    editors_to_remove.append(editor_id)
            
            for editor_id in editors_to_remove:
                del editors[editor_id]
                
            if not editors:  # 如果没有活跃编辑器，删除文件记录
                files_to_remove.append(filename)
                
        for filename in files_to_remove:
            del self.active_edits[filename]

# 全局编辑上下文管理器
edit_context = EditContextManager()

# 全局信号处理器实例
update_handler = UpdateSignalHandler()

# --------------------------- EditorWindow ---------------------------
class EditorWindow(QDialog):
    def __init__(self, entry_ptr: POINTER(FileEntry), parent=None):
        super().__init__(parent)
        self.entry_ptr = entry_ptr
        self.parent_window = parent
        self.editor_id = str(uuid.uuid4())  # 为每个编辑器生成唯一ID
        self._updating_from_remote = False  # 标志位，远程更新时不触发 textChanged
        self._is_closed = False  # 新增：标记窗口是否已关闭
        self._is_editing = False  # 新增：标记是否正在编辑
        self._edit_timer = QTimer()  # 用于延迟清除编辑标志
        self._edit_timer.setSingleShot(True)
        self._edit_timer.timeout.connect(self.clear_editing_flag)
        entry_info = client._entry_to_dict(entry_ptr)
        filename = entry_info["filename"]
        self.filename = filename  # 保存文件名，用于后续比较
        logging.info(f"打开编辑窗口: {filename}, 编辑器ID: {self.editor_id}")

        self.setWindowTitle(f"编辑 - {filename}")
        self.resize(600, 400)
        layout = QVBoxLayout(self)

        # 插件信息
        plugin_type = client.get_plugin_type(filename)
        logging.debug(f"文件插件类型: {plugin_type}")
        plugin_label = QLabel(f"当前插件：{plugin_type}")
        plugin_label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        plugin_label.setStyleSheet(
            "background:#4A90E2;color:white;border-radius:6px;padding:4px;")
        layout.addWidget(plugin_label)

        # 编辑器
        self.editor = QPlainTextEdit()
        self.editor.setFont(QFont("Consolas", 11))
        layout.addWidget(self.editor, 1)
        self.editor.textChanged.connect(self.on_text_changed)

        # 加载内容
        try:
            content = client.read_file(entry_ptr)
            logging.info(f"文件内容长度: {len(content)}")
            self.editor.setPlainText(content)
        except Exception as e:
            logging.error(f"读取文件失败: {e}")
            QMessageBox.warning(self, "错误", f"读取文件失败:\n{e}")

        # 保存按钮
        btn_save = QPushButton("关闭并保存")
        btn_save.setStyleSheet("background:#357ABD;color:white;padding:6px 12px;border-radius:8px;")
        btn_save.clicked.connect(self.save_and_close)
        layout.addWidget(btn_save)

    def on_text_changed(self):
        if self._updating_from_remote:
            logging.debug("[Editor] textChanged triggered by remote update, ignoring...")
            return
        
        # 新增：检查是否是由于 setPlainText 触发的
        if hasattr(self, '_setting_text') and self._setting_text:
            logging.debug("[Editor] textChanged triggered by setPlainText, ignoring...")
            return
            
        try:
            # 不再需要记录编辑上下文，C端会直接传递编辑器ID
            # edit_context.record_edit(self.editor_id, self.filename)
            
            # 标记正在编辑，防止被更新
            self._is_editing = True
            content = self.editor.toPlainText()
            client.edit_file(self.entry_ptr, content, self.editor_id)  # 传递编辑器ID
            logging.debug(f"[Editor] 本地修改已写入共享内存, 编辑器ID: {self.editor_id}")
            # 500ms后清除编辑标志
            self._edit_timer.start(500)
        except Exception as e:
            logging.error(f"[Editor] 写入共享内存失败: {e}")
            self._is_editing = False

    def update_from_remote(self, new_content: str):
        logging.debug(f"[Editor] 接收到远程更新，编辑器ID: {self.editor_id}")
        
        # 在多编辑器协作模式下，强制更新以确保同步
        # 不进行内容比较，直接更新
        current_content = self.editor.toPlainText()
        logging.debug(f"[Editor] 当前内容长度: {len(current_content)}, 新内容长度: {len(new_content)}")
        logging.debug(f"[Editor] 强制更新以确保多编辑器同步")
            
        self._updating_from_remote = True
        self._setting_text = True  # 新增标志位
        try:
            # 断开textChanged信号连接
            self.editor.textChanged.disconnect(self.on_text_changed)
            self.editor.setPlainText(new_content)
            logging.info(f"[Editor] 远程更新完成，编辑器ID: {self.editor_id}")
            # 重新连接信号
            self.editor.textChanged.connect(self.on_text_changed)
        finally:
            self._setting_text = False  # 确保清理标志位
            self._updating_from_remote = False

    def clear_editing_flag(self):
        """清除编辑标志"""
        self._is_editing = False
        logging.debug(f"[Editor] 清除编辑标志, 编辑器ID: {self.editor_id}")

    def save_and_close(self):
        # 避免重复关闭
        if getattr(self, '_is_closed', False):
            return
            
        self._is_closed = True  # 标记为已关闭
        try:
            content = self.editor.toPlainText()
            client.edit_file(self.entry_ptr, content, self.editor_id)  # 传递编辑器ID
            logging.info("[Editor] 修改已写入共享内存")
            if self.parent_window and hasattr(self.parent_window, 'edit_windows'):
                if self in self.parent_window.edit_windows:
                    self.parent_window.edit_windows.remove(self)
        except Exception as e:
            logging.error(f"保存文件异常: {e}")
        finally:
            try:
                if self.entry_ptr:
                    client.close_file(self.entry_ptr)
                    self.entry_ptr = None
            except Exception as e:
                logging.error(f"关闭文件指针失败: {e}")
            # 只有在按钮点击时才调用close()，closeEvent中不再调用
            if not hasattr(self, '_closing_from_event'):
                self.close()

    def closeEvent(self, event):
        # 右上角关闭按钮绑定到保存并关闭功能
        self._closing_from_event = True  # 标记是从closeEvent调用
        self.save_and_close()
        event.accept()

# --------------------------- MainWindow ---------------------------
class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("共享文件管理 GUI")
        self.resize(900, 600)
        self.edit_windows = []

        # 工具栏
        toolbar = QToolBar("工具栏")
        toolbar.setIconSize(QSize(20, 20))
        self.addToolBar(toolbar)
        new_action = QAction("新建", self)
        open_action = QAction("打开本地文件", self)
        refresh_action = QAction("刷新", self)
        toolbar.addAction(new_action)
        toolbar.addAction(open_action)
        toolbar.addAction(refresh_action)
        new_action.triggered.connect(self.new_shared_file)
        open_action.triggered.connect(self.open_local_file)
        refresh_action.triggered.connect(self.refresh_file_list)

        # 文件树
        # 初始化文件树
        self.tree = QTreeWidget()
        self.tree.setColumnCount(2)
        self.tree.setHeaderLabels(["文件名", "大小"])
        self.tree.setAlternatingRowColors(True)
        self.tree.doubleClicked.connect(self.open_editor)
        self.setCentralWidget(self.tree)

        # 设置列宽比例 5:5
        header = self.tree.header()
        header.setSectionResizeMode(0, QHeaderView.Stretch)  # 文件名列
        header.setSectionResizeMode(1, QHeaderView.Stretch)  # 大小列
        self.tree.setColumnWidth(0, int(self.width() * 0.5))
        self.tree.setColumnWidth(1, int(self.width() * 0.5))


        # 连接信号处理（线程安全）
        update_handler.file_updated.connect(self.on_file_update)
        # 注册回调（使用信号发送而不是直接调用）
        client.register_update_callback(self.signal_file_update)
        logging.info("初始化完成，刷新文件列表")
        self.refresh_file_list()

    def refresh_file_list(self):
        self.tree.clear()
        try:
            entries = client.list_files()
            logging.info(f"刷新文件列表，数量: {len(entries)}")
        except Exception as e:
            logging.error(f"获取文件列表失败: {e}")
            QMessageBox.warning(self, "错误", f"获取文件列表失败:\n{e}")
            return
        for info in entries:
            item = QTreeWidgetItem([info["filename"], str(info["size"])])
            item.setData(0, Qt.UserRole, info)
            self.tree.addTopLevelItem(item)
            logging.debug(f"添加文件到列表: {info['filename']}")

    def open_editor(self):
        item = self.tree.currentItem()
        if not item:
            logging.warning("没有选中文件")
            return
        info = item.data(0, Qt.UserRole)
        filename = info["filename"]
        logging.info(f"打开文件: {filename}")

        ptr = client.open_file(filename)
        if not ptr:
            logging.error(f"无法打开文件: {filename}")
            QMessageBox.warning(self, "错误", f"无法打开文件:\n{filename}")
            return

        editor = EditorWindow(ptr)
        editor.setWindowFlag(Qt.Window)  # 独立窗口
        editor.show()
        self.edit_windows.append(editor)
        logging.info(f"创建新编辑器，编辑器ID: {editor.editor_id}")

    def new_shared_file(self):
        name, ok = QInputDialog.getText(self, "新建共享文件", "输入文件名：")
        if not ok or not name:
            logging.info("取消新建文件")
            return
        tmp_path = os.path.join("/tmp", name)
        with open(tmp_path, "w", encoding="utf-8") as f:
            f.write("")
        logging.info(f"创建新文件: {tmp_path}")
        ptr = client.open_file(tmp_path)
        if not ptr:
            logging.error(f"无法创建文件: {name}")
            QMessageBox.warning(self, "错误", f"无法创建文件:\n{name}")
            return
        self.refresh_file_list()

    def open_local_file(self):
        file_path, _ = QFileDialog.getOpenFileName(self, "选择要加载的本地文件", "")
        if not file_path:
            return
        ptr = client.open_file(file_path)
        if not ptr:
            return
        self.refresh_file_list()
        editor = EditorWindow(ptr, parent=self)
        editor.show()
        self.edit_windows.append(editor)

    def signal_file_update(self, filename: str, editor_id: str = ""):
        """线程安全的回调函数，只发送信号"""
        logging.debug(f"[MainWindow] C线程回调: {filename}, 编辑器ID: {editor_id}")
        # 发送信号到主线程，由Qt信号槽机制保证线程安全
        # 传递编辑器ID信息
        update_handler.file_updated.emit(f"{filename}|{editor_id}")  # 使用分隔符传递两个参数

    def on_file_update(self, data: str):
        """主线程中的文件更新处理"""
        # 解析文件名和编辑器ID
        parts = data.split("|", 1)
        filename = parts[0]
        editor_id = parts[1] if len(parts) > 1 else ""
        
        logging.info(f"[MainWindow] 文件更新回调: {filename}, 编辑器ID: {editor_id}")
        self.refresh_file_list()
        
        # 更新已打开窗口内容，直接使用C端传来的编辑器ID进行判断
        updated_windows = 0
        skipped_windows = 0
        # 清理已关闭的窗口引用
        self.edit_windows = [win for win in self.edit_windows if not getattr(win, '_is_closed', False)]
        
        for win in self.edit_windows[:]:
            try:
                # 检查窗口是否已关闭
                if getattr(win, '_is_closed', False):
                    continue
                    
                # 检查entry_ptr是否为空
                if not win.entry_ptr:
                    continue
                    
                entry_info = client._entry_to_dict(win.entry_ptr)
                win_filename = entry_info["filename"]
                if win_filename == filename:
                    # 直接比较编辑器ID：跳过发起修改的编辑器
                    if editor_id and win.editor_id == editor_id:
                        logging.debug(f"[MainWindow] 跳过发起修改的编辑器: {filename}, ID: {win.editor_id}")
                        skipped_windows += 1
                        continue
                        
                    logging.info(f"[MainWindow] 更新编辑窗口内容: {filename}, ID: {win.editor_id}")
                    # 使用编辑器自己的文件指针读取最新内容
                    try:
                        content = client.read_file(win.entry_ptr)  # 使用编辑器自己的entry_ptr
                        win.update_from_remote(content)
                        updated_windows += 1
                    except Exception as read_error:
                        logging.error(f"[MainWindow] 读取文件内容失败: {filename}, {read_error}")
            except Exception as e:
                logging.error(f"[MainWindow] 更新文件失败: {filename}, {e}")
                
        logging.debug(f"[MainWindow] 更新结果 - 更新: {updated_windows}个, 跳过: {skipped_windows}个")

# --------------------------- 启动 ---------------------------
def main():
    app = QApplication(sys.argv)
    # 没改客户端独立日志
    logpath = f"log/gui_{int(time.time())}.log"
    # logpath = 'log/gui.log' #测试用统一日志
    client.log_init(logpath)
    if client.init() < 0:
        logging.critical("客户端初始化失败")
        QMessageBox.critical(None, "错误", "客户端初始化失败")
        return

    win = MainWindow()
    win.show()
    sys.exit(app.exec())

if __name__ == "__main__":
    main()
