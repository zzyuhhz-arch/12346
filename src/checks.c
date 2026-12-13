/* ============================================================
 *  checks.c —— 两种"互相独立"的环境检测
 *
 *  什么叫独立：机理不同、失效原因不同，各自都能单独给出判决。
 *    检查 1 看的是"调试子系统在不在"（架构层面）
 *    检查 2 看的是"代码区是不是可写的 RAM"（物理层面）
 * ============================================================ */
#include "mps2_an385.h"
#include "checks.h"
#include "uart.h"

/* 由 fault.c 定义：发生 HardFault 时置 1 */
extern volatile uint32_t g_hardfault_flag;

/* 由 fault.c 定义：可恢复探测用的开关与记录 */
extern volatile uint32_t g_probe_active;
extern volatile uint32_t g_probe_faulted;
extern volatile uint32_t g_probe_cfsr;

/* 链接脚本给出的代码区预留地址（0x0003F000） */
extern uint32_t _scratch_start;

static void busy_delay(volatile uint32_t n)
{
    while (n--) {
        __asm volatile("nop");
    }
}

const char *evidence_name(evidence_t e)
{
    switch (e) {
    case EVID_EMULATOR: return "EMULATOR";
    case EVID_SILICON:  return "REAL-CHIP";
    default:            return "UNKNOWN";
    }
}

/* ------------------------------------------------------------
 *  检查 1：DWT（Data Watchpoint and Trace）调试单元
 *
 *  真 Cortex-M3 里：
 *    DWT_CTRL  复位值 0x40000000（NUMCOMP=4，CYCCNTENA=0）
 *    DEMCR.TRCENA=1 + DWT_CTRL.CYCCNTENA=1 之后，DWT_CYCCNT 每个 CPU 周期 +1
 *  QEMU：这类"只给调试器用"的组件通常没建模 → 读到 0，写进去也没反应
 * ------------------------------------------------------------ */
evidence_t check_debug_unit(check_raw_t *raw)
{
    raw->dwt_ctrl_before = DWT_CTRL;          /* 先读原始值（不改任何东西） */

    DEMCR |= DEMCR_TRCENA;                    /* 打开调试跟踪总开关 */
    DWT_CTRL |= DWT_CTRL_CYCCNTENA;           /* 让周期计数器开始计数 */
    raw->dwt_ctrl_after = DWT_CTRL;           /* 看看写进去了没有 */

    raw->cyccnt_first = DWT_CYCCNT;
    busy_delay(20000);                        /* 空转一会儿，给计数器加数的机会 */
    raw->cyccnt_second = DWT_CYCCNT;
    raw->cyccnt_delta = raw->cyccnt_second - raw->cyccnt_first;

    /* 两个判据同时成立才下结论，避免误判 */
    if (raw->dwt_ctrl_before == 0u && raw->cyccnt_delta == 0u) {
        return EVID_EMULATOR;
    }
    if (raw->dwt_ctrl_before != 0u && raw->cyccnt_delta != 0u) {
        return EVID_SILICON;
    }
    return EVID_UNKNOWN;
}

/* ------------------------------------------------------------
 *  检查 2：代码区（0x0003F000）是 RAM 还是 Flash
 *
 *  MPS2-AN385 上 0x00000000 起 4MB 是可读写的 ZBT SSRAM，程序就从这块 RAM 跑，
 *  所以"往代码区写一个数"能成功。
 *  真实 MCU 的 0x00000000 是 Flash：普通 store 指令写不进去
 *  （读回还是 0xFFFFFFFF 或原值），或者直接触发 BusFault。
 * ------------------------------------------------------------ */
evidence_t check_code_memory(check_raw_t *raw)
{
    volatile uint32_t *p = &_scratch_start;
    const uint32_t magic = 0xA5A55A5Au;

    raw->code_addr     = (uint32_t)p;
    raw->code_written  = magic;
    raw->code_faulted  = 0u;

    g_hardfault_flag = 0u;
    *p = magic;                       /* 若真芯片是 Flash，这一步可能抛异常 */
    raw->code_readback = *p;          /* 读回来比对 */
    raw->code_faulted  = g_hardfault_flag;

    if (raw->code_faulted != 0u) {
        return EVID_SILICON;          /* 写只读区抛异常 = 真芯片特征 */
    }
    if (raw->code_readback == magic) {
        return EVID_EMULATOR;         /* 写得进去 = 这段是 RAM */
    }
    return EVID_SILICON;              /* 写不进去 = 这段是 Flash */
}

