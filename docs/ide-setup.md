# IDE 插件与宏定义跳转配置（换机恢复清单）

本文记录当前机器为 Zephyr / STM32 开发安装的编辑器插件、宏定义跳转的原理和项目配置，方便换机器时照着恢复。环境、Kconfig、ST-Link 等其它踩坑记录见 [`zephyr问题汇总.md`](zephyr问题汇总.md)。

- IDE：**WorkBuddy Code CN 5.1.0**（VS Code 1.122.1 内核）
- 扩展安装位置：`~/.codebuddycn/extensions`
- 项目工作区目录：`zephy_pro/`（建议直接打开这个目录）
- 同样的插件和配置也可以用于原生 Visual Studio Code

## 1. 为什么之前不能跳转宏定义

WorkBuddy Code 默认只有内置的基础 C 语法高亮，没有 C/C++ 语言服务器，所以无法解析 Zephyr 头文件、宏和函数定义。

现在采用 **clangd** 方案：

```text
编辑器 + clangd 插件
        │  读取 .clangd（指向 build/compile_commands.json）
        ▼
本机 clangd 语言服务器
        │  从编译数据库得到 Zephyr / CMSIS / HAL 的全部头文件路径和宏定义
        ▼
app/src/main.c 中的宏、函数、类型 → F12 跳转到定义
```

- 本机 clangd：`/usr/bin/clangd`（macOS Xcode Command Line Tools 自带，版本 17.0.0）
- 没有安装 `ms-vscode.cpptools`（它不在 WorkBuddy Code 使用的 Open VSX 市场中，也没有必要）
- 同时装了 `better-cpp-syntax` 提升 C/C++ 语法高亮
- 本机验证结果：`clangd --check=app/src/main.c` 为 `0 errors`，LSP `textDocument/definition` 请求能正确定位：
  - `K_MSEC` → `zephyr/include/zephyr/kernel.h`
  - `DT_ALIAS` → `zephyr/include/zephyr/devicetree.h`
  - `CONFIG_APP_LOG_LEVEL` → `build/zephyr/include/generated/zephyr/autoconf.h`

## 2. 本机已安装的插件（16 个）

| 扩展 ID | 版本 | 用途 |
| --- | --- | --- |
| `llvm-vs-code-extensions.vscode-clangd` | 0.6.0 | **核心**：C/C++ 补全、诊断、函数跳转、**宏定义跳转** |
| `jeff-hykin.better-cpp-syntax` | 1.27.1 | C/C++ 语法高亮增强（预处理宏、类型等） |
| `ms-vscode.cmake-tools` | 1.25.10 | CMake 工程支持（项目里已关闭自动 configure，避免干扰 `west build`） |
| `twxs.cmake` | 0.0.17 | CMakeLists.txt 语法高亮 |
| `redhat.vscode-yaml` | 2.1.2026122208 | YAML 校验/补全（`west.yml`、`board.yml`、DTS binding） |
| `marus25.cortex-debug` | 1.12.1 | Cortex-M 调试（ST-Link / OpenOCD / GDB） |
| `mcu-debug.debug-tracker-vscode` | 0.0.15 | Cortex-Debug 依赖：调试跟踪 |
| `mcu-debug.memory-view` | 0.0.29 | Cortex-Debug 依赖：内存视图 |
| `mcu-debug.peripheral-viewer` | 1.6.1 | Cortex-Debug 依赖：外设寄存器视图 |
| `mcu-debug.rtos-views` | 0.0.16 | Cortex-Debug 依赖：RTOS 视图（Zephyr 线程等） |
| `dan-c-underwood.arm` | 1.4.0 | ARM 汇编语法高亮 |
| `squarewave.linker-script-syntax` | 1.2.0 | GNU 链接脚本（`.ld`）语法高亮 |
| `kylemicallefbonnici.dts-lsp` | 0.15.1 | Devicetree 语言支持（语法高亮、节点引用跳转、部分 Zephyr DT 宏支持） |
| `EditorConfig.EditorConfig` | 0.18.2 | 统一编辑器缩进/换行等风格 |
| `usernamehw.errorlens` | 3.30.0 | 在代码行内直接显示错误/警告 |
| `mhutchie.git-graph` | 1.30.0 | Git 提交历史图 |

> `marus25.cortex-debug` 依赖 4 个 `mcu-debug.*` 插件，换机时必须一起安装，否则 Cortex-Debug 不会激活。

## 3. 宏定义跳转怎么用

1. 先在工作区根目录编译一次，生成 `build/compile_commands.json`：

   ```bash
   cd /Users/szl/myProj/zephy_pro
   west build -p always -b stm32f429zg_custom app
   ```

2. 如果插件是刚安装的，重载窗口：命令面板执行 **Developer: Reload Window**（或重启 IDE）。
3. **如果编译前 IDE 已经打开，必须重启一次 clangd**：命令面板执行 **clangd: Restart language server**。  
   本机曾出现这种情况：clangd 在 `compile_commands.json` 生成之前就已启动，日志中一直是 `ASTWorker building file ... with command clangd fallback`，所以即使后来编译成功，红波浪线也不会自动消失；重启后日志出现 `Loaded compilation database from .../build/compile_commands.json` 才会恢复正常。
