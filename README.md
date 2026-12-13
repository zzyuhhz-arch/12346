# E1 · Cortex-M3 裸机固件（QEMU mps2-an385）

从零手写链接脚本、异常向量表、复位启动代码与 UART 驱动，在 QEMU 模拟的 **ARM MPS2-AN385（Cortex-M3）**
上运行一套最小裸机固件，并用**三种互相独立的方法**判断当前环境是模拟器还是真实芯片。

> 不使用任何厂商 SDK / HAL / IDE 工程 / RTOS，不使用半主机（semihosting）。
> 全部代码只依赖 `arm-none-eabi-gcc` 与 QEMU。

---

## 目录

- [快速开始](#快速开始)
- [运行演示](#运行演示)
- [两种独立检查](#两种独立检查)
- [交付物对照](#交付物对照)
- [目录结构](#目录结构)
- [工具与 AI](#工具与-ai)
- [AI 交流截图](#ai-交流截图)

---

## 快速开始

### 环境

| 依赖 | 版本 | 说明 |
|---|---|---|
| `arm-none-eabi-gcc` | ≥ 12 | Arm GNU 工具链（本项目用 14.3.1） |
| `make` | ≥ 4 | GNU Make |
| `qemu-system-arm` | ≥ 7 | 需支持 `mps2-an385` 机器 |

Windows 上可用 MSYS2 一次装齐：

```bash
pacman -S --needed make mingw-w64-ucrt-x86_64-qemu
```

### 构建与运行

```bash
make          # 编译：build/firmware.elf / .bin / .hex
make run      # 编译并启动 QEMU（按 Ctrl-A 松开再按 X 退出）
make size     # 查看各段大小
make dump     # 反汇编 + 打印向量表前 8 个字
make clean    # 清理
```

`make run` 实际执行的命令：

```bash
qemu-system-arm -M mps2-an385 -cpu cortex-m3 -nographic -monitor none -kernel build/firmware.elf
```

---

## 运行演示

![运行演示](demo.gif)

> 该动图由 `tools/make_demo_gif.py` 用**本机真实执行的构建命令与串口输出**逐行回放生成
> （内容与实机一致，但不是屏幕录像）。若需要真实录屏版本：`Win + Alt + R` 录完转 GIF，
> 直接覆盖 `demo.gif` 即可。

真实串口输出（完整日志：[`run-output.txt`](run-output.txt)）：

```
==================================================================
  E1  Cortex-M3 bare-metal firmware  (QEMU machine: mps2-an385)
  build Dec 13 2026 20:02:47
  no SDK / no HAL / no RTOS / no semihosting
==================================================================

[uart] TX ok: this line itself is the proof
[init] .data probe = 0x12345678  (must be 0x12345678, proves Reset_Handler copied .data)

--- 1) debug unit (DWT) ------------------------------------------
DWT_CTRL before  0x00000000   (real M3 reset value 0x40000000)
DWT_CTRL after   0x00000000   (after DEMCR.TRCENA + CYCCNTENA)
CYCCNT  first    0x00000000
CYCCNT  second   0x00000000   delta = 0
check1 verdict   EMULATOR

--- 2) code region: RAM or flash? --------------------------------
target  0x0003F000   (inside the 0x00000000 code region)
write   0xA5A55A5A
read    0xA5A55A5A   (equal -> RAM; differs -> flash)
fault   0   (1 = store raised BusFault/HardFault)
check2 verdict   EMULATOR

--- 3) UART transmit timing --------------------------------------
STATE idle          0x00000000
BAUDDIV for probe   0x000FFFFF  (~23 baud: one byte takes ~0.4 s)
STATE during TX     0x00000000  (bit0 = TXBF, real chip MUST be 1 here)
STATE later         0x00000000
check3 verdict   EMULATOR

==================================================================
  VERDICT: QEMU emulator (mps2-an385)
  evidence: emulator=3  real-chip=0  (each check = 1 vote)
==================================================================
```

---

## 三种独立检查

| | ① 调试子系统 | ② 代码区介质 | ③ UART 时序 |
|---|---|---|---|
| 层次 | 架构层（有没有这块硬件） | 物理层（这块内存能不能写） | 时序层（外设有没有真实耗时） |
| 动作 | 读 `DWT_CTRL`(`0xE0001000`)，使能 `CYCCNT` 后读两次 | 往 `0x0003F000` 写 `0xA5A55A5A` 再读回 | 把波特率调到 23，写一个字节后立刻读 `STATE.TXBF` |
| 真芯片 | `DWT_CTRL = 0x40000000`，`CYCCNT` 递增 | 读回不符 / BusFault（Flash） | `TXBF = 1`（发送缓冲占用中） |
| QEMU 实测 | `0x00000000`，差值恒 0 | 原样读回 `0xA5A55A5A`，无异常 | `STATE` 恒 `0x00000000` |
| 结论 | 无 DWT → 模拟器 | 可写 RAM → 模拟器 | 从不忙 → 没模拟时序 → 模拟器 |

> 为什么"独立"：三条分别盯着**调试组件**、**存储介质**、**外设时序**，
> 机理、失效原因、判据都不相交。详见 [docs/02-检测原理.md](docs/02-检测原理.md)。
>
> 检查 ② 有个已知边界：真 AN385 板上 `0x00000000` 也是 SRAM，所以它只能区分
> "QEMU vs Flash 型 MCU"，**区分不了"QEMU vs 真 AN385 板"** —— 这个缺口正是检查 ③ 补上的。

另外还试过 `CPUID`、`SYST_CALIB`、`MPU_TYPE`、UART PrimeCell ID、未映射地址、MPU 禁访区等 8 个候选判据，
**实测全部被 QEMU 忠实模拟**，因此都不投票。这张"试探 → 实测 → 否掉"的表在
[docs/04-失败尝试.md](docs/04-失败尝试.md) 的 A7。

---

## 交付物对照

| 题目要求 | 对应文件 |
|---|---|
| 链接脚本（自行编写） | [`linker/mps2_an385.ld`](linker/mps2_an385.ld) |
| 异常向量表（自行编写） | [`src/startup.c`](src/startup.c) → `g_vectors[48]` |
| 复位启动程序（自行编写） | [`src/startup.c`](src/startup.c) → `Reset_Handler` |
| UART 输出、不用半主机 | [`src/uart.c`](src/uart.c)（直接写 CMSDK 寄存器） |
| 三种独立检查 + 原始数值 | [`src/checks.c`](src/checks.c) |
| `make run` 构建并运行 | [`Makefile`](Makefile) |
| ELF | [`release/firmware.elf`](release/firmware.elf) |
| 运行结果 | [`run-output.txt`](run-output.txt)（真实串口输出原文） |
| 启动过程说明 | [docs/01-启动过程.md](docs/01-启动过程.md) |
| 检查原理 | [docs/02-检测原理.md](docs/02-检测原理.md) |
| 实测与预期值 | [docs/03-实测与预期值.md](docs/03-实测与预期值.md) |
| 失败尝试 | [docs/04-失败尝试.md](docs/04-失败尝试.md) |
| 工具与 AI | [docs/05-工具与AI使用.md](docs/05-工具与AI使用.md) |

---

## 目录结构

```
.
├── Makefile
├── linker/mps2_an385.ld      链接脚本：内存布局 / 段摆放 / 链接期断言
├── include/
│   ├── mps2_an385.h          手写寄存器定义（无 CMSIS / 无厂商头文件）
│   ├── uart.h
│   └── checks.h
├── src/
│   ├── startup.c             向量表 + Reset_Handler（搬 .data / 清 .bss）
│   ├── uart.c                CMSDK APB UART0 驱动 + puthex/putdec
│   ├── checks.c              三种独立检测 + 一条"试过但无效"的参考项
│   ├── fault.c               四种 Fault 统一现场打印（CFSR/HFSR/BFAR/PC）
│   └── main.c                主流程与判决
├── docs/                     01~05 说明文档
├── release/firmware.elf      交付用 ELF
├── run-output.txt            真实串口输出原文（运行结果）
└── demo.gif                  运行演示
```

---

## 工具与 AI

- 编译器/模拟器/构建：`arm-none-eabi-gcc 14.3.1`、`qemu-system-arm 11.1.3`、`make 4.4.1`
- 明确未使用：厂商 SDK、HAL、CMSIS 驱动、厂商 IDE、RTOS、半主机
- AI 的用法、被采纳的判断、以及 AI 给错的地方，都记在 [docs/05-工具与AI使用.md](docs/05-工具与AI使用.md)

---

## AI 交流截图

> 以下 3 张为真实对话截图（我的原始提问 + AI 的回复），未做任何修饰。

![AI 对话 1：我把题目要求丢给 AI，让它先翻译成可执行的计划，并强调"先给计划、我确认了再装工具"](screenshots/ai-1.png)

![AI 对话 2：我确认安装后，AI 一边下载一边先写工程骨架，并先用本机已有编译器验证代码能编过](screenshots/ai-2.png)

![AI 对话 3：我要求停下来汇报进度，AI 给出分阶段状态表并说明剩余工作量](screenshots/ai-3.png)

> 说明：这 3 张覆盖的是"需求拆解 → 环境落地 → 进度把控"的主线。
> 技术判断类的对话（例如"为什么 CPUID 不能用来区分模拟器""static 变量被 -O2 折叠导致 .data 为 0"）
> 记录在 [docs/04-失败尝试.md](docs/04-失败尝试.md) 与 [docs/05-工具与AI使用.md](docs/05-工具与AI使用.md) 里。
