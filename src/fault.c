/* ============================================================
 *  fault.c —— 四种 Fault 的统一处理：把"出事现场"打印出来
 *
 *  为什么需要它：
 *    题目要求记录"失败尝试"。裸机开发最常见的失败就是程序跑飞，
 *    没有这个处理函数，你只能看到"卡住不动"；有了它，能看到
 *    出错原因（CFSR 的哪一位）、出错地址（BFAR/MMFAR）、出错指令（PC）。
 *
 *  Cortex-M3 有 4 种 Fault，各自有独立入口：
 *    [3] HardFault    —— 兜底，任何没被别人接住的错误都会升级到这里
 *    [4] MemManage    —— MPU 违规（访问了没有权限的区域）
 *    [5] BusFault     —— 总线错误（访问不存在的地址、外设报错）
 *    [6] UsageFault   —— 非法指令 / 非对齐访问等
 *  四个入口都指向同一段代码，靠 CFSR 的位区分是哪一种。
 * ============================================================ */
#include <stdint.h>
#include "mps2_an385.h"
#include "uart.h"

volatile uint32_t g_hardfault_flag;
volatile uint32_t g_hardfault_cfsr;
volatile uint32_t g_hardfault_hfsr;
volatile uint32_t g_hardfault_pc;

void hardfault_report(uint32_t *frame);

/* ---- "可恢复探测"用的全局量 ---------------------------------------------
 * 检查③ 故意去读一个不存在的地址：真芯片会抛 BusFault，QEMU 不会。
 * 为了让程序在真芯片上也能继续跑下去、把结论打印完，HardFault 处理函数
 * 在"探测模式"下要能把出错的那条指令跳过，然后异常返回。 */
volatile uint32_t g_probe_active;   /* 1 = 当前处于探测模式 */
volatile uint32_t g_probe_faulted;  /* 1 = 探测过程中真的出错了 */
volatile uint32_t g_probe_cfsr;     /* 出错时的 CFSR，打印用 */
volatile uint32_t g_probe_value;    /* 探测读取到的值（没出错时有效） */

/* 跳过出错的那条指令：Thumb 有 16/32 位两种长度，看第一个半字的前 5 位判断 */
static uint32_t skip_faulting_instruction(uint32_t pc)
{
    uint16_t hw1 = *(volatile uint16_t *)pc;
    if ((hw1 & 0xE000u) == 0xE000u) {   /* 111xx = 32 位指令 */
        return pc + 4;
    }
    return pc + 2;                       /* 其余按 16 位 */
}

/* 裸函数：第一件事就是判断"出错时用的是 MSP 还是 PSP 栈"，
 * 因为异常压栈的 8 个寄存器就在那个栈顶上，frame[6] 就是出错指令地址 PC。
 * 四个 Fault 入口共用这一段代码（别名），具体是哪种由 CFSR 判断。 */
__attribute__((naked)) void fault_entry(void)
{
    __asm volatile(
        "tst  lr, #4          \n" /* 看 EXC_RETURN 的 bit2：0=MSP, 1=PSP */
        "ite  eq              \n"
        "mrseq r0, msp        \n"
        "mrsne r0, psp        \n"
        "b    hardfault_report\n");
}

void HardFault_Handler(void)   __attribute__((alias("fault_entry")));
void MemManage_Handler(void)   __attribute__((alias("fault_entry")));
void BusFault_Handler(void)    __attribute__((alias("fault_entry")));
void UsageFault_Handler(void)  __attribute__((alias("fault_entry")));

void hardfault_report(uint32_t *frame)
{
    uint32_t cfsr  = SCB_CFSR;
    uint32_t hfsr  = SCB_HFSR;
    uint32_t pc    = frame[6];

    g_hardfault_flag = 1u;
    g_hardfault_cfsr = cfsr;
    g_hardfault_hfsr = hfsr;
    g_hardfault_pc   = pc;

    /* ---- 探测模式：记录现场 → 跳过出错指令 → 异常返回，程序继续跑 ---- */
    if (g_probe_active != 0u) {
        g_probe_faulted = 1u;
        g_probe_cfsr    = cfsr;
        frame[6] = skip_faulting_instruction(pc);
        SCB_CFSR = cfsr;   /* 写 1 清标志，否则返回后又立刻重入 */
        SCB_HFSR = hfsr;
        return;
    }

    uart_puts("\r\n\r\n!!! HARD FAULT !!!\r\n");
    uart_print_kv("[fault] PC    ", 0, pc);   uart_puts("\r\n");
    uart_print_kv("[fault] CFSR  ", 0xE000ED28, cfsr); uart_puts("\r\n");
    uart_print_kv("[fault] HFSR  ", 0xE000ED2C, hfsr); uart_puts("\r\n");
    uart_print_kv("[fault] MMFAR ", 0xE000ED34, SCB_MMFAR); uart_puts("\r\n");
    uart_print_kv("[fault] BFAR  ", 0xE000ED38, SCB_BFAR);  uart_puts("\r\n");

    /* 常见的几位，直接翻译成人话，省得回头查手册 */
    if (cfsr & (1u << 25)) uart_puts("[fault]  -> BusFault: precise data bus error\r\n");
    if (cfsr & (1u << 24)) uart_puts("[fault]  -> BusFault: imprecise data bus error\r\n");
    if (cfsr & (1u << 15)) uart_puts("[fault]  -> BusFault: BFAR valid (地址有效)\r\n");
    if (cfsr & (1u << 1))  uart_puts("[fault]  -> MemManage: DACCVIOL (数据访问越权)\r\n");
    if (cfsr & (1u << 16)) uart_puts("[fault]  -> UsageFault: UNDEFINSTR\r\n");
    if (hfsr & (1u << 30)) uart_puts("[fault]  -> HFSR: FORCED (由 MemManage/BusFault 升级而来)\r\n");

    /* 写 1 清除状态位（这一步本身也说明"我知道自己在干嘛"） */
    SCB_CFSR = cfsr;
    SCB_HFSR = hfsr;

    uart_puts("[fault] 系统已停机（真芯片上写 Flash 触发 BusFault 即是证据）\r\n");

    for (;;) {
        __asm volatile("nop");
    }
}
