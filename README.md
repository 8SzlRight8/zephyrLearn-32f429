# STM32F429ZGT6 Zephyr 蜂鸣器工程说明

这是一个基于 **Zephyr v4.5.1** 的 STM32F429ZGT6 自定义板工程。工程启动后通过 **PC1** 驱动蜂鸣器周期性鸣叫，并按“板级定义（硬件）— Zephyr 驱动/API — 应用逻辑”分层组织，便于继续添加外设、替换蜂鸣器类型或新增应用。

- 板级名称：`stm32f429zg_custom`
- 蜂鸣器：`PC1`，GPIO 有源蜂鸣器，**低电平响**
- 运行现象：启动后立即响 `120 ms`，之后每 `1500 ms` 响一次（每次 `120 ms`）
- 系统时钟：外部 **8 MHz 晶振（HSE）** 经 PLL 分频到 `168 MHz`；AHB 1 分频、APB1 4 分频、APB2 2 分频
- 下载方式：**ST-Link + OpenOCD（SWD）**，`west flash` 一条命令即可，不需要 J-Link 或 STM32CubeProgrammer

---

## 1. 硬件与软件约定

由于没有具体原理图，工程按下面的常见接法编写。若实际电路不同，按表中“修改位置”调整即可。

| 项目 | 约定 | 修改位置 |
| --- | --- | --- |
| MCU | STM32F429ZGT6：Cortex-M4F，1 MB Flash，192 KB SRAM，64 KB CCM | `boards/others/stm32f429zg_custom/stm32f429zg_custom.dts` |
| 蜂鸣器 | 有源蜂鸣器（或带三极管/MOS 驱动的蜂鸣器模块）；信号接 `PC1`；**低电平响**（静默时 PC1 为高电平） | 同上，`buzzer0` 节点 |
| 系统时钟 | 外部 8 MHz 晶振接 `OSC_IN/OSC_OUT`；PLL：`M=8, N=336, P=2` → `168 MHz`；AHB 1 分频 = 168 MHz、APB1 4 分频 = 42 MHz、APB2 2 分频 = 84 MHz；PLLQ 7 分频 = 48 MHz | 同上，`&clk_hse`、`&pll`、`&rcc` |
| 日志串口 | USART1：`PA9` = TX，`PA10` = RX，115200 8N1；只用于输出日志，不接不影响蜂鸣器 | 同上，`&usart1` |
| 烧录调试 | ST-Link SWD 接线：`SWDIO`→`PA13`、`SWCLK`→`PA14`、`GND`→`GND`、`3.3V`→`3V3`；`NRST` 可不接（默认软件复位） | `board.cmake`、`support/openocd.cfg` |

接线与器件注意事项：

