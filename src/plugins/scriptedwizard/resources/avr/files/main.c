/*
 * Sample firmware for Code::Blocks AVR wizard projects.
 * ATmega2560 (Arduino Mega class): "Hello World" on USART0 every 500 ms,
 * onboard LED (pin 13 / PB7) on for 100 ms each cycle.
 * Open Serial Monitor at 9600 baud (IDE default) after upload.
 */

#include <avr/io.h>
#include <util/delay.h>

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#if defined(__AVR_ATmega2560__)

#define BAUD 9600
#include <util/setbaud.h>

#define LED_DDR   DDB7
#define LED_BIT   PB7

static void uart0_init(void)
{
#if USE_2X
    UCSR0A = (1 << U2X0);
#else
    UCSR0A = 0;
#endif
    UBRR0H = UBRRH_VALUE;
    UBRR0L = UBRRL_VALUE;
    UCSR0B = (1 << TXEN0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

static void uart0_putchar(char c)
{
    while (!(UCSR0A & (1 << UDRE0)))
        ;
    UDR0 = (uint8_t)c;
}

static void uart0_puts(const char *s)
{
    while (*s)
        uart0_putchar(*s++);
    while (!(UCSR0A & (1 << TXC0)))
        ;
    UCSR0A |= (1 << TXC0);
}

int main(void)
{
    DDRB |= (1 << LED_DDR);
    PORTB &= ~(1 << LED_BIT);
    uart0_init();
    _delay_ms(100);

    while (1)
    {
        uart0_puts("Hello World\r\n");

        PORTB |= (1 << LED_BIT);
        _delay_ms(100);
        PORTB &= ~(1 << LED_BIT);

        _delay_ms(400);
    }

    return 0;
}

#else

int main(void)
{
    while (1)
        ;
    return 0;
}

#endif