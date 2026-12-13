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

    /* 参考信息 */
    uint32_t cpuid;
    uint32_t syst_calib;
} check_raw_t;

const char *evidence_name(evidence_t e);

/* 检查 1：DWT 调试单元是否存在、周期计数器是否在走 */
evidence_t check_debug_unit(check_raw_t *raw);

/* 检查 2：0x0003F000（代码区）到底是 RAM 还是 Flash */
evidence_t check_code_memory(check_raw_t *raw);

#endif /* CHECKS_H */
