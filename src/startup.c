/* ============================================================
 *  startup.c —— 异常向量表 + 复位启动程序（第 2、3 个核心文件）
 *
 *  上电后 CPU 只做两件事：
 *    [0x00000000] -> 取 4 字节当栈顶 SP
 *    [0x00000004] -> 取 4 字节当 Reset_Handler 地址，跳过去执行
 *  所以 g_vectors 这个数组的"第 0 项必须是栈顶，第 1 项必须是复位入口"。
 * ============================================================ */
#include <stdint.h>
#include "mps2_an385.h"

/* ---- 链接脚本提供的符号（注意：它们是"地址"，要取地址 & 用） ---- */
extern uint32_t _estack;      /* RAM 最高地址 = 初始栈顶 */
extern uint32_t __data_load;  /* .data 在 CODE 区（只读）里的存放地址 */
extern uint32_t __data_start; /* .data 在 RAM 里的运行起始地址 */
extern uint32_t __data_end;
extern uint32_t __bss_start;
extern uint32_t __bss_end;

int main(void);

void Reset_Handler(void);
/* 四个 Fault 处理函数都在 fault.c 里，共用同一段"打印现场"的代码 */
void HardFault_Handler(void);
void MemManage_Handler(void);
void BusFault_Handler(void);
void UsageFault_Handler(void);

/* 其余异常 / 中断统一去死循环：本项目不开中断，跑到这里说明有 bug */
static void Default_Handler(void)
{
    for (;;) {
        __asm volatile("nop");
    }
}

/* 方便"一次写 16 个相同名字"的宏，省得手敲 32 行 */
#define REP16(x) x, x, x, x, x, x, x, x, x, x, x, x, x, x, x, x

typedef void (*vector_t)(void);

/* 48 项 = 16 个系统异常 + 32 个外部中断（MPS2-AN385 有 32 条 IRQ 线） */
__attribute__((section(".vectors"), used))
const vector_t g_vectors[48] = {
    /* --- 系统异常，前两项最重要 --- */
    (vector_t)&_estack,        /* [0]  初始栈顶 SP = 0x20400000 */
    Reset_Handler,             /* [1]  复位入口 */
    Default_Handler,           /* [2]  NMI */
    HardFault_Handler,         /* [3]  HardFault —— 兜底，出任何事最终都来这里 */
    MemManage_Handler,         /* [4]  MemManage —— MPU 违规 */
    BusFault_Handler,          /* [5]  BusFault —— 总线错误 */
    UsageFault_Handler,        /* [6]  UsageFault —— 非法指令等 */
    0, 0, 0, 0,                /* [7..10] 保留 */
    Default_Handler,           /* [11] SVCall */
    Default_Handler,           /* [12] DebugMonitor */
    0,                         /* [13] 保留 */
    Default_Handler,           /* [14] PendSV */
    Default_Handler,           /* [15] SysTick */

    /* --- 32 个外部中断全部指向默认处理函数 --- */
    REP16(Default_Handler),
    REP16(Default_Handler),
};

/* ============================================================
 *  Reset_Handler —— 复位启动程序
 *  顺序：搬 .data -> 清 .bss -> 进 main -> 万一 main 返回就死循环
 * ============================================================ */
void Reset_Handler(void)
{
    uint32_t *src = &__data_load;
    uint32_t *dst = &__data_start;

    /* 1) .data：把只读区里的初值复制到 RAM */
    while (dst < &__data_end) {
        *dst++ = *src++;
    }

    /* 2) .bss：RAM 里是随机垃圾，全部清 0（C 语言要求初值为 0） */
    for (dst = &__bss_start; dst < &__bss_end; ) {
        *dst++ = 0;
    }

    /* 3) 进主程序 */
    (void)main();

    /* 4) main 不该返回；真返回了就在这里停住，方便调试器看现场 */
    for (;;) {
        __asm volatile("nop");
    }
}
