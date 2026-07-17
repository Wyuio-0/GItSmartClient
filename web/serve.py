#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Git UI Client 下载页静态服务器。
常驻托管 Web 根目录（默认 D:\\GitUIClient-Web），供内网穿透对外暴露。

用法:
    python serve.py                      # 监听 0.0.0.0:8090, 根目录用默认
    python serve.py 8090 D:\\GitUIClient-Web

设计要点:
  - 绑定 0.0.0.0 便于 cloudflared / frp 从本机转发。
  - 禁用目录列表，避免暴露文件清单。
  - 关闭 Range 之外的缓存，让 latest.json 每次都拿最新。
"""
import os
import sys
from functools import partial
from http.server import HTTPServer, SimpleHTTPRequestHandler

DEFAULT_ROOT = r"D:\GitUIClient-Web"
DEFAULT_PORT = 8090


class Handler(SimpleHTTPRequestHandler):
    # 关闭目录列表：请求目录时直接回 index.html 或 403
    def list_directory(self, path):
        self.send_error(403, "Directory listing denied")
        return None

    def end_headers(self):
        # latest.json 不缓存，安装包允许断点续传由父类处理
        if self.path.split("?")[0].endswith(".json"):
            self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def log_message(self, fmt, *args):
        sys.stdout.write("[web] %s - %s\n" % (self.address_string(), fmt % args))


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_PORT
    root = sys.argv[2] if len(sys.argv) > 2 else DEFAULT_ROOT
    if not os.path.isdir(root):
        os.makedirs(root, exist_ok=True)
    handler = partial(Handler, directory=root)
    httpd = HTTPServer(("0.0.0.0", port), handler)
    print("托管目录: %s" % root)
    print("本机访问: http://localhost:%d/" % port)
    print("按 Ctrl+C 停止。")
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\n已停止。")


if __name__ == "__main__":
    main()
