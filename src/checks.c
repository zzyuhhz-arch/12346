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
