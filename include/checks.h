#ifndef CHECKS_H
#define CHECKS_H

#include <stdint.h>

/* 一条检查给出的"证据" */
typedef enum {
    EVID_UNKNOWN = 0,
    EVID_EMULATOR = 1,
    EVID_SILICON = 2
} evidence_t;

/* 每条检查产生的原始数值，全部打印出来给评审看 */
typedef struct {
    /* 检查 1：调试子系统 DWT */
    uint32_t dwt_ctrl_before;
    uint32_t dwt_ctrl_after;
    uint32_t cyccnt_first;
    uint32_t cyccnt_second;
    uint32_t cyccnt_delta;

    /* 检查 2：代码区可写性 */
    uint32_t code_addr;
    uint32_t code_written;
    uint32_t code_readback;
    uint32_t code_faulted; /* 1 = 这次写访问触发了异常 */

    /* 检查 3：UART 发送忙标志（外设时序模型） */
    uint32_t uart_idle_state;
    uint32_t uart_busy_state;
    uint32_t uart_later_state;
    uint32_t uart_bauddiv;

    /* 参考项：未映射地址访问（不参与投票，见 docs/04） */
    uint32_t unmapped_addr;
    uint32_t unmapped_value;
    uint32_t unmapped_faulted; /* 1 = 读这个地址触发了 BusFault */
    uint32_t unmapped_cfsr;

    /* 参考信息 */
    uint32_t cpuid;
    uint32_t syst_calib;
} check_raw_t;

const char *evidence_name(evidence_t e);

/* 检查 1：DWT 调试单元是否存在、周期计数器是否在走 */
evidence_t check_debug_unit(check_raw_t *raw);

/* 检查 2：0x0003F000（代码区）到底是 RAM 还是 Flash */
evidence_t check_code_memory(check_raw_t *raw);

/* 检查 3：写一个字节后立刻读 UART 的"发送忙"标志，看它会不会置位
 *   —— 真硬件要花时间把位逐个移出去，这期间 TXBF 必为 1；
 *      不模拟时序的模拟器里，这个位永远是 0。 */
evidence_t check_uart_busy(check_raw_t *raw);

/* 参考项（不参与判决）：读一个未映射地址
 *   在 QEMU 上实测也会触发 BusFault，所以区分不了，留作"失败尝试"的证据 */
evidence_t check_unmapped_access(check_raw_t *raw);

#endif /* CHECKS_H */
