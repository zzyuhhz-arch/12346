/* ============================================================
 *  mps2_an385.h  ——  寄存器定义（全部手写，不依赖厂商 SDK / CMSIS）
 *
 *  依据：
 *    - ARM Cortex-M3 设备通用寄存器（SCB / DWT / DEMCR）见 ARMv7-M ARM
 *    - MPS2-AN385 板级外设（CMSDK APB UART0）见 ARM MPS2 技术参考手册
 * ============================================================ */
#ifndef MPS2_AN385_H
#define MPS2_AN385_H

#include <stdint.h>

/* 把一个绝对地址当 32 位寄存器来读写。
 * volatile 必须加：告诉编译器"这块内存会被硬件改"，否则 -O2 会把读操作优化掉。 */
#define REG32(addr) (*(volatile uint32_t *)(addr))

/* ---------- 内存布局（和 linker/mps2_an385.ld 保持一致） ---------- */
#define CODE_BASE 0x00000000UL /* 4 MB ZBT SSRAM1：程序从这里跑（真芯片上是 Flash） */
#define RAM_BASE  0x20000000UL /* 4 MB SRAM：数据区 */

/* ---------- CMSDK APB UART0 ---------- */
#define UART0_BASE     0x40004000UL
#define UART_DATA      REG32(UART0_BASE + 0x000UL) /* 写=发一个字节 */
#define UART_STATE     REG32(UART0_BASE + 0x004UL) /* bit0 TXBF 满, bit1 RXBF 有数据 */
#define UART_CTRL      REG32(UART0_BASE + 0x008UL) /* bit0 TXEN, bit1 RXEN */
#define UART_INTSTATUS REG32(UART0_BASE + 0x00CUL)
#define UART_BAUDDIV   REG32(UART0_BASE + 0x010UL)

#define UART_CTRL_TXEN  (1UL << 0)
#define UART_CTRL_RXEN  (1UL << 1)
#define UART_STATE_TXBF (1UL << 0)
#define UART_STATE_RXBF (1UL << 1)

/* ---------- 内核寄存器（System Control Space, 0xE000E000 起） ---------- */
#define SCB_CPUID REG32(0xE000ED00UL) /* CPUID：部件号 + 版本 */
#define SCB_ICSR  REG32(0xE000ED04UL)
#define SCB_SHCSR REG32(0xE000ED24UL)
#define SCB_CFSR  REG32(0xE000ED28UL) /* 可配置错误状态：MemManage/BusFault/UsageFault */
#define SCB_HFSR  REG32(0xE000ED2CUL) /* 硬错误状态 */
#define SCB_MMFAR REG32(0xE000ED34UL) /* 出错地址（MemManage） */
#define SCB_BFAR  REG32(0xE000ED38UL) /* 出错地址（BusFault） */
#define SYST_CSR  REG32(0xE000E010UL)
#define SYST_RVR  REG32(0xE000E014UL)
#define SYST_CVR  REG32(0xE000E018UL)
#define SYST_CALIB REG32(0xE000E01CUL) /* bit31 NOREF, bit30 SKEW, [23:0] TENMS */

/* ---------- 调试子系统 ---------- */
#define DEMCR      REG32(0xE000EDFCUL) /* bit24 TRCENA：调试跟踪总开关 */
#define DWT_CTRL   REG32(0xE0001000UL) /* [31:28] NUMCOMP, bit0 CYCCNTENA */
#define DWT_CYCCNT REG32(0xE0001004UL) /* 32 位周期计数器 */

#define DEMCR_TRCENA   (1UL << 24)
#define DWT_CTRL_CYCCNTENA (1UL << 0)

#endif /* MPS2_AN385_H */