/* ------------------------------------------------------------
 *  检查 3：UART 的"发送忙"标志 TXBF 会不会置位
 *
 *  为什么需要这一条：
 *    检查 2 只能区分"QEMU vs Flash 启动的典型 MCU"，
 *    而真实的 MPS2-AN385 开发板上 0x00000000 也是可写 SRAM，
 *    所以检查 2 区分不了"QEMU"和"真 AN385 板"。这一条补上缺口。
 *
 *  原理：
 *    串口是"串行"的：一个字节要按位一个个移出去。以 115200 波特率算，
 *    一个字节 ≈ 87 µs；在 25 MHz 的板子上 ≈ 2000+ 个 CPU 周期。
 *    在这段时间里，CMSDK UART 的 STATE.TXBF（发送缓冲满）必须为 1。
 *    这是物理约束，任何真实串口都躲不掉。
 *
 *    QEMU 只关心"字节有没有送到终端"，不模拟移位的耗时，
 *    所以 TXBF 恒为 0（实测：写之前、写完立刻、等一会儿，都是 0）。
 *
 *  为了让时间窗口足够宽，探测前把波特率分频调到最大（发送能慢到 0.4 秒）。
 * ------------------------------------------------------------ */
evidence_t check_uart_busy(check_raw_t *raw)
{
    uint32_t saved_baud = UART_BAUDDIV;

    raw->uart_idle_state = UART_STATE;        /* 空闲时：TXBF 应为 0（两边一样） */
    raw->uart_bauddiv    = 0x000FFFFFu;

    UART_BAUDDIV = raw->uart_bauddiv;         /* 调到最慢，把"发送中"拉长到约 0.4 秒 */
    UART_DATA    = 0x0Du;                     /* 写一个字节（回车符：终端上不显示字符） */
    raw->uart_busy_state = UART_STATE;        /* 立刻读：真硬件此刻 TXBF 一定是 1 */
    UART_BAUDDIV = saved_baud;                /* 马上恢复，别真的等 0.4 秒 */

    for (volatile uint32_t i = 0; i < 2000u; i++) {
        __asm volatile("nop");                /* 给发送完成留点时间 */
    }
    raw->uart_later_state = UART_STATE;       /* 过一会儿：应回到空闲 */

    if ((raw->uart_busy_state & UART_STATE_TXBF) != 0u) {
        return EVID_SILICON;                  /* 有"忙"状态 = 真硬件在移位 */
    }
    return EVID_EMULATOR;                     /* 永远不忙 = 没模拟发送时序 */
}

/* ------------------------------------------------------------
 *  参考项：访问一个"根本没有东西"的地址会怎样
 *
 *  原本以为这条能区分：真芯片必然 BusFault，模拟器可能静默返回 0。
 *  实测结果推翻了这个假设 —— QEMU 11.1.3 照样抛 BusFault
 *  （CFSR=0x00008200：PRECISERR + BFARVALID），和真芯片一致。
 *  所以它**不参与判决**，只作为"我们试过并否掉了"的证据保留，
 *  顺便展示 HardFault 的"可恢复探测"机制（记录现场 → 跳过出错指令 → 继续跑）。
 * ------------------------------------------------------------ */
evidence_t check_unmapped_access(check_raw_t *raw)
{
    const uint32_t probe = 0x60000000u;   /* MPS2 上没有任何器件映射在这里 */

    raw->unmapped_addr    = probe;
    raw->unmapped_faulted = 0u;
    raw->unmapped_cfsr    = 0u;
    raw->unmapped_value   = 0u;

    g_probe_faulted = 0u;
    g_probe_cfsr    = 0u;
    g_probe_active  = 1u;                 /* 告诉 Fault 处理函数：这是探测，别停机 */

    raw->unmapped_value = *(volatile uint32_t *)probe;

    g_probe_active = 0u;
    raw->unmapped_faulted = g_probe_faulted;
    raw->unmapped_cfsr    = g_probe_cfsr;

    if (raw->unmapped_faulted != 0u) {
        return EVID_SILICON;
    }
    return EVID_EMULATOR;
}
