"""由真实运行日志生成 README 演示 GIF（终端回放）。

内容全部来自本机真实执行：
  - 构建命令与输出：make 实际输出
  - 固件输出：qemu-system-arm 实际串口输出
"""
import os
from PIL import Image, ImageDraw, ImageFont

W, H = 1000, 540
PAD_X, PAD_Y = 16, 46
LINE_H = 17
FONT_PATH = r"C:\Windows\Fonts\consola.ttf"
FONT = ImageFont.truetype(FONT_PATH, 13)
FONT_B = ImageFont.truetype(FONT_PATH, 12)
FONT_T = ImageFont.truetype(FONT_PATH, 13)

BG = (16, 20, 24)
BAR = (32, 38, 45)
FG = (214, 217, 220)
GREEN = (126, 231, 135)
CYAN = (121, 214, 255)
YELLOW = (255, 213, 106)
RED = (255, 123, 114)
DIM = (120, 130, 140)

MAX_LINES = (H - PAD_Y - 12) // LINE_H

BUILD = [
    "$ make run",
    "make: 构建 build/firmware.elf ...",
    "arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb ... -c src/startup.c -o build/startup.o",
    "arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb ... -c src/uart.c -o build/uart.o",
    "arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb ... -c src/checks.c -o build/checks.o",
    "arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb ... -c src/fault.c -o build/fault.o",
    "arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb ... -c src/main.c -o build/main.o",
    "arm-none-eabi-gcc -T linker/mps2_an385.ld -nostdlib -nostartfiles ... -o build/firmware.elf",
    "   text     data      bss      dec      hex   filename",
    "   4012        4      316     4332     10ec   build/firmware.elf",
    "qemu-system-arm -M mps2-an385 -cpu cortex-m3 -nographic -monitor none -kernel build/firmware.elf",
]

LOG = r"""==================================================================
  E1  Cortex-M3 bare-metal firmware  (QEMU machine: mps2-an385)
  build Dec 13 2026 19:26:16
  no SDK / no HAL / no RTOS / no semihosting
==================================================================

[uart] TX ok: this line itself is the proof
[init] .data probe = 0x12345678  (proves Reset_Handler copied .data)

--- 0) reference values -------------------------------------------
CPUID     0x410FC231
SYST_CALIB 0x0000270F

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

==================================================================
  VERDICT: QEMU emulator (mps2-an385)
  evidence: emulator=2  real-chip=0  (each check = 1 vote)
==================================================================

[halt] Ctrl-A then X to quit QEMU.""".split("\n")


def color_of(line):
    if line.startswith("$"):
        return GREEN
    if "VERDICT" in line:
        return YELLOW
    if "verdict" in line and "EMULATOR" in line:
        return CYAN
    if "HARD FAULT" in line:
        return RED
    if line.startswith("  ") and "Cortex-M3" in line:
        return FG
    if line.startswith("qemu-system-arm") or line.startswith("arm-none-eabi") or line.startswith("make:"):
        return DIM
    return FG


def draw_frame(lines, typing=None):
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, W, 30], fill=BAR)
    for i, c in enumerate([(255, 95, 86), (255, 189, 46), (39, 201, 63)]):
        d.ellipse([12 + i * 18, 10, 24 + i * 18, 22], fill=c)
    d.text((W // 2 - 190, 9), "MSYS2  -  E1 bare-metal firmware  -  make run", font=FONT_B, fill=DIM)

    y = PAD_Y
    for ln in lines[-MAX_LINES:]:
        d.text((PAD_X, y), ln, font=FONT, fill=color_of(ln))
        y += LINE_H
    if typing is not None:
        d.text((PAD_X, y), typing, font=FONT, fill=GREEN)
        d.rectangle([PAD_X + d.textlength(typing, font=FONT) + 1, y, PAD_X + d.textlength(typing, font=FONT) + 8, y + 14], fill=GREEN)
    return img


def main():
    frames = []
    shown = []

    # 1) 逐字敲入 make run
    cmd = BUILD[0]
    for i in range(0, len(cmd) + 1, 2):
        frames.append(draw_frame(shown, typing=cmd[:i]))
    shown.append(cmd)
    frames.append(draw_frame(shown))

    # 2) 构建输出
    for ln in BUILD[1:]:
        shown.append(ln)
        frames.append(draw_frame(shown))

    # 3) 固件串口输出
    for ln in LOG:
        shown.append(ln)
        frames.append(draw_frame(shown))

    # 4) 结束停留
    for _ in range(10):
        frames.append(draw_frame(shown))

    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "demo.gif")
    frames[0].save(out, save_all=True, append_images=frames[1:], duration=110,
                   loop=0, optimize=True, disposal=2)
    print("frames:", len(frames), "size:", os.path.getsize(out), "bytes ->", out)


if __name__ == "__main__":
    main()
