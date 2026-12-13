#ifndef UART_H
#define UART_H

#include <stdint.h>

void uart_init(void);
void uart_putc(char c);
void uart_puts(const char *s);

/* 打印十六进制。width=8 时补零成 0x00000000 形式，方便和手册对照 */
void uart_puthex(uint32_t v, int width);
/* 打印十进制（无符号） */
void uart_putdec(uint32_t v);

/* "tag = 0xVALUE" 这种统一格式，写检测报告用 */
void uart_print_kv(const char *tag, uint32_t addr, uint32_t value);

#endif /* UART_H */
