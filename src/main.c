/* ============================================================
 *  main.c —— 主流程：开机横幅 → 三种检测 → 输出原始值 → 给出判决
 * ============================================================ */
#include <stdint.h>
#include "mps2_an385.h"
#include "uart.h"
#include "checks.h"

/* 放静态区（.bss），避免局部结构体零初始化时编译器调用 memset
 * —— 我们是 -nostdlib，没有 libc 的 memset。 */
static check_raw_t g_raw;

/* 【故意】放一个有初值的全局变量：它会进 .data 段（初值存在 CODE 区，运行时搬到 RAM）。
 * 如果 Reset_Handler 里的搬运循环写错了，这里打印出来就不是 0x12345678，
 * 而会是 0 或随机值 —— 这是最便宜的"启动代码自检"。
 * 注意：不能加 static。加了 static 之后 -O2 会发现"没人改它"，
 * 直接把常量折叠进指令里，这个变量就根本不会进 .data 段了（我第一次就踩了这个坑）。 */
uint32_t g_data_probe = 0x12345678u;

static void banner(void)
{
    uart_puts("\r\n");
    uart_puts("==================================================================\r\n");
    uart_puts("  E1  Cortex-M3 bare-metal firmware  (QEMU machine: mps2-an385)\r\n");
    uart_puts("  build " __DATE__ " " __TIME__ "\r\n");
    uart_puts("  no SDK / no HAL / no RTOS / no semihosting\r\n");
    uart_puts("==================================================================\r\n");
    uart_puts("\r\n[uart] TX ok: this line itself is the proof\r\n");
    uart_puts("[init] .data probe = "); uart_puthex(g_data_probe, 8);
    uart_puts("  (must be 0x12345678, proves Reset_Handler copied .data)\r\n");
}

static void print_ref(void)
{
    uart_puts("\r\n--- 0) reference values -------------------------------------------\r\n");
    uart_puts("CPUID      "); uart_puthex(SCB_CPUID, 8);
    uart_puts("  (Cortex-M3 part 0xC23 -> real value 0x410FC231, no help)\r\n");
    uart_puts("SYST_CALIB "); uart_puthex(SYST_CALIB, 8);
    uart_puts("  (TENMS, nonzero here, no help either)\r\n");
}

static void print_check1(evidence_t e)
{
    uart_puts("\r\n--- 1) debug unit (DWT) ------------------------------------------\r\n");
    uart_puts("DWT_CTRL before  "); uart_puthex(g_raw.dwt_ctrl_before, 8);
    uart_puts("   (real M3 reset value 0x40000000)\r\n");
    uart_puts("DWT_CTRL after   "); uart_puthex(g_raw.dwt_ctrl_after, 8);
    uart_puts("   (after DEMCR.TRCENA + CYCCNTENA)\r\n");
    uart_puts("CYCCNT  first    "); uart_puthex(g_raw.cyccnt_first, 8); uart_puts("\r\n");
    uart_puts("CYCCNT  second   "); uart_puthex(g_raw.cyccnt_second, 8);
    uart_puts("   delta = "); uart_putdec(g_raw.cyccnt_delta); uart_puts("\r\n");
    uart_puts("check1 verdict   "); uart_puts(evidence_name(e)); uart_puts("\r\n");
}

static void print_check2(evidence_t e)
{
    uart_puts("\r\n--- 2) code region: RAM or flash? --------------------------------\r\n");
    uart_puts("target  "); uart_puthex(g_raw.code_addr, 8);
    uart_puts("   (inside the 0x00000000 code region)\r\n");
    uart_puts("write   "); uart_puthex(g_raw.code_written, 8); uart_puts("\r\n");
    uart_puts("read    "); uart_puthex(g_raw.code_readback, 8);
    uart_puts("   (equal -> RAM; differs -> flash)\r\n");
    uart_puts("fault   "); uart_putdec(g_raw.code_faulted);
    uart_puts("   (1 = store raised BusFault/HardFault)\r\n");
    uart_puts("check2 verdict   "); uart_puts(evidence_name(e)); uart_puts("\r\n");
}

static void print_check3(evidence_t e)
{
    uart_puts("\r\n--- 3) UART transmit timing --------------------------------------\r\n");
    uart_puts("STATE idle          "); uart_puthex(g_raw.uart_idle_state, 8); uart_puts("\r\n");
    uart_puts("BAUDDIV for probe   "); uart_puthex(g_raw.uart_bauddiv, 8);
    uart_puts("  (~23 baud: one byte takes ~0.4 s)\r\n");
    uart_puts("STATE during TX     "); uart_puthex(g_raw.uart_busy_state, 8);
    uart_puts("  (bit0 = TXBF, real chip MUST be 1 here)\r\n");
    uart_puts("STATE later         "); uart_puthex(g_raw.uart_later_state, 8); uart_puts("\r\n");
    uart_puts("check3 verdict   "); uart_puts(evidence_name(e)); uart_puts("\r\n");
}

/* 参考项：试过但不能用来区分（详见 docs/04-失败尝试.md） */
static void print_reference_probe(evidence_t e)
{
    uart_puts("\r\n--- ref) unmapped address 0x60000000 (tried, NOT used) -----------\r\n");
    uart_puts("read    "); uart_puthex(g_raw.unmapped_value, 8);
    uart_puts("   fault = "); uart_putdec(g_raw.unmapped_faulted);
    uart_puts("   CFSR = "); uart_puthex(g_raw.unmapped_cfsr, 8);
    uart_puts("\r\n");
    uart_puts("note: QEMU raises BusFault too (same as silicon), verdict ");
    uart_puts(evidence_name(e));
    uart_puts(" -- therefore excluded from voting\r\n");
}

int main(void)
{
    evidence_t c1, c2, c3, ref;
    int emu = 0, sil = 0;
    const char *verdict;

    uart_init();
    banner();
    print_ref();

    /* 三条参与投票的独立检查 */
    c1 = check_debug_unit(&g_raw);
    print_check1(c1);

    c2 = check_code_memory(&g_raw);
    print_check2(c2);

    c3 = check_uart_busy(&g_raw);
    print_check3(c3);

    /* 一条"试过但无效"的参考项 */
    ref = check_unmapped_access(&g_raw);
    print_reference_probe(ref);

    /* 汇总：每条检查一票 */
    if (c1 == EVID_EMULATOR) emu++;
    else if (c1 == EVID_SILICON) sil++;
    if (c2 == EVID_EMULATOR) emu++;
    else if (c2 == EVID_SILICON) sil++;
    if (c3 == EVID_EMULATOR) emu++;
    else if (c3 == EVID_SILICON) sil++;

    if (emu == 3) {
        verdict = "QEMU emulator (mps2-an385)";
    } else if (sil == 3) {
        verdict = "real Cortex-M3 silicon";
    } else if (emu > sil) {
        verdict = "probably emulator (partial evidence)";
    } else if (sil > emu) {
        verdict = "probably real chip (partial evidence)";
    } else {
        verdict = "undecided (checks disagree)";
    }

    uart_puts("\r\n==================================================================\r\n");
    uart_puts("  VERDICT: ");
    uart_puts(verdict);
    uart_puts("\r\n  evidence: emulator=");
    uart_putdec((uint32_t)emu);
    uart_puts("  real-chip=");
    uart_putdec((uint32_t)sil);
    uart_puts("  (each check = 1 vote)\r\n");
    uart_puts("==================================================================\r\n");
    uart_puts("\r\n[halt] Ctrl-A then X to quit QEMU.\r\n");

    for (;;) {
        __asm volatile("nop");
    }
}
