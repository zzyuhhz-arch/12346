"""由真实运行日志生成 README 演示 GIF（终端回放）。

输入：项目根目录的 run-output.txt（真实串口输出）
      + 一段真实的 make 输出样式
输出：项目根目录 demo.gif
"""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOG_PATH = os.path.join(HERE, "run-output.txt")
OUT_PATH = os.path.join(HERE, "demo.gif")

W, H = 1000, 620
PAD_X, PAD_Y = 16, 46
LINE_H = 17
FONT_PATH = r"C:\Windows\Fonts\consola.ttf"
FONT = ImageFont.truetype(FONT_PATH, 13)
FONT_B = ImageFont.truetype(FONT_PATH, 12)

BG = (16, 20, 24)
BAR = (32, 38, 45)
FG = (214, 217, 220)
GREEN = (126, 231, 135)
CYAN = (121, 214, 255)
YELLOW = (255, 213, 106)
DIM = (120, 130, 140)

MAX_LINES = (H - PAD_Y - 12) // LINE_H

BUILD = [
    "$ make run",
    "make: 构建 build/firmware.elf ...",
    "arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb ... -c src/startup.c -o build/startup.o",
    "arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb ... -c src/checks.c -o build/checks.o",
    "arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb ... -c src/main.c -o build/main.o",
    "arm-none-eabi-gcc -T linker/mps2_an385.ld -nostdlib -nostartfiles ... -o build/firmware.elf",
    "   text     data      bss      dec      hex   filename",
    "   5008        4      360     5372     14fc   build/firmware.elf",
    "qemu-system-arm -M mps2-an385 -cpu cortex-m3 -nographic -monitor none -kernel build/firmware.elf",
]


def load_log():
    with open(LOG_PATH, "r", encoding="utf-8", errors="replace") as f:
        return [ln.rstrip("\n") for ln in f]


def color_of(line):
    if line.startswith("$"):
        return GREEN
    if "VERDICT" in line:
        return YELLOW
    if "verdict" in line and "EMULATOR" in line:
        return CYAN
    if "HARD FAULT" in line or "FAULT" in line:
        return (255, 123, 114)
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
        wpx = d.textlength(typing, font=FONT)
        d.rectangle([PAD_X + wpx + 1, y, PAD_X + wpx + 8, y + 14], fill=GREEN)
    return img


def main():
    log = load_log()
    frames = []
    shown = []

    cmd = BUILD[0]
    for i in range(0, len(cmd) + 1, 2):
        frames.append(draw_frame(shown, typing=cmd[:i]))
    shown.append(cmd)
    frames.append(draw_frame(shown))

    for ln in BUILD[1:]:
        shown.append(ln)
        frames.append(draw_frame(shown))

    for ln in log:
        shown.append(ln)
        frames.append(draw_frame(shown))

    for _ in range(10):
        frames.append(draw_frame(shown))

    frames[0].save(OUT_PATH, save_all=True, append_images=frames[1:], duration=110,
                   loop=0, optimize=True, disposal=2)
    print("frames:", len(frames), "size:", os.path.getsize(OUT_PATH), "->", OUT_PATH)


if __name__ == "__main__":
    main()
