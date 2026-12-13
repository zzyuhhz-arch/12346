/* ============================================================
 *  fault.c —— HardFault 处理：把"出事现场"打印出来
 *
 *  为什么需要它：
 *    题目要求记录"失败尝试"。裸机开发最常见的失败就是程序跑飞，
 *    没有这个处理函数，你只能看到"卡住不动"；有了它，能看到
 *    出错原因（CFSR 的哪一位）、出错地址（BFAR/MMFAR）、出错指令（PC）。
 * ============================================================ */
#include <stdint.h>
#include "mps2_an385.h"
#include "uart.h"

volatile uint32_t g_hardfault_flag;
volatile uint32_t g_hardfault_cfsr;
volatile uint32_t g_hardfault_hfsr;
volatile uint32_t g_hardfault_pc;

void hardfault_report(uint32_t *frame);

/* 裸函数：第一件事就是判断"出错时用的是 MSP 还是 PSP 栈"，
 * 因为异常压栈的 8 个寄存器就在那个栈顶上，frame[6] 就是出错指令地址 PC。 */
__attribute__((naked)) void HardFault_Handler(void)
{
    __asm volatile(
        "tst  lr, #4          \n" /* 看 EXC_RETURN 的 bit2：0=MSP, 1=PSP */
        "ite  eq              \n"
        "mrseq r0, msp        \n"
        "mrsne r0, psp        \n"
        "b    hardfault_report\n");
}

void hardfault_report(uint32_t *frame)
{
    uint32_t cfsr  = SCB_CFSR;
    uint32_t hfsr  = SCB_HFSR;
    uint32_t pc    = frame[6];

    g_hardfault_flag = 1u;
    g_hardfault_cfsr = cfsr;
    g_hardfault_hfsr = hfsr;
    g_hardfault_pc   = pc;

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
