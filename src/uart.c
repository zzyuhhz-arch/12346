/* ============================================================
 *  uart.c —— CMSDK APB UART0 驱动（不用 printf，不用半主机）
 *
 *  "半主机"是指程序里执行 BKPT 指令，让调试器代做 printf。
 *  题目禁止它，所以我们自己往 UART 的 DATA 寄存器写字节。
 * ============================================================ */
#include "mps2_an385.h"
#include "uart.h"

void uart_init(void)
{
    /* TXEN 使能发送，RXEN 使能接收；BAUDDIV 在 QEMU 里不影响输出，
     * 真板子上按 24MHz/(BAUDDIV+1) 计算，这里填 16 只是形式完整。 */
    UART_CTRL = UART_CTRL_TXEN | UART_CTRL_RXEN;
    UART_BAUDDIV = 16;
}

/* 等待发送缓冲空。
 * 【重要坑】QEMU 的 CMSDK UART 模型并不完整模拟 TXBF（发送缓冲满）这个位，
 * 如果写成 while (UART_STATE & TXBF); 可能永远等不到它清零，程序就卡死。
 * 所以我们加了一个"最大等待次数"，等不到也继续写（模拟器不在乎，真硬件一般早就空了）。 */
static void uart_wait_tx(void)
{
    uint32_t guard = 0;
    while ((UART_STATE & UART_STATE_TXBF) != 0) {
        if (++guard > 100000u) {
            return; /* 超时：放弃等待，直接写 */
        }
    }
}

void uart_putc(char c)
{
    uart_wait_tx();
    UART_DATA = (uint32_t)(uint8_t)c;
}

void uart_puts(const char *s)
{
    while (*s) {
        if (*s == '\n') {      /* 终端要的是 \r\n，只发 \n 会"阶梯状"排版 */
            uart_putc('\r');
        }
        uart_putc(*s++);
    }
}

void uart_puthex(uint32_t v, int width)
{
    static const char digits[] = "0123456789ABCDEF";
    char buf[8];
    int i;

    for (i = 0; i < 8; i++) {
        buf[7 - i] = digits[v & 0xFu];
        v >>= 4;
    }
    uart_puts("0x");
    for (i = 8 - width; i < 8; i++) {
        if (i >= 0) {
            uart_putc(buf[i]);
        }
    }
}

void uart_putdec(uint32_t v)
{
    char buf[10];
    int n = 0;

    if (v == 0) {
        uart_putc('0');
        return;
    }
    while (v > 0 && n < 10) {
        buf[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    }
    while (n > 0) {
        uart_putc(buf[--n]);
    }
}

void uart_print_kv(const char *tag, uint32_t addr, uint32_t value)
{
    uart_puts(tag);
    uart_puts(" @");
    uart_puthex(addr, 8);
    uart_puts(" = ");
    uart_puthex(value, 8);
}
