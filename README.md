# 企业员工薪资管理系统

《程序设计基础综合实践》课程设计项目（选题 6）。使用 C11 实现员工薪资的录入、修改、删除恢复、查询排序、统计汇总、月度档案管理、跨月对比和报表导出，提供**命令行版**和**网页版**两种界面，共用同一套业务计算与文件存储模块。

网页版由纯 C 本地 HTTP 服务 + 原生 HTML/CSS/JavaScript 前端组成，不依赖 GTK 或第三方库；服务仅监听 `127.0.0.1`，数据不会发送到外部网络。

## 功能一览

- **月度档案**：按 `sal_YYYYMM.dat` 保存和读取每月数据，支持新建月份、切换历史月份。
- **职工管理**：新增、修改、查询、按字段排序；删除采用逻辑删除，可恢复，也可再次确认后永久删除。
- **工资计算**：自动计算应发工资、五险一金（养老、医疗、失业、住房公积金）和个税，金额统一按分取整。
- **统计分析**：有效人数、应发/扣除/实发/个税合计、部门平均薪资、扣除项构成、应发分段占比。
- **跨月对比**：选择两个已有月份，对比相同职工的应发、实发差异，并标出仅在单月出现的记录。
- **报表导出**：导出汇总报表和工资条（UTF-8 文本）。
- **界面**：网页版支持搜索、显示已删除、明暗主题和响应式布局；命令行版使用终端菜单与按键选择。

## 快速开始

### Windows：启动网页版（推荐，无需 GCC）

`salary-system/salary-web.exe` 已预先编译好，直接双击：

```text
salary-system/启动网页版.bat
```

脚本会启动服务并自动打开浏览器访问 `http://127.0.0.1:8080`。

如果 8080 端口被占用，可在命令行指定端口：

```bat
salary-web.exe 8081
```

只有删除 `salary-web.exe` 后，`启动网页版.bat` 才会尝试调用 GCC 重新编译（需要 MinGW-w64，并将 `bin` 加入 PATH）。

### macOS：启动网页版

双击：

```text
salary-system/启动网页版.command
```

脚本会优先使用目录中已编译好的 `salary-web`；如果不存在、CPU 架构不匹配或源码有更新，会自动执行 `make web` 重新编译。此时需要 Xcode Command Line Tools：

```bash
xcode-select --install
```

也可以手动运行：

```bash
cd salary-system
make web
./salary-web          # 默认 http://127.0.0.1:8080
./salary-web 8081     # 指定端口
```

设置 `SALARY_NO_BROWSER=1` 可禁止服务自动打开浏览器。

### Linux：启动网页版

```bash
cd salary-system
make web
./salary-web
```

系统需要 `make`、C 编译器和 `xdg-open`（仅用于自动打开浏览器，可选）。

### 命令行版

命令行版入口是 `main.c`，纯终端界面，不启动 HTTP 服务、不需要浏览器。

macOS / Linux：

```bash
cd salary-system
make
./salary
```

Windows（需要 MinGW-w64 GCC）：

```bat
cd salary-system
build.bat
salary.exe
```

也可以使用脚本编译：

```bash
./build.sh          # 编译命令行版 salary
./build.sh web      # 编译网页版 salary-web
```

在 Windows 中对应：

```bat
build.bat           # 编译命令行版 salary.exe
build.bat web       # 编译网页版 salary-web.exe
```

## 项目结构

```text
.
├── README.md
├── 选题6-薪资管理系统-项目实施规划.md
├── AGENTS/                         # 中期检查、模块流程图等文档
├── .github/workflows/
│   └── build-windows.yml           # GitHub Actions 编译 Windows 版 salary-web.exe
└── salary-system/
    ├── main.c                      # 命令行版入口与菜单调度
    ├── web_main.c                  # 网页版入口：本地 HTTP 服务与 JSON API
    ├── salary.h                    # 公共数据结构、常量与函数声明
    ├── ui.h / ui.c                 # 终端界面绘制、菜单与输入辅助
    ├── calc.c                      # 工资、五险一金、个税计算
    ├── storage.c                   # 全局链表、记录校验、档案读写
    ├── employee.c                  # 职工增删改查、分页显示、排序
    ├── month.c                     # 月度档案管理、历史月份、退出确认
    ├── report.c                    # 统计汇总与报表输出
    ├── menu.c                      # 主菜单与业务子菜单
    ├── web/
    │   ├── index.html              # 网页结构
    │   ├── styles.css              # 主题、布局与组件样式
    │   └── app.js                  # 前端状态、API 调用与渲染
    ├── tests/
    │   ├── test_cli.py             # 命令行端到端测试
    │   └── test_salary.c           # 核心计算、链表与交互测试
    ├── Makefile
    ├── build.sh / build.bat        # 跨平台构建脚本
    ├── 启动网页版.command           # macOS 双击启动脚本
    ├── 启动网页版.bat               # Windows 双击启动脚本
    ├── salary-web.exe              # 预编译的 Windows 网页版服务
    └── sal_YYYYMM.dat              # 示例月度档案
```

## 构建说明

公共编译选项：

```text
-std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic
```

