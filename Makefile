# ============================================================
#  Makefile —— make 构建，make run 一键构建并运行
#
#  用法：
#    make        构建 ELF / BIN / HEX
#    make run    构建并启动 QEMU（Ctrl-A 然后 X 退出）
#    make size   看各段大小
#    make dump   反汇编，用来确认向量表前两个字节
#    make clean  清理
# ============================================================

# 交叉编译器前缀。arm-none-eabi-gcc 需在 PATH 里（dev.cmd 会帮你加好）
CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
SIZE    := $(CROSS)size
OBJDUMP := $(CROSS)objdump

TARGET   := firmware
BUILD    := build
LDSCRIPT := linker/mps2_an385.ld

SRCS := src/startup.c src/uart.c src/checks.c src/fault.c src/main.c
OBJS := $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))

# -mcpu=cortex-m3  指定内核
# -mthumb          Cortex-M 只支持 Thumb 指令集，漏了这个必跑飞
# -O2 -g3          优化 + 调试信息
# -ffreestanding   告诉编译器"没有标准库"
# -fno-builtin     别把我们的循环优化成 memset/memcpy（我们没链 libc）
# -ffunction/data-sections 配合 --gc-sections 删掉没用的代码
CFLAGS  := -mcpu=cortex-m3 -mthumb -std=c11 -O2 -g3 \
           -ffreestanding -fno-builtin -fno-common \
           -Wall -Wextra \
           -ffunction-sections -fdata-sections \
           -Iinclude

# -nostdlib -nostartfiles  不用系统启动文件和 libc
# -T                       用我们自己的链接脚本
LDFLAGS := -mcpu=cortex-m3 -mthumb -T $(LDSCRIPT) \
           -nostdlib -nostartfiles \
           -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map

# ---- QEMU ----
# -M mps2-an385  假装是 MPS2-AN385 开发板
# -cpu cortex-m3 内核型号
# -nographic     串口直接连到当前终端
# -monitor none  关掉监视器，避免和串口抢屏幕
# -kernel        直接加载 ELF（按段地址摆放，然后从复位向量开始跑）
QEMU      ?= qemu-system-arm
QEMUFLAGS := -M mps2-an385 -cpu cortex-m3 -nographic -monitor none

.PHONY: all run clean size dump check-tools

# 默认目标是 all（不加这一行的话，第一个出现的普通目标是 check-tools，
# 直接敲 make 会"什么都不编译、还返回成功" —— 我第一次就踩了这个坑）
.DEFAULT_GOAL := all

# 先检查工具链在不在 PATH 里，报错比 127 友好
check-tools:
	@command -v $(CC) >/dev/null 2>&1 || { \
	  echo "ERROR: 找不到 $(CC)"; \
	  echo "       请用 dev.cmd 进入开发环境（它会配好 PATH），"; \
	  echo "       或者把 Arm 工具链的 bin 目录加进 PATH。"; \
	  exit 1; }

all: check-tools $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c $(wildcard include/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) $(LDSCRIPT) | $(BUILD)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) -lgcc
	@echo "---- section sizes ----"
	@$(SIZE) $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

run: all
	$(QEMU) $(QEMUFLAGS) -kernel $(BUILD)/$(TARGET).elf

size: all
	$(SIZE) -A $(BUILD)/$(TARGET).elf

dump: all
	$(OBJDUMP) -d -j .text $(BUILD)/$(TARGET).elf | head -40
	@echo "---- first 8 words of .vectors (should be stack top + reset addr) ----"
	$(OBJDUMP) -s -j .vectors $(BUILD)/$(TARGET).elf | head -4

clean:
	rm -rf $(BUILD)
