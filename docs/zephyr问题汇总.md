# Zephyr 问题汇总（STM32F429ZGT6 / WorkBuddy Code）

本文记录搭建、编译、烧录、Kconfig 配置和 IDE 宏跳转过程中实际遇到的问题与解决办法，作为后续排错和换机参考。

- 记录时间：2026-12-22
- 主机：macOS arm64
- Zephyr：v4.5.1（`west.yml` 固定版本）
- 编译器：Arm GNU Toolchain 14.3.Rel1
- 编辑器：WorkBuddy Code CN 5.1.0（VS Code 1.122.1 内核）
- 工程目录：`/Users/szl/myProj/zephy_pro`

## 目录

1. [West 与工作区](#1-west-与工作区)
2. [Python、编译工具链与构建](#2-python编译工具链与构建)
3. [ST-Link 烧录](#3-st-link-烧录)
4. [Kconfig 配置](#4-kconfig-配置)
5. [IDE 插件与宏定义跳转](#5-ide-插件与宏定义跳转)
6. [硬件与板级配置](#6-硬件与板级配置)
7. [延伸问题：RTOS 与多任务、Windows](#7-延伸问题rtos-与多任务windows)
8. [快速自检清单](#8-快速自检清单)

---

## 1. West 与工作区

### 1.1 `west: command not found`

**现象**

```text
zsh: command not found: west
```

**原因**：没有激活安装了 west 的 Python 虚拟环境。

**解决**

```bash
source ~/zephyr-venv/bin/activate
west --version
```

退出虚拟环境使用 `deactivate`（不是 `source deactivate`）。退出后提示符前面的 `(zephyr-venv)` 会消失。

### 1.2 所有文件如何在 `zephy_pro` 目录内自包含

**最初方案（已废弃）**：把 `zephy_pro` 当作 manifest 仓库、放在父目录 `/Users/szl/myProj` 的工作区里，结果 `.west/`、`zephyr/`、`modules/` 都生成在工程目录外。

**最终方案**：`zephy_pro/` 本身就是 West 工作区根目录，manifest 仓库放到 `manifest/` 子目录：

```text
zephy_pro/
├── .west/                          # west init 生成（不提交）
├── manifest/
│   ├── west.yml                    # manifest 文件
│   └── zephyr/module.yml           # 模块入口，board_root = ..（让 boards/ 被发现）
├── zephyr/                         # Zephyr v4.5.1 源码（west update 拉取，不提交）
├── modules/                        # cmsis_6、hal_stm32（west update 拉取，不提交）
├── app/
├── boards/
├── build/                          # 编译生成（不提交）
├── docs/
├── .vscode/、.clangd
└── README.md
```

**为什么要把 manifest 放进 `manifest/` 子目录**：

- `west init -l <目录>` 会在该目录的**上一级**创建 `.west/`。因此 `west init -l manifest` 会把 `.west/` 建在 `zephy_pro/` 里。
- 如果直接把 `west.yml` 放在 `zephy_pro/` 根目录并手动把 manifest 路径设为 `.`，Zephyr 的模块扫描会把 `.` 当成外部模块去读 `zephyr/module.yml`，触发 `recursive 'source' of 'Kconfig.zephyr'`。使用 `manifest/` 子目录可以避开这个冲突。
- 只有 `manifest/zephyr/module.yml` 指向 `board_root: ..`，所以 `west boards | grep stm32f429zg_custom` 能正常列出板子。

**新机器从零初始化**

```bash
cd <你的路径>/zephy_pro
source ~/zephyr-venv/bin/activate
west init -l manifest
west update --narrow -o=--depth=1
west build -p always -b stm32f429zg_custom app
```

已有 `.west/` 时不要再次执行 `west init`。`.west/config` 中保存的是相对路径：

```ini
[manifest]
path = manifest
file = west.yml

[zephyr]
base = zephyr
```

整个 `zephy_pro/` 移动位置后仍可使用。

### 1.3 `west update` 网络卡住或报 HTTP2 / Empty reply

**现象**

```text
fatal: unable to access 'https://github.com/zephyrproject-rtos/zephyr/': Error in the HTTP2 framing layer
fatal: unable to access 'https://github.com/zephyrproject-rtos/zephyr/': Empty reply from server
```

或者 `fetching, need revision v4.5.1` 长时间没有进展、pack 文件停在几百 KB。

**原因**：GitHub 网络链路抖动或传输停滞。

**解决**：重新执行 `west update --narrow -o=--depth=1` 通常即可；可以加上低速超时配置，让卡住的连接尽快失败：

```bash
export GIT_CONFIG_COUNT=2
export GIT_CONFIG_KEY_0=http.lowSpeedLimit GIT_CONFIG_VALUE_0=1000
export GIT_CONFIG_KEY_1=http.lowSpeedTime GIT_CONFIG_VALUE_1=25
west update --narrow -o=--depth=1
```

本机最终通过重试成功拉取了 `zephyr`、`cmsis_6`、`hal_stm32`。成功后可执行 `west list` 确认四个项目：`manifest`、`zephyr`、`cmsis_6`、`hal_stm32`。

---

## 2. Python、编译工具链与构建

### 2.1 Python 3.14 下 `ModuleNotFoundError: No module named 'imp'`

**现象**：`west` 或 Kconfig 相关脚本启动时报 `imp` 模块不存在。

**原因**：Zephyr 使用的 `pykwalify` 仍会 `import imp`，而 Python 3.14 已移除 `imp` 模块。

**解决**：

- 推荐换机时使用 **Python 3.12 或 3.13** 创建虚拟环境；Zephyr 官方也强烈推荐 3.12。
- 当前机器的 `~/zephyr-venv` 使用 Python 3.14，额外在 `site-packages` 中放了一个极简 `imp.py` 兼容模块（只实现 `pykwalify` 用到的 `load_source`），所以当前环境可以正常构建。换机按正常 3.12 安装即可，不需要复制这个兼容文件。

### 2.2 `ninja` 不在 `PATH` 导致 CMake 配置失败

**现象**

```text
CMake Error: CMake was unable to find a build program corresponding to "Ninja".
```

**原因**：本机 Ninja 只存在于 `~/.espressif/tools/ninja/1.12.1/ninja`，不在 `PATH` 中。

**解决**：已建立软链接：

```bash
ln -sf ~/.espressif/tools/ninja/1.12.1/ninja /opt/homebrew/bin/ninja
ninja --version
```

其他机器可执行 `brew install ninja`（macOS）或 `sudo apt install ninja-build`（Ubuntu）。

### 2.3 编译环境变量（使用 Arm GNU Toolchain 时）

使用 Zephyr SDK 时不需要设置；使用本机 Arm GNU Toolchain（`/usr/local/arm/gcc-arm/bin/arm-none-eabi-`）时，每个新终端需要：

```bash
export ZEPHYR_TOOLCHAIN_VARIANT=cross-compile
export CROSS_COMPILE=/usr/local/arm/gcc-arm/bin/arm-none-eabi-
```

**标准编译流程**

```bash
cd /Users/szl/myProj/zephy_pro
source ~/zephyr-venv/bin/activate
export ZEPHYR_TOOLCHAIN_VARIANT=cross-compile
export CROSS_COMPILE=/usr/local/arm/gcc-arm/bin/arm-none-eabi-
west build -p always -b stm32f429zg_custom app
```

**实测结果**：`FLASH 30428 B / 1 MB (2.90%)`，`RAM 8128 B / 192 KB (4.13%)`。产物在 `build/zephyr/`：`zephyr.elf`、`zephyr.bin`、`zephyr.hex`。

> 只改 C 代码可用增量编译 `west build`；修改 `prj.conf`、设备树或切换配置后使用 `west build -p always -b stm32f429zg_custom app`。

### 2.4 找不到板子 `stm32f429zg_custom`

检查三件事：

```bash
cd /Users/szl/myProj/zephy_pro
source ~/zephyr-venv/bin/activate
west list                                  # 应看到 manifest、zephyr、cmsis_6、hal_stm32
west boards | grep stm32f429zg_custom      # 应由 manifest/zephyr/module.yml 的 board_root 发现
```

如果 `.west/`、`zephyr/`、`modules/` 缺失，在当前目录重新执行：

```bash
west init -l manifest
west update --narrow -o=--depth=1
```

---

## 3. ST-Link 烧录

### 3.1 只有 ST-Link 时如何下载

工程默认 runner 就是 **OpenOCD + ST-Link（SWD）**，不需要 J-Link 或 STM32CubeProgrammer：

```bash
cd /Users/szl/myProj/zephy_pro
source ~/zephyr-venv/bin/activate
export ZEPHYR_TOOLCHAIN_VARIANT=cross-compile
export CROSS_COMPILE=/usr/local/arm/gcc-arm/bin/arm-none-eabi-
west flash
```

等价于 `west flash --runner openocd`；调试用 `west debug`。default runner 在 `boards/others/stm32f429zg_custom/board.cmake` 中配置，OpenOCD 配置在 `support/openocd.cfg` 中。

### 3.2 接线

| ST-Link | STM32F429ZGT6 | 说明 |
| --- | --- | --- |
| SWDIO | PA13 | 必须 |
| SWCLK | PA14 | 必须 |
| GND | GND | 必须共地 |
| 3.3V | 3V3 | 目标板未供电时接；目标板已独立供电时不要接，避免电源冲突 |
| NRST | NRST | 可选；默认软件复位，不接也可以下载 |

`BOOT0` 接 `GND`，目标板上电后再烧录。

`support/openocd.cfg` 使用 `reset_config none`（软件复位），因此四线即可。如果接了 NRST 并想用硬件复位，改成 `reset_config srst_only`。

### 3.3 下载前检查是否能识别芯片

```bash
openocd -f interface/stlink.cfg -c "transport select hla_swd" \
        -f target/stm32f4x.cfg -c "init; shutdown"
```

能识别到 `STM32F4xx` 和芯片 ID 就说明 SWD 接线和供电正常。若失败，检查接线、供电、`BOOT0`，以及 Linux 下的 USB 权限/udev 规则。

### 3.4 在 Windows 上使用 ST-Link

- `west build`、`west flash` 命令和工程文件相同，但要在 PowerShell 中激活虚拟环境：`& "$env:USERPROFILE\zephyr-venv\Scripts\Activate.ps1"`；环境变量用 `$env:XXX = "yyy"`。
- 工具链推荐 `west sdk install` 安装 Zephyr SDK，无需设置 `CROSS_COMPILE`。
- OpenOCD 可从 Zephyr SDK 获取，或下载 Windows 版 OpenOCD 后把 `bin` 加入 `PATH`。
- 如果 OpenOCD 打不开 ST-Link，用 Zadig 给 ST-Link 安装 WinUSB 驱动（换成 WinUSB 后 STM32CubeProgrammer 可能识别不到 ST-Link）。

### 3.5 实机验证状态

`west flash` 和听音尚未在实物板上验证（开发环境未连接 ST-Link）；需要接上板子后执行并确认蜂鸣器响。

---

## 4. Kconfig 配置

### 4.1 `sudo ./Kconfig` 或 `./Kconfig` 报错

**现象**

```text
zsh: command not found: Kconfig
zsh: permission denied: ./Kconfig
sudo: ./Kconfig: command not found
```

**原因**：`Kconfig` 是配置定义文本文件，不是可执行程序。不能直接运行，也不需要 `sudo`。

**正确做法**：使用 `menuconfig` 或直接编辑 `app/prj.conf`：

```bash
cd /Users/szl/myProj/zephy_pro
source ~/zephyr-venv/bin/activate
export ZEPHYR_TOOLCHAIN_VARIANT=cross-compile
export CROSS_COMPILE=/usr/local/arm/gcc-arm/bin/arm-none-eabi-
west build -t menuconfig
```

操作：`/` 搜索，方向键移动，回车进入子菜单，空格切换 `y/n`，`?` 查看帮助和依赖，`Q` 退出保存。构建、烧录都不需要 `sudo`。

### 4.2 `menuconfig` 打开的是哪个文件

menuconfig 不是打开单个文件，而是加载整个 Kconfig 树和当前生效的 `.config`。本工程的入口在 `build/build.ninja` 中可见：

```text
python zephyr/scripts/kconfig/menuconfig.py zephy_pro/app/Kconfig
KCONFIG_CONFIG=zephy_pro/build/zephyr/.config
```

- **菜单定义来源**：`app/Kconfig`（入口，source `Kconfig.zephyr`）、`zephyr/Kconfig` 及其子 Kconfig、`manifest/zephyr/module.yml` 指向的模块 Kconfig、`modules/hal/...` 的 Kconfig、`build/Kconfig/Kconfig.dts`（设备树自动生成）、板级 Kconfig。
- **配置值来源**：板级 `stm32f429zg_custom_defconfig`、`app/prj.conf`、Kconfig 默认值和依赖，合并到 `build/zephyr/.config`。
- menuconfig 保存时只写 `build/zephyr/.config`，**不会回写 `app/prj.conf`**。

### 4.3 如何永久保存配置

把需要的配置写入 `app/prj.conf`，例如：

```ini
CONFIG_BUZZER=y
CONFIG_LOG=y
CONFIG_THREAD_NAME=y
```

然后重新构建：

```bash
west build -p always -b stm32f429zg_custom app
grep CONFIG_THREAD_NAME build/zephyr/.config
```

`CONFIG_BUZZER_GPIO=y` 由设备树里的 `gpio-buzzer` 节点自动选中，不需要手写；以后换成 `pwm-buzzer` 节点会自动切换后端。

### 4.4 menuconfig 界面能否自定义

- **菜单内容可以自定义**：在 `app/Kconfig` 中用 `menu "My Application" ... endmenu`、`config APP_XXX`、`bool/int`、`default`、`range`、`depends on`、`help` 定义自己的菜单和配置项。重新构建后再打开 menuconfig 即可看到。
- **终端界面外观（布局/配色/主题）不可自定义**：它是 Zephyr 自带的 `menuconfig.py`（ncurses 界面），只随终端字体和窗口大小变化；`west build -t guiconfig` 是 Tkinter 图形版，样式同样固定。
- 不要修改 `zephyr/` 目录下的上游 Kconfig（`west update` 会覆盖），自己的选项放在 `app/Kconfig` 或 `manifest/` 模块入口中。

---

## 5. IDE 插件与宏定义跳转

### 5.1 最初没有宏定义跳转的原因

WorkBuddy Code 用户扩展目录（`~/.codebuddycn/extensions`）原本是空的，只有基础语法高亮，没有 C/C++ 语言服务器。已安装 16 个扩展，核心是：

- `llvm-vs-code-extensions.vscode-clangd`：C/C++ 补全、诊断、函数与宏定义跳转；
- 其他：better-cpp-syntax、CMake Tools、twxs.cmake、YAML、Cortex-Debug 及 4 个 mcu-debug 依赖、ARM 汇编、链接脚本、DTS LSP、EditorConfig、Error Lens、Git Graph。

完整 ID/版本/换机恢复步骤见 [`docs/ide-setup.md`](ide-setup.md)。没有安装 `ms-vscode.cpptools`，也不需要它。

> WorkBuddy Code 使用 Open VSX 作为扩展市场，本机下载扩展包很慢；当时改用 VS Code 市场 CDN 下载 `.vsix`，再用 `buddycn --install-extension <xxx.vsix>` 本地安装。换机时如果 Open VSX 正常则直接在 IDE 中安装即可。

### 5.2 编译成功但 `main.c` 仍然红波浪线、找不到定义

**现象**

```text
Call to undeclared function 'DEVICE_DT_GET'
Use of undeclared identifier 'true'
Call to undeclared function 'buzzer_beep' / 'k_sleep' / 'LOG_ERR' ...
```

**原因**：IDE 里的 clangd 在 `build/compile_commands.json` 生成**之前**就已经启动，之后一直使用 fallback 参数，没有自动重新加载编译数据库。clangd 日志中可以看到：

```text
Failed to find compilation database for .../app/src/main.c
ASTWorker building file .../app/src/main.c version 1 with command clangd fallback
```

**解决**：在 IDE 中按 `Cmd+Shift+P` 执行：

```text
clangd: Restart language server
```

或者执行 `Developer: Reload Window` / 关闭后重新打开工程。重启后“输出”面板的 `clangd` 日志应出现：

```text
Loaded compilation database from /Users/szl/myProj/zephy_pro/build/compile_commands.json
```

之后红波浪线消失，`DEVICE_DT_GET`、`K_MSEC`、`DT_ALIAS` 等都可以 `F12` 跳转（实测 0 errors，分别跳到 `device.h`、`kernel.h`、`devicetree.h`）。

> 本次还发生过工作区从父目录迁入 `zephy_pro` 自包含布局的情况：迁移后必须重新编译生成新的 `compile_commands.json`，并再次重启 clangd。新数据库中的路径已变为 `zephy_pro/zephyr/...`。

### 5.3 宏跳转相关的项目配置

| 文件 | 作用 |
| --- | --- |
| `app/CMakeLists.txt` | `set(CMAKE_EXPORT_COMPILE_COMMANDS ON)`，生成 `build/compile_commands.json` |
| `.clangd` | `CompilationDatabase: build`；并移除 GCC 专用参数 `-mfp16-format=ieee`、`-fno-reorder-functions`（否则 clangd 报 2 个 driver errors） |
| `.vscode/settings.json` | clangd 参数、关闭 CMake Tools 自动 configure、Devicetree LSP 路径（`zephyr/...`、`modules/...`） |
| `.vscode/extensions.json` | 16 个推荐扩展，换机时 IDE 自动提示安装 |

`clangd` 是独立工具：macOS Xcode CLT 自带 `/usr/bin/clangd`；其他系统需安装 clangd，或让 clangd 插件首次启动时提示下载。

---

## 6. 硬件与板级配置

### 6.1 有源蜂鸣器改为低电平有效（PC1）

板级文件 `boards/others/stm32f429zg_custom/stm32f429zg_custom.dts`：

```dts
buzzer0: buzzer {
	compatible = "gpio-buzzer";
	gpios = <&gpioc 1 GPIO_ACTIVE_LOW>; /* PC1：低电平响 */
	status = "okay";
};
```

- 静默时 PC1 输出高电平，鸣叫时输出低电平；`buzzer_beep()` 等 API 无需修改。
- 如果换成高电平触发模块，把 `GPIO_ACTIVE_LOW` 改回 `GPIO_ACTIVE_HIGH`。
- 编译后等价配置：`CONFIG_BUZZER=y`、`CONFIG_BUZZER_GPIO=y`。

### 6.2 8 MHz 外部晶振 + PLL 分频到 168 MHz

默认板级时钟已改为 HSE 8 MHz（无源晶振接 `OSC_IN/OSC_OUT`）：

| 环节 | 配置 | 结果 |
| --- | --- | --- |
| HSE | `clock-frequency = <DT_FREQ_M(8)>` | 8 MHz |
| PLL M | `div-m = <8>` | 1 MHz |
| PLL N | `mul-n = <336>` | VCO 336 MHz |
| PLL P | `div-p = <2>` | SYSCLK 168 MHz |
| PLL Q | `div-q = <7>` | 48 MHz |
| AHB | `ahb-prescaler = <1>` | 168 MHz |
| APB1 | `apb1-prescaler = <4>` | 42 MHz |
| APB2 | `apb2-prescaler = <2>` | 84 MHz |

同时 `&clk_hsi { status = "disabled"; };`、`&pll { clocks = <&clk_hse>; };`。

**烧录后完全无反应 / 串口无输出**：先检查 HSE 是否起振。如果 HSE 没起振，MCU 会卡在时钟初始化：

- 无源晶振：确认接在 `OSC_IN/OSC_OUT` 并有负载电容；
- 外部有源时钟输入（从 `OSC_IN` 输入）：在 `&clk_hse` 中加 `hse-bypass;`；
- 板上没有外部晶振：在 overlay 中关闭 HSE、启用 HSI，并把 PLL 改为 `mul-n = <168>`、`clocks = <&clk_hsi>`。

### 6.3 无源蜂鸣器（PWM）说明

PC1 没有定时器复用功能，不能直接输出 PWM；无源蜂鸣器需换到定时器引脚（如 `PD12/TIM4_CH1`），把 `buzzer0` 节点改为 `pwm-buzzer` 并使用 `pwms` 属性。具体 overlay 见 `README.md` 5.2 节，应用代码不需要修改。

---

## 7. 延伸问题：RTOS 与多任务、Windows

### 7.1 为什么 RTOS 工程里还有 `while (1)` 主循环

Zephyr 是运行在 MCU 上的 RTOS；`main()` 只是内核创建的 **main 线程**入口，不是整个系统。当前演示只有一个周期任务，写成 `while (1) + k_sleep()` 最简单；`k_sleep()` 会阻塞让出 CPU，调度器继续运行其他线程、工作队列和中断。蜂鸣器驱动内部也使用了 `k_work_delayable` 和 `k_mutex`。`main()` 直接 `return 0` 也是允许的，内核会继续运行其他线程。

### 7.2 后续如何添加任务

| 需求 | 推荐机制 |
| --- | --- |
| 独立周期任务 | `K_THREAD_DEFINE()` 静态线程或 `k_thread_create()` |
| 短小异步/延时处理 | `k_work_delayable` 或自定义 work queue |
| 中断通知线程 | `k_sem_give()`、`k_msgq_put()`，ISR 中不要阻塞 |
| 任务间传请求 | `k_msgq` / `k_fifo` / `k_sem` |
| 共享数据 | `k_mutex` |
| 共享蜂鸣器 | 单一“蜂鸣器服务线程”独占硬件，其他任务通过 `k_msgq` 发请求 |

多个任务同时调用蜂鸣器 API 时驱动内部有互斥保护，但为了让提示音模式和优先级可控，推荐由服务线程统一调用 `buzzer_beep()`/`buzzer_stop()`。线程中必须用 `k_sleep()`、`k_msgq_get(..., K_FOREVER)` 等阻塞等待，不要忙等。

### 7.3 Windows 与 macOS 的差异

- 工程代码和 `west build` / `west flash` 命令相同。
- Windows 使用 PowerShell：激活虚拟环境 `.venv\Scripts\Activate.ps1`；环境变量用 `$env:NAME = "value"`。
- Windows 推荐直接安装 Zephyr SDK（`west sdk install`），不需要配置 `CROSS_COMPILE`。
- 见 3.4 节关于 Windows 下 OpenOCD 和 ST-Link 驱动的注意事项。

---

## 8. 快速自检清单

```bash
cd /Users/szl/myProj/zephy_pro
source ~/zephyr-venv/bin/activate
export ZEPHYR_TOOLCHAIN_VARIANT=cross-compile
export CROSS_COMPILE=/usr/local/arm/gcc-arm/bin/arm-none-eabi-

pwd
ls -la                       # 应有 .west/ manifest/ zephyr/ modules/ app/ boards/ .clangd
west list                    # 应有 manifest、zephyr、cmsis_6、hal_stm32
west boards | grep stm32f429zg_custom
west build -p always -b stm32f429zg_custom app
ls -l build/compile_commands.json build/zephyr/zephyr.elf
/usr/bin/clangd --check=app/src/main.c | grep 'All checks completed'
which openocd                # 本机应为 /opt/homebrew/bin/openocd
```

然后在 IDE 中执行 `clangd: Restart language server`，再验证 `F12` 宏跳转。