`-DSALARY_SEPARATE` 表示各模块分开编译再链接；如果不定义该宏，`main.c` 末尾会把其他 `.c` 文件直接包含进来，便于在 Dev-C++ 等 IDE 中单文件编译。网页版额外链接 `-lws2_32`（Windows Winsock）和 `-lm`。

## 数据文件

- 每月一个档案文件：`sal_YYYYMM.dat`，例如 `sal_202612.dat`。
- 文件是可直接用文本编辑器查看的 UTF-8 文本格式，首行为 `SALARY_TEXT_2`，包含记录数以及每条职工的字段。
- 系统会优先读取当前目录中的档案；当前目录没有档案时，会尝试读取可执行文件所在目录中的档案。建议把可执行文件、`web/` 和 `.dat` 档案放在同一个文件夹中使用。
- 逻辑删除只在记录中标记 `deleted`，不会立即删除数据；永久删除后才从文件中移除。
- 备份数据只需复制对应的 `sal_YYYYMM.dat` 文件。

## 工资计算规则

具体常量定义在 `salary-system/salary.h`，计算实现位于 `salary-system/calc.c`。

- **应发工资** = 基本工资 + 岗位津贴 + 其他补贴 + 奖金
- **五险一金**（缴费基数取基本工资，基数上下限可在 `salary.h` 中调整）：
  - 养老保险 8%
  - 医疗保险 2%
  - 失业保险 0.5%
  - 住房公积金 12%
- **个税**：
  - 已打开具体月份时，按同一年度此前月份档案累计计算累计预扣个税，减除费用为 5000 元/月，适用年度综合所得税率表，本月个税 = 累计应纳税额 - 此前已累计个税（不小于 0）。
  - 未指定月份时，按月度税率表对（应发工资 - 五险一金 - 5000）计算。
- **扣除合计** = 五险一金 + 个税
- **实发工资** = 应发工资 - 扣除合计
- 所有金额在计算过程中转换为“分”使用整数运算，避免浮点累计误差。

## 网页版接口

`web_main.c` 提供以下本地 JSON API：

| 方法 | 路径 | 说明 |
|---|---|---|
| `GET` | `/api/state?month=YYYYMM` | 获取月份列表、当前月份记录和统计信息 |
| `POST` | `/api/months` | 新建或打开月份，请求体 `{"year":2026,"month":12}` |
| `POST` | `/api/records` | 新增职工记录 |
| `PUT` / `PATCH` | `/api/records/{id}` | 修改职工记录 |
| `POST` | `/api/records/{id}/delete` | 逻辑删除 |
| `POST` | `/api/records/{id}/restore` | 恢复已逻辑删除的记录 |
| `DELETE` | `/api/records/{id}` | 永久删除（仅限已逻辑删除记录） |
| `POST` | `/api/sort` | 排序，请求体 `{"field":1,"descending":true}`，字段 1~5 对应编号、姓名、部门、应发、实发 |
| `POST` | `/api/save` | 保存当前月份档案 |
| `GET` | `/api/compare?other=YYYYMM` | 当前月份与另一月份跨月对比 |
| `GET` | `/api/export?type=summary\|payslip` | 导出汇总报表或工资条 |

静态页面路由为 `/`、`/styles.css`、`/app.js` 和 `/favicon.ico`，由服务端硬编码映射到 `web/` 目录，避免路径遍历。

## 测试

运行命令行端到端测试（需要 Python 3）：

```bash
cd salary-system
python3 tests/test_cli.py
```

编译并运行 C 核心测试（macOS / Linux）：

```bash
cd salary-system
cc -std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic -O2 \
  -o /tmp/test_salary tests/test_salary.c calc.c storage.c employee.c month.c report.c ui.c menu.c -lm
/tmp/test_salary
```

测试覆盖工资计算、链表操作、录入查重、修改重算、逻辑删除/恢复/永久删除、排序、分页查询、月度档案读写和报表输出。

## 常见问题

**网页版打开后提示“无法连接本地服务”？**
请确认启动脚本的命令行窗口仍在运行，没有关闭或按 Ctrl+C 停止。

**8080 端口被占用？**
使用 `./salary-web 8081` 或 `salary-web.exe 8081` 换端口，再访问 `http://127.0.0.1:8081`。

**Windows 上没有 `salary-web.exe` 也没有 GCC？**
从本仓库复制 `salary-system/salary-web.exe` 和整个 `salary-system/web/` 文件夹到同一目录，确保 `启动网页版.bat` 与之放在一起即可直接运行。

**macOS 上双击 `.command` 提示无法打开？**
在终端中执行 `chmod +x salary-system/启动网页版.command`，或在“系统设置 → 隐私与安全性”中允许运行。

**修改了 C 源码后网页没有变化？**
重新执行 `make web`（或 `./build.sh web`）编译，然后重启 `salary-web`。前端文件 `web/` 修改后刷新浏览器即可。

## 其他

- Windows 预编译可执行文件由 GitHub Actions 的 `.github/workflows/build-windows.yml` 使用 MSYS2 MinGW64 工具链编译，也可以通过 Actions 页面手动触发并下载 `salary-web-windows` artifact。
- 命令行版和网页版共用 `calc.c`、`storage.c`、`employee.c`、`month.c`、`report.c` 等模块；两者只是界面入口不同。