4. 打开 `app/src/main.c`，把光标放到宏名上按 `F12`（Go to Definition）：
   - `K_MSEC`、`K_SECONDS` → 跳到 Zephyr `kernel.h` 中的定义；
   - `DT_ALIAS`、`DT_NODE_HAS_STATUS_OKAY` → 跳到 Zephyr `devicetree.h`；
   - `CONFIG_APP_LOG_LEVEL` → 跳到 `build/zephyr/include/generated/zephyr/autoconf.h`；
   - `BUZZER_NODE` → 跳到 `app/src/main.c` 里的 `#define`。
5. `Shift+F12` 查看引用，`Alt+F12` 预览定义。

如果跳转不生效，按顺序检查：

- `build/compile_commands.json` 是否存在（删除过 `build/` 后需要重新编译一次）；
- `clangd --version` 是否可用；
- 命令面板执行 `clangd: Restart language server`（或 **Developer: Reload Window**）；在“输出”面板选择 `clangd`，确认日志里有 `Loaded compilation database from .../build/compile_commands.json`，而不是 `clangd fallback`；
- 确认没有同时启用另一个 C/C++ IntelliSense 引擎。

## 4. 为宏跳转在项目里添加/修改的文件

| 文件 | 作用 |
| --- | --- |
| `app/CMakeLists.txt` | 增加 `set(CMAKE_EXPORT_COMPILE_COMMANDS ON)`，让 `west build` 在 `build/` 生成 `compile_commands.json` |
| `.clangd` | 指定编译数据库目录为 `build`，并过滤 clangd 不认识的 GCC 专用参数（`-mfp16-format=ieee`、`-fno-reorder-functions`），clangd 启动时自动读取 |
| `.vscode/settings.json` | clangd 参数、关闭 CMake Tools 自动 configure、Devicetree LSP 的 Zephyr 头文件/绑定路径、排除 `build/` 搜索 |
| `.vscode/extensions.json` | 推荐扩展列表（16 个），新机器打开工程时 IDE 会提示安装 |
| `.gitignore` | 保留 `.vscode/` 下可共享的配置文件，同时忽略工作区生成物 `.west/`、`zephyr/`、`modules/`、`build/` |

以上配置都在项目内，不依赖本机全局用户设置；换机时随项目一起带走即可。

## 5. 换机恢复步骤

1. **安装 IDE**：WorkBuddy Code（或 Visual Studio Code）。
2. **安装外部工具 clangd**（插件本身不包含 clangd 可执行文件）：
   - macOS：`xcode-select --install`（CLT 自带 `/usr/bin/clangd`），或 `brew install llvm` 后把 `$(brew --prefix llvm)/bin` 加入 `PATH`；
   - Ubuntu / Debian：`sudo apt install clangd`；
   - Windows：安装 LLVM 并把 `clangd.exe` 所在 `bin` 目录加入 `PATH`；也可以不手动安装，clangd 插件首次启动时会提示自动下载。
3. **打开工程并安装插件**：用 IDE 打开 `zephy_pro/` 目录，在扩展面板搜索 `@recommended`，安装 `.vscode/extensions.json` 里的推荐扩展；如果 WorkBuddy Code 的 Open VSX 下载慢，可以在 VS Code 扩展市场页面下载对应 `.vsix`，再用“从 VSIX 安装 / Install from VSIX”本地安装。
4. **初始化 Zephyr 工作区并编译一次**（按 `README.md` 第 3.2～3.4 节）。本工程是自包含工作区：`.west/`、`manifest/`、`zephyr/`、`modules/` 都在 `zephy_pro/` 内，初始化命令是 `cd zephy_pro && west init -l manifest && west update`；确保 `build/compile_commands.json` 已生成。
5. **重载窗口**（如果 IDE 已打开则执行 **clangd: Restart language server**），打开 `app/src/main.c`，按 `F12` 验证宏定义跳转。

## 6. 说明与限制

- 本工程所有内容都在 `zephy_pro/` 内：`.west/`、`manifest/west.yml`、`manifest/zephyr/module.yml`、`zephyr/`、`modules/`、`app/`、`boards/`。`.vscode/settings.json` 中 Devicetree LSP 的路径按这个自包含布局编写（`zephyr/...`、`modules/...`），不需要改路径。
- `.vscode/settings.json` 的 `files.watcherExclude` 排除了 `build/**`；即使如此，clangd 自身会读取 `.clangd` 中的编译数据库路径，重启 clangd 后即可正常解析。
- CMake Tools 的 `cmake.configureOnOpen`、`cmake.automaticReconfigure`、`cmake.configureOnEdit` 已设为 `false`，构建统一用 `west build`，避免两套构建系统互相覆盖 `build/`。
- Cortex-Debug 已安装并带齐依赖，但本工程暂未添加图形化调试用的 `.vscode/launch.json`；命令行调试用 `west debug`。
- 插件版本记录时间为 2026-12-22；换机时若 IDE 提示版本不兼容，安装市场里的最新稳定版即可。
