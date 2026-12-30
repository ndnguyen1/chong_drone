#ifndef UART_H
#define UART_H

#ifdef __cplusplus
extern "C" {
#endif

void uart1_init(void);
void uart1_putc(char c);
void uart1_puts(const char *s);

#ifdef __cplusplus
}
#endif

#endif /* UART_H */
