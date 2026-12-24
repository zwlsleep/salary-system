#!/bin/bash
cd "$(dirname "$0")" || exit 1

if [ ! -f "web/index.html" ]; then
  echo "找不到 web 目录，请确认该文件与 web 文件夹在同一目录。"
  read -r -p "按回车键退出..." _
  exit 1
fi

need_build=0
if [ ! -x "./salary-web" ]; then
  need_build=1
elif ! file "./salary-web" 2>/dev/null | grep -q "$(uname -m)"; then
  need_build=1
else
  for f in web_main.c calc.c storage.c employee.c month.c report.c ui.c menu.c salary.h ui.h Makefile; do
    if [ "$f" -nt "./salary-web" ]; then
      need_build=1
      break
    fi
  done
fi

if [ "$need_build" -eq 1 ]; then
  echo "正在编译网页版服务..."
  if command -v make >/dev/null 2>&1; then
    make web
  elif [ -x "./build.sh" ]; then
    ./build.sh web
  else
    echo "未找到 make 或 build.sh，无法编译。"
    read -r -p "按回车键退出..." _
    exit 1
  fi
  if [ $? -ne 0 ] || [ ! -x "./salary-web" ]; then
    echo "编译失败，请确认已安装命令行开发工具（可运行 xcode-select --install）。"
    read -r -p "按回车键退出..." _
    exit 1
  fi
fi

echo "正在启动薪资管理系统网页版..."
echo "浏览器打开：http://127.0.0.1:8080"
echo "关闭此窗口或按 Ctrl+C 可停止服务。"
./salary-web "$@"
status=$?
if [ "$status" -ne 0 ] && [ "$status" -ne 130 ]; then
  echo "服务已退出（退出码 $status）。如果 8080 端口被占用，可在终端运行 ./salary-web 8081 换端口。"
  read -r -p "按回车键退出..." _
fi