1. **PC1 是普通 GPIO 输出**，只能让“有源蜂鸣器”（内置振荡器，通电即响）持续发声。无源蜂鸣器需要 PWM 方波驱动，需要换到带定时器功能的引脚，见 [5.2 节](#52-无源蜂鸣器使用-pwm-后端)。
2. 当前配置为**低电平有效**：`PC1 = 0` 时蜂鸣器响，`PC1 = 1` 时静默。不要用 MCU 引脚直接驱动超过引脚电流能力的蜂鸣器；推荐 `PC1 → 三极管/MOS 管`，蜂鸣器由独立电源供电，并与 MCU **共地**。
3. 如果实际模块是**高电平触发**，把设备树中的 `GPIO_ACTIVE_LOW` 改成 `GPIO_ACTIVE_HIGH` 即可，应用代码不用改。
4. 默认使用**外部 8 MHz 无源晶振**（晶振接在 `OSC_IN/OSC_OUT`，并按晶振要求接负载电容）。如果板上是从 `OSC_IN` 输入的 8 MHz 有源时钟信号，需要在 `&clk_hse` 中加 `hse-bypass;`；如果板子没有晶振，可改回内部 HSI，见 [5.3 节](#53-系统时钟配置默认-8-mhz-hse)。

---

## 2. 工程结构

```text
zephy_pro/                              # 工作区根目录 + 工程根目录（全部内容都在这里）
├── .west/                              # West 工作区元数据（west init 生成，不提交）
├── manifest/
│   ├── west.yml                        # West manifest：固定 Zephyr v4.5.1，只拉取所需模块
│   └── zephyr/module.yml               # 把本工程注册为 Zephyr 模块，暴露 board_root = ..
├── zephyr/                             # Zephyr v4.5.1 源码（west update 拉取，不提交）
├── modules/                            # cmsis_6、hal_stm32（west update 拉取，不提交）
├── boards/
│   └── others/stm32f429zg_custom/
│       ├── board.yml                     # 板名、厂商、SoC（stm32f429xx）
│       ├── Kconfig.stm32f429zg_custom    # 选择 SOC_STM32F429XX
│       ├── stm32f429zg_custom_defconfig  # 板级默认配置（MPU、GPIO、USART1 console 等）
│       ├── stm32f429zg_custom.dts        # 硬件描述：时钟、内存、PC1 蜂鸣器、USART1
│       ├── stm32f429zg_custom.yaml       # 板级元数据（Flash/RAM 大小、支持特性）
│       ├── board.cmake                   # west flash/debug 的 runner 配置
│       └── support/openocd.cfg           # ST-Link + OpenOCD 配置
├── app/
│   ├── CMakeLists.txt                    # 应用构建入口
│   ├── Kconfig                           # 应用日志模块配置
│   ├── prj.conf                          # 应用 Kconfig：CONFIG_BUZZER=y、CONFIG_LOG=y
│   └── src/main.c                        # 周期性蜂鸣器示例
├── docs/
│   ├── ide-setup.md                      # IDE 插件与换机恢复清单
│   └── zephyr问题汇总.md                  # 搭建/编译/烧录/Kconfig/IDE 踩坑记录
├── .vscode/、.clangd                     # clangd 宏跳转与推荐扩展配置
├── build/                                # 编译产物（生成，不提交）
└── README.md                             # 本说明文档
```

所有工程文件、Zephyr 源码和模块都在 `zephy_pro/` 内，只有 Python 虚拟环境 `~/zephyr-venv` 放在用户目录。`zephyr/`、`modules/` 由 `west update` 拉取，已在 `.gitignore` 中忽略；`manifest/west.yml` 是 manifest 文件。

### 设计思路：为什么便于扩展

```text
app/src/main.c
   │  只调用 Zephyr 标准 buzzer API + 设备树别名 buzzer0
   ▼
Zephyr buzzer 驱动类（CONFIG_BUZZER）
   ├── gpio-buzzer  →  有源蜂鸣器，PC1 输出开关电平（当前配置）
   └── pwm-buzzer   →  无源蜂鸣器，PWM 输出频率/占空比（后续可切换）
   ▼
boards/others/stm32f429zg_custom/stm32f429zg_custom.dts
```

- **应用不直接操作 PC1**：`main.c` 只用 `DT_ALIAS(buzzer0)` 和 `buzzer_beep()` 等通用 API，不关心引脚和驱动类型。
- **驱动用 Zephyr 自带的**：蜂鸣器驱动由 Zephyr 4.5 的 buzzer 子系统提供，工程不重复造轮子。
- **板级和业务分离**：引脚、时钟、串口在板级 DTS/defconfig 中；应用配置在 `app/prj.conf`；应用专属的设备树改动放在 `app/boards/stm32f429zg_custom.overlay`。
- **后端自动选择**：`app/prj.conf` 只打开 `CONFIG_BUZZER=y`，GPIO 还是 PWM 后端由设备树节点自动决定。

---

## 3. 快速开始

以下命令以当前机器路径为例：**工作区根目录和项目目录都是 `/Users/szl/myProj/zephy_pro`**。其他机器请替换为实际路径。

### 3.1 环境要求

| 组件 | 要求 | 说明 |
| --- | --- | --- |
| Git / CMake / Ninja / dtc | CMake ≥ 3.28，dtc ≥ 1.4.6 | 按 [Zephyr Getting Started](https://docs.zephyrproject.org/4.5.1/develop/getting_started/index.html) 安装，macOS 可用 Homebrew 安装 `ninja`、`dtc` |
| Python | **推荐 3.12 或 3.13** | Zephyr 4.5.1 最低要求 3.12；Python 3.14 下 `pykwalify` 可能报 `No module named 'imp'`，见 [常见问题](#7-常见问题) |
| West | 1.x | 安装在 Python 虚拟环境中 |
| Zephyr | **v4.5.1** | 由 `manifest/west.yml` 自动拉取；buzzer 驱动类从 Zephyr 4.5 开始提供，不要降级 Zephyr |
| ARM 工具链 | Zephyr SDK，或 Arm GNU Toolchain | 本工程已用 Arm GNU Toolchain 14.3.Rel1 实测编译，也支持 Zephyr SDK |

### 3.2 创建虚拟环境并初始化工作区

`zephy_pro/` 本身就是自包含的 West 工作区根目录：`.west/`、`zephyr/`、`modules/` 都在它里面，manifest 仓库位于 `manifest/` 子目录。因此 `west init -l manifest` 会把 `.west/` 建在 `zephy_pro/` 下，而不是上级目录。

> 本机当前已经完成初始化、拉取和编译，只需在每个新终端激活虚拟环境并设置工具链即可（见下方）。以下初始化步骤用于换机器或 `.west`、`zephyr/`、`modules/` 丢失时重建。

```bash
# 1. 安装 west（建议使用 Python 3.12/3.13 创建虚拟环境）
#    如果系统没有 python3.12，macOS 可先执行：brew install python@3.12
python3.12 -m venv ~/zephyr-venv
source ~/zephyr-venv/bin/activate
pip install west

# 2. 在工程根目录初始化工作区（已有 .west 时跳过）
cd /Users/szl/myProj/zephy_pro
west init -l manifest

# 3. 拉取 Zephyr v4.5.1、cmsis_6、hal_stm32 到 zephy_pro/{zephyr,modules}
#    --narrow -o=--depth=1 是可选的浅拉取，用于加快速度；失败时去掉这两个参数重试
west update --narrow -o=--depth=1

# 4. 安装与当前 Zephyr 版本匹配的 Python 依赖
west packages pip --install
```

执行后所有内容都在 `zephy_pro/` 内：

```text
/Users/szl/myProj/zephy_pro/
├── .west/              # West 工作区元数据（west init -l manifest 生成）
├── manifest/west.yml   # manifest 仓库（源文件，随工程提交）
├── zephyr/             # Zephyr v4.5.1 源码（west update 拉取）
└── modules/            # cmsis_6、hal_stm32（west update 拉取）
```

> `.west/config` 中用的是相对路径（`path = manifest`、`base = zephyr`），整个 `zephy_pro/` 目录移动到别处仍可使用。如果 `.west` 丢失，在 `zephy_pro/` 下重新执行 `west init -l manifest` 和 `west update` 即可（`zephyr/`、`modules/` 已存在时不会重复下载）。

每个新终端都要先激活虚拟环境（退出用 `deactivate`）：

```bash
source ~/zephyr-venv/bin/activate
```

### 3.3 准备 ARM 工具链

**方式 A：Zephyr SDK（官方推荐）**

```bash
cd /Users/szl/myProj/zephy_pro/zephyr
west sdk install
```

安装时如只想下载 ARM 工具链，可先查看 `west sdk install --help` 的精简参数。

**方式 B：使用本机已有的 Arm GNU Toolchain（无需下载 Zephyr SDK）**

本机实测路径为 `/usr/local/arm/gcc-arm/bin/arm-none-eabi-gcc`（14.3.Rel1）。未使用 Zephyr SDK 时，在编译前设置：

```bash
export ZEPHYR_TOOLCHAIN_VARIANT=cross-compile
export CROSS_COMPILE=/usr/local/arm/gcc-arm/bin/arm-none-eabi-
```

其他机器只需把 `CROSS_COMPILE` 改成自己工具链的 `arm-none-eabi-` 前缀路径。

### 3.4 编译

```bash
cd /Users/szl/myProj/zephy_pro
west build -p always -b stm32f429zg_custom app
```

- `-p always`：干净构建，首次编译或切换配置后推荐使用。
- 之后的增量编译直接运行 `west build`。
- 如提示找不到板子，确认当前目录在已完成 `west update` 的工作区内，并执行 `west boards | grep stm32f429zg_custom` 检查。

编译产物：

| 文件 | 说明 |
| --- | --- |
| `build/zephyr/zephyr.elf` | 带符号的 ELF，用于调试、烧录 |
| `build/zephyr/zephyr.bin` | 原始二进制镜像 |
| `build/zephyr/zephyr.hex` | Intel HEX 镜像 |

参考占用（实测）：Flash `30428 B / 1 MB (2.90%)`，RAM `8128 B / 192 KB (4.13%)`。

### 3.5 用 ST-Link 下载程序（默认方式）

本工程默认烧录 runner 就是 **OpenOCD + ST-Link（SWD）**，只需要 ST-Link 硬件和主机上的 OpenOCD，不需要 J-Link 或 STM32CubeProgrammer。

**第 1 步：安装 OpenOCD（只需一次）**

```bash
# macOS（本机已检测到 /opt/homebrew/bin/openocd 0.12.0，如已安装可跳过）
brew install openocd

# Ubuntu / Debian
sudo apt install openocd
```

确认安装成功：

```bash
openocd --version
```

- 已安装 Zephyr SDK 时，一般会自动使用 SDK 附带的 OpenOCD；如果 `west flash` 提示找不到 `openocd`，再按上面方式单独安装。
- Linux 下如果报 USB 权限不足（`Permission denied` / `unable to open ftdi device` 等），按 Zephyr 文档配置 ST-Link 的 udev 规则并重新插拔 ST-Link。

**第 2 步：连接 ST-Link 与目标板**

| ST-Link 引脚 | STM32F429ZGT6 引脚 | 是否必须 | 说明 |
| --- | --- | --- | --- |
| `SWDIO` | `PA13` | 必须 | SWD 数据线 |
| `SWCLK` | `PA14` | 必须 | SWD 时钟线 |
| `GND` | `GND` | 必须 | 与目标板共地 |
| `3.3V` | `3V3` | 视供电方式 | 目标板未供电时由 ST-Link 供电；若目标板已独立供电，只接 `GND`，不要再接 `3.3V`，避免两路电源冲突 |
| `NRST` | `NRST` | 可选 | 默认配置使用软件复位，不接 `NRST` 也能下载；若接了也可改用硬件复位（见下方说明） |

- `BOOT0` 接 `GND`（从主 Flash 启动），`BOOT1`/PB2 保持默认即可。
- 接线尽量短，杜邦线接触可靠；下载时目标板必须已上电。
- 可选：先用 OpenOCD 检查能否识别到芯片（不烧录，只扫描并退出）：

```bash
openocd -f interface/stlink.cfg -c "transport select hla_swd" \
        -f target/stm32f4x.cfg -c "init; shutdown"
```

正常会打印 `STLINK`、`STM32F4xx` 以及芯片 ID 等信息；如果这里就报错，先检查接线、供电和 `BOOT0`，不用急着改工程。

**第 3 步：编译并下载**

```bash
cd /Users/szl/myProj/zephy_pro
west build -p always -b stm32f429zg_custom app
west flash
```

- `west flash` 会先做增量编译，再通过 ST-Link 把 `build/zephyr/zephyr.elf` 烧录到 STM32F429ZGT6 内部 Flash，并复位运行。
- 默认 runner 已在 `board.cmake` 中设为 OpenOCD，所以直接 `west flash` 即可；等价写法是 `west flash --runner openocd`。
- 调试：`west debug`（或 `west debug --runner openocd`），使用 GDB + OpenOCD。
- 工程也保留了 `jlink`、`stm32cubeprogrammer` runner，只有使用对应调试器/工具时才需要。
- 如果接好了 `NRST` 且想用硬件复位，把 `boards/others/stm32f429zg_custom/support/openocd.cfg` 最后一行 `reset_config none` 改为 `reset_config srst_only`。

串口日志（可选）：USB-TTL 的 RXD 接 `PA9`、TXD 接 `PA10`、GND 与板子共地，串口参数 `115200 8N1`。不接串口不影响蜂鸣器工作。

### 3.6 预期现象

1. 上电后蜂鸣器立即响 `120 ms`。
2. 之后每隔 `1500 ms` 响一次，每次 `120 ms`（实际静音时间约 `1380 ms`）。
3. 串口输出类似日志（时间戳格式随配置略有差异）：

```text
*** Booting Zephyr OS build v4.5.1 ***
<inf> main: Buzzer demo started: 120 ms beep every 1500 ms
```

---

## 4. 修改蜂鸣器行为

### 4.1 修改响的时长和间隔

编辑 `app/src/main.c`：

```c
/* How long each beep lasts and how long to wait before the next one. */
#define BEEP_ON_MS       120U
#define BEEP_INTERVAL_MS 1500U
```

- `BEEP_ON_MS`：每次响的时长（毫秒）。
- `BEEP_INTERVAL_MS`：两次鸣叫起点之间的间隔（毫秒），应大于 `BEEP_ON_MS`。
- 修改后重新执行 `west build` 并 `west flash`。

### 4.2 使用蜂鸣器 API

应用包含 `<zephyr/drivers/buzzer.h>` 后可使用以下接口（都需要传入 `buzzer` 设备）：

| API | 作用 | 在 PC1 有源蜂鸣器上的效果 |
| --- | --- | --- |
| `buzzer_beep(dev, duration_ms)` | 播放默认提示音 | 打开 GPIO 并在 `duration_ms` 后自动关闭 |
| `buzzer_tone(dev, freq_hz, duration_ms)` | 播放指定频率 | 忽略 `freq_hz` 的具体值，非 0 即打开 GPIO，`duration_ms` 后自动关闭 |
| `buzzer_set_volume(dev, percent)` | 设置音量 0–100 | 0 静音；非 0 映射为唯一可听音量（有源蜂鸣器无模拟音量控制） |
| `buzzer_stop(dev)` | 立即停止 | 关闭 GPIO，可重复调用 |

- 当前蜂鸣器节点为 `GPIO_ACTIVE_LOW`，所以 API 里的“打开”对应 `PC1` 输出**低电平**，“关闭/静音”对应 `PC1` 输出**高电平**。
- `BUZZER_FREQ_REST`（0）表示静音。
- 使用 `BUZZER_DURATION_FOREVER` 可以一直响，直到调用 `buzzer_stop()` 或播放新的音调。
- 这些 API 都是**非阻塞**的：`buzzer_beep(dev, 120)` 立即返回，硬件在 120 ms 后由驱动自动关闭；需要等待时由应用自己 `k_sleep()`。
- 若想改为“响 2 秒后停”，可以把主循环改为：

```c
buzzer_beep(buzzer, 2000U);
k_sleep(K_SECONDS(5));
```

### 4.3 修改引脚或有效电平

在 `boards/others/stm32f429zg_custom/stm32f429zg_custom.dts` 中修改：

```dts
buzzer0: buzzer {
	compatible = "gpio-buzzer";
	gpios = <&gpioc 1 GPIO_ACTIVE_LOW>; /* PC1，低电平响 */
	status = "okay";
};
```

- 当前为低电平触发，即 `GPIO_ACTIVE_LOW`。
- 高电平触发：把 `GPIO_ACTIVE_LOW` 改为 `GPIO_ACTIVE_HIGH`。
- 换到其他引脚：例如 `PB0` 写成 `<&gpiob 0 GPIO_ACTIVE_LOW>`，同时确认 `&gpiob { status = "okay"; };`（大多数 GPIO 端口默认已启用，显式写出更清晰）。
- 如果是**应用专属**的引脚改动，建议不改板级 DTS，而是在 `app/boards/stm32f429zg_custom.overlay` 里覆盖：

```dts
&buzzer0 {
	gpios = <&gpioc 2 GPIO_ACTIVE_LOW>;
};
```

该 overlay 会在编译 `app` 且板子为 `stm32f429zg_custom` 时自动加载。

---

## 5. 扩展指南

### 5.1 新增一个 GPIO 外设（按键、LED 等）

1. 若属于板子固定硬件，在板级 DTS 中增加节点；若只是某个应用使用，在 `app/boards/stm32f429zg_custom.overlay` 中增加。
2. 在节点里写清楚 `compatible`、`gpios` 和有效电平，并在 `aliases` 中起别名（或直接用节点标签）。
3. 在 `app/prj.conf` 打开对应 Zephyr 子系统 Kconfig，例如 LED、按键或直接用 `CONFIG_GPIO=y`。
4. 应用中使用 `DEVICE_DT_GET(...)`、`GPIO_DT_SPEC_GET(...)` 或对应子系统 API。

示例（仅示意，按实际引脚修改）：

```dts
/ {
	aliases {
		led0 = &user_led;
	};

	user_led: user-led {
		compatible = "gpio-leds";
		gpios = <&gpiob 0 GPIO_ACTIVE_HIGH>;
	};
};
```

> 如果新外设占用了 `PA9/PA10`，需要同时处理 USART1 console：在 overlay 中禁用 `&usart1`，或把 `chosen` 里的 `zephyr,console` 改到其他串口。

### 5.2 无源蜂鸣器：使用 PWM 后端

PC1 在 STM32F429ZGT6 上**没有定时器复用功能**，不能直接输出 PWM。如果使用无源/压电蜂鸣器，需要：

1. 换到一个带定时器通道的引脚，例如 `PD12`（`TIM4_CH1`）。
2. 把 `buzzer0` 节点从 `gpio-buzzer` 改为 `pwm-buzzer`。
3. 应用代码 `main.c` **不用修改**；`app/prj.conf` 也无需改动（保留 `CONFIG_BUZZER=y` 即可，PWM 后端会自动启用）。

在 `app/boards/stm32f429zg_custom.overlay` 中写入：

```dts
#include <zephyr/dt-bindings/pwm/pwm.h>

&timers4 {
	status = "okay";

	pwm4: pwm {
		pinctrl-0 = <&tim4_ch1_pd12>;
		pinctrl-names = "default";
		status = "okay";
	};
};

&buzzer0 {
	compatible = "pwm-buzzer";
	pwms = <&pwm4 1 PWM_HZ(2700) PWM_POLARITY_NORMAL>;
	/delete-property/ gpios;
};
```

然后正常编译即可：

```bash
west build -p always -b stm32f429zg_custom app
```

说明：

- `PWM_HZ(2700)` 表示默认音调为 2700 Hz（常见压电片谐振频率），`buzzer_tone(dev, freq_hz, ms)` 可以在运行时改变频率。
- 该 overlay 已在临时工作区实际编译验证：生成的配置为 `CONFIG_BUZZER_PWM=y`、`CONFIG_PWM=y`，GPIO 后端不再启用。
- 接线同样建议经过三极管/MOS 管驱动；若实际驱动电路带反相，按硬件情况调整驱动或极性。

### 5.3 系统时钟配置（默认 8 MHz HSE）

板级 DTS `boards/others/stm32f429zg_custom/stm32f429zg_custom.dts` 默认已经配置为 **外部 8 MHz 晶振（HSE）**，时钟链路如下：

| 环节 | 配置 | 结果 |
| --- | --- | --- |
| HSE | `clock-frequency = <DT_FREQ_M(8)>` | 8 MHz |
| PLL 输入分频 M | `div-m = <8>` | 1 MHz |
| PLL 倍频 N | `mul-n = <336>` | VCO = 336 MHz |
| PLL 系统输出分频 P | `div-p = <2>` | SYSCLK = **168 MHz** |
| PLL48 输出分频 Q | `div-q = <7>` | 48 MHz |
| AHB 分频 | `ahb-prescaler = <1>` | HCLK = 168 MHz |
| APB1 分频 | `apb1-prescaler = <4>` | PCLK1 = 42 MHz |
| APB2 分频 | `apb2-prescaler = <2>` | PCLK2 = 84 MHz |

对应配置片段：

```dts
&clk_hsi {
	status = "disabled";
};

&clk_hse {
	clock-frequency = <DT_FREQ_M(8)>;
	status = "okay";
};

&pll {
	div-m = <8>;
	mul-n = <336>;
	div-p = <2>;
	div-q = <7>;
	clocks = <&clk_hse>;
	status = "okay";
};

&rcc {
	clocks = <&pll>;
	clock-frequency = <DT_FREQ_M(168)>;
	ahb-prescaler = <1>;
	apb1-prescaler = <4>;
	apb2-prescaler = <2>;
};
```

常见调整：

- **板上是 8 MHz 有源晶振/时钟源**（从 `OSC_IN` 输入，不是跨接在 `OSC_IN/OSC_OUT` 的无源晶振）：在 `&clk_hse` 中增加 `hse-bypass;`。
- **晶振是其他频率**：按 `SYSCLK = f_HSE / M × N / P` 调整，并保证 `f_HSE / M`、VCO 频率和 PLLQ 在芯片手册允许范围内。例如 25 MHz 晶振可使用 `clock-frequency = <DT_FREQ_M(25)>`、`div-m = <25>`、`mul-n = <336>`、`div-p = <2>`、`div-q = <7>`，结果仍为 168 MHz / 48 MHz。
- **板上没有外部晶振，改回内部 HSI 16 MHz**：在 `app/boards/stm32f429zg_custom.overlay` 中覆盖为：

```dts
&clk_hse {
	status = "disabled";
};

&clk_hsi {
	status = "okay";
};

&pll {
	div-m = <8>;
	mul-n = <168>;
	div-p = <2>;
	div-q = <7>;
	clocks = <&clk_hsi>;
};
```

- 默认的 8 MHz HSE 配置和 HSI 回退 overlay 都已在临时工作区编译验证，`CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC=168000000`。

### 5.4 新增一个应用

板级定义可以被多个应用共用。新建应用目录，例如 `apps/relay_demo/`，包含自己的 `CMakeLists.txt`、`prj.conf`、`Kconfig`、`src/main.c`，然后在工程目录执行：

```bash
west build -p always -b stm32f429zg_custom apps/relay_demo
```

应用专属的设备树改动放到 `apps/relay_demo/boards/stm32f429zg_custom.overlay`，不会影响原来的 `app/`。

### 5.5 添加自定义驱动或库

自包含工作区里，Zephyr 模块入口位于 `manifest/`：

- `manifest/zephyr/module.yml`：当前只设置 `board_root: ..`，让 `zephy_pro/boards/` 被 `west boards` 和构建系统发现。
- 如果要添加 out-of-tree 驱动/库，可在该文件中增加 `cmake: .`、`kconfig: Kconfig`，并在 `manifest/` 下创建模块的 `CMakeLists.txt` 和 `Kconfig`；如需项目级设备树绑定，在 `settings` 下增加 `dts_root: ..`。注意这些路径都相对于模块根目录 `manifest/`，所以工程根目录的 `include/`、`drivers/` 等要用 `${CMAKE_CURRENT_LIST_DIR}/..` 或 `rsource "../drivers/Kconfig"` 指向。

推荐在工程根目录 `zephy_pro/` 下扩展：

```text
zephy_pro/
├── manifest/
│   ├── west.yml
│   ├── CMakeLists.txt                # 可选：模块 CMake 入口
│   ├── Kconfig                       # 可选：模块 Kconfig 入口
│   └── zephyr/module.yml             # 增加 cmake / kconfig / dts_root 配置
├── include/                          # 对外头文件
├── drivers/
│   └── <class>/
│       ├── CMakeLists.txt
│       ├── Kconfig
│       └── <driver>.c
└── dts/bindings/<class>/
    └── <vendor>,<device>.yaml        # 自定义 compatible 绑定
```

如果驱动只给 `app/` 用，也可以不建模块入口：直接把 `.c` 加到 `app/CMakeLists.txt` 的 `target_sources(app PRIVATE ...)`，把 Kconfig 选项写在 `app/Kconfig`，自定义绑定则在构建参数里加 `DTS_ROOT`。可参考 Zephyr 官方 [example-application](https://github.com/zephyrproject-rtos/example-application)。

优先检查 Zephyr 是否已有现成子系统/驱动（本工程的蜂鸣器就是直接复用 Zephyr 4.5 的 `CONFIG_BUZZER` 和 `gpio-buzzer`），避免重复实现。

### 5.6 把应用复用到其他板子

`app/src/main.c` 不包含任何 STM32 寄存器或引脚操作，只依赖：

1. 设备树中存在 `buzzer0` 别名；
2. 该节点使用 Zephyr buzzer 支持的 compatible（`gpio-buzzer` 或 `pwm-buzzer`）；
3. 使用 Zephyr 4.5 及以上版本。

因此在其他板子上运行时，只需在对应应用的 `boards/<board>.overlay` 中添加 `buzzer0` 节点和别名，或把本板目录复制到新的 `boards/<vendor>/<new_board>/` 后按新硬件修改 DTS、内存和时钟。

---

## 6. 验证记录

本工程在当前自包含工作区 `zephy_pro/` 内实际编译验证，环境如下：

- 主机：macOS arm64
- Zephyr：`v4.5.1`
- west：`1.5.0`
- CMake：`4.3.1`
- 编译器：Arm GNU Toolchain `14.3.Rel1`（`ZEPHYR_TOOLCHAIN_VARIANT=cross-compile`）
- Python：`3.14.6`（当前机器的 `~/zephyr-venv` 加了一个 `imp` 兼容模块以绕过 `pykwalify` 的 Python 3.14 兼容问题；换机建议直接使用 Python 3.12/3.13，就不需要这个兼容处理）

验证命令与结果：

| 检查项 | 结果 |
| --- | --- |
| `west boards` 发现板子 | `stm32f429zg_custom` 可见 |
| `west build -p always -b stm32f429zg_custom app` | 编译成功；`FLASH: 30428 B / 1 MB (2.90%)`，`RAM: 8128 B / 192 KB (4.13%)` |
| 生成的 `buzzer0` 节点 | `compatible = "gpio-buzzer"`，`gpios = <&gpioc 0x1 0x1>`（PC1，低电平有效），`buzzer0` 别名指向该节点 |
| 生成的时钟节点 | `clk_hse` 为 `okay`、`clock-frequency = 8000000`；`clk_hsi` 为 `disabled`；PLL `div-m=8`、`mul-n=336`、`div-p=2`、`div-q=7`、`clocks=<&clk_hse>`；RCC 168 MHz、AHB 1 分频、APB1 4 分频、APB2 2 分频 |
| 生成的 `.config` | `CONFIG_BOARD_STM32F429ZG_CUSTOM=y`、`CONFIG_SOC_STM32F429XX=y`、`CONFIG_BUZZER=y`、`CONFIG_BUZZER_GPIO=y`、`CONFIG_GPIO=y`、`CONFIG_UART_CONSOLE=y`、`CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC=168000000` |
| Flash 容量 | 生成设备树中 `flash0` 为 `reg = <0x8000000 0x100000>`（1 MB） |
| 蜂鸣器驱动链接 | `zephyr.elf` 中存在 `buzzer_gpio_init`、`buzzer_gpio_beep`、`buzzer_gpio_tone`、`buzzer_gpio_stop` 等符号 |
| PWM 无源蜂鸣器 overlay | 使用 `TIM4_CH1/PD12` + `pwm-buzzer` 编译成功，`CONFIG_BUZZER_PWM=y`、`CONFIG_PWM=y`，GPIO 后端自动关闭 |
| HSI 回退 overlay | 使用 5.3 节的 HSI overlay 编译成功，`CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC=168000000` |
| 烧录 runner 配置 | `runners.yaml` 中可用 runner 为 `openocd`、`stm32cubeprogrammer`、`jlink`，默认 `openocd`；`support/openocd.cfg` 使用 `interface/stlink.cfg`、`transport select hla_swd`、`reset_config none` |
| 实机烧录与听音 | **未验证**：本次环境未连接 ST-Link 和实物板，需按 3.5 节在实机上完成 `west flash` 后确认发声 |

---

## 7. 常见问题

更完整的踩坑与排错记录（含 clangd fallback、`west update` 网络卡住、Kconfig 误操作等）见 [`docs/zephyr问题汇总.md`](docs/zephyr问题汇总.md)。

### 烧录后蜂鸣器不响

1. 确认程序已成功烧录（`west flash` 无报错，必要时先手动复位或重新上电）。
2. 确认蜂鸣器类型：有源蜂鸣器通电即响；无源蜂鸣器必须用 PWM 驱动，见 5.2 节。
3. 确认触发方式：当前默认是**低电平触发**；如果模块是高电平触发，把 `GPIO_ACTIVE_LOW` 改为 `GPIO_ACTIVE_HIGH`。
4. 用万用表或示波器测 `PC1`：静默时应为约 3.3 V 高电平；正常应看到约每 1.5 秒出现一次、宽度约 120 ms 的**低电平脉冲**，脉冲期间蜂鸣器响。
5. 检查供电、共地，以及三极管/MOS 管驱动电路是否正常；不要用 GPIO 直接驱动大电流负载。

### 烧录后完全没反应 / 串口也没输出

先确认外部时钟是否和实际硬件一致：当前默认要求板上有 **8 MHz 晶振/时钟**。如果 HSE 没有起振，MCU 会卡在时钟初始化阶段。

- 无源 8 MHz 晶振应接在 `OSC_IN/OSC_OUT`，并焊接负载电容。
- 如果是从 `OSC_IN` 输入的 8 MHz 有源时钟信号，在 `&clk_hse` 中加入 `hse-bypass;`。
- 如果板子没有外部晶振，按 5.3 节切换回内部 HSI。

### 提示找不到 `stm32f429zg_custom`

- 确认是在 `/Users/szl/myProj/zephy_pro` 目录下编译，且该目录内存在 `.west/`、`zephyr/`、`modules/`、`manifest/`。
- 如果缺少 `.west/`、`zephyr/` 或 `modules/`，在当前目录执行 `west init -l manifest`，再执行 `west update --narrow -o=--depth=1`。
- `west boards | grep stm32f429zg_custom` 应有输出（由 `manifest/zephyr/module.yml` 中的 `board_root: ..` 提供）；同时确认编辑器中打开的是正确的目录。

### `west` 报 `ModuleNotFoundError: No module named 'imp'`

`pykwalify` 在 Python 3.14 下仍会导入已被移除的 `imp` 模块。请改用 Python 3.12 或 3.13 重建虚拟环境，例如：

```bash
python3.12 -m venv ~/zephyr-venv
source ~/zephyr-venv/bin/activate
pip install west
```

### `west flash` 报找不到 OpenOCD 或连不上 ST-Link

- 本机还没安装 OpenOCD：macOS 执行 `brew install openocd`，Ubuntu/Debian 执行 `sudo apt install openocd`；用 `openocd --version` 检查。
- 只有 ST-Link 时不需要 J-Link 或 STM32CubeProgrammer，直接 `west flash`（等价于 `west flash --runner openocd`）。
- 检查接线：`SWDIO`→`PA13`、`SWCLK`→`PA14`、`GND`→`GND` 这 3 根必须接；目标板未供电时再接 `3.3V`→`3V3`（目标板已独立供电时不要接 `3.3V`）。默认 `reset_config none` 使用软件复位，`NRST` 不接也可以下载。
- 先运行 3.5 节的可选 OpenOCD 扫描命令，确认能识别到 STM32F4xx；如果扫描失败，检查目标板供电、`BOOT0=0`、杜邦线长度和接触。
- 如果接好了 `NRST` 且 OpenOCD 在复位/暂停阶段报错，把 `support/openocd.cfg` 的 `reset_config none` 改为 `reset_config srst_only`，并在文件末尾加上 `adapter speed 1000` 降低 SWD 速度重试。
- Linux 下若提示 USB 权限不足，按 Zephyr 文档配置 ST-Link 的 udev 规则后重新插拔 ST-Link。

### 串口没有日志

- USART1 引脚为 `PA9`（TX）和 `PA10`（RX），不是 USB；需要 USB-TTL 模块，注意 TX/RX 交叉连接并共地。
- 串口参数 `115200 8N1`。
- 板级 defconfig 已默认开启 `CONFIG_SERIAL`、`CONFIG_CONSOLE`、`CONFIG_UART_CONSOLE`；若在 overlay 中禁用了 `&usart1`，日志自然不会再输出。

### `west flash` 找不到 build 目录

在 `zephy_pro/` 目录下执行，默认会使用同目录的 `build/`；如果编译时用了自定义 `-d` 目录，`west flash` 时也要带上同样的 `-d` 参数。

---

## 8. IDE 插件与宏定义跳转

本工程在 WorkBuddy Code（VS Code 内核）下的插件安装、宏定义跳转和换机恢复步骤记录在 [`docs/ide-setup.md`](docs/ide-setup.md)。

- 已安装并推荐 16 个扩展（clangd、better-cpp-syntax、CMake Tools、YAML、Cortex-Debug、DTS LSP、ARM 汇编、链接脚本、Error Lens、Git Graph 等），完整 ID/版本/用途见文档；推荐列表在 `.vscode/extensions.json`。
- **宏定义跳转**：项目通过 `app/CMakeLists.txt` 生成 `build/compile_commands.json`，由 `.clangd` 指向该文件；先编译一次，再重载 IDE 窗口，在 `app/src/main.c` 中对 `K_MSEC`、`DT_ALIAS`、`CONFIG_APP_LOG_LEVEL` 等宏按 `F12` 即可跳转。
- 项目级 IDE 配置在 `.vscode/settings.json`、`.vscode/extensions.json` 和 `.clangd`，不依赖本机全局设置，换机时随项目带走即可。
- clangd 是独立工具：macOS 的 Xcode Command Line Tools 自带 `/usr/bin/clangd`；其他系统需安装 clangd（或让 clangd 插件自动下载）。

---

## 9. 参考资料

- [Zephyr 4.5.1 Getting Started](https://docs.zephyrproject.org/4.5.1/develop/getting_started/index.html)
- [Zephyr 4.5.1 Buzzer 文档](https://docs.zephyrproject.org/4.5.1/hardware/peripherals/buzzer.html)
- [Board Porting Guide](https://docs.zephyrproject.org/4.5.1/hardware/porting/board_porting.html)
- [Zephyr Modules（外部工程集成）](https://docs.zephyrproject.org/4.5.1/develop/modules.html)
- [Zephyr example-application](https://github.com/zephyrproject-rtos/example-application)
