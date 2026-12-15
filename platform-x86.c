/* SPDX-License-Identifier: MIT */

#include "FreeRTOS.h"
#include "platform.h"

#define COM1 0x3f8
#define PIT_HZ 1193182U
#define PIT_COUNT 11932U
#define APIC_REGISTER(offset) (*(volatile uint32_t *)(0xfee00000U + (offset)))

uint32_t ulPlatformAPICClockHz;

static inline void outb(uint16_t port, uint8_t value)
{
    __asm volatile ("outb %0, %1" :: "a" (value), "Nd" (port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;

    __asm volatile ("inb %1, %0" : "=a" (value) : "Nd" (port));
    return value;
}

void uart_putc(char value)
{
    while (!(inb(COM1 + 5) & 0x20))
        ;
    outb(COM1, (uint8_t)value);
}

int uart_getc(void)
{
    return (inb(COM1 + 5) & 1) ? inb(COM1) : -1;
}

static void setup_exceptions(void)
{
    struct idt_entry {
        uint16_t low;
        uint16_t selector;
        uint8_t zero;
        uint8_t flags;
        uint16_t high;
    };
    struct {
        uint16_t limit;
        struct idt_entry *entries;
    } __attribute__((packed)) idt;
    extern const uintptr_t xPlatformExceptionHandlers[32];
    extern void vPortSetupIDT(void);

    /* Populate the port's own IDT; its scheduler setup preserves these gates. */
    vPortSetupIDT();
    __asm volatile ("sidt %0" : "=m" (idt));
    for (unsigned int vector = 0; vector < 32; ++vector) {
        uintptr_t handler = xPlatformExceptionHandlers[vector];
        idt.entries[vector] = (struct idt_entry) {
            .low = handler & 0xffff,
            .selector = 0x08,
            .flags = 0x8e,
            .high = handler >> 16,
        };
    }
}

static void wait_pit(unsigned int high)
{
    for (unsigned int retries = 0; retries < 10000000; ++retries) {
        if (!!(inb(0x61) & 0x20) == high)
            return;
    }
    vPlatformAssert("PIT calibration timed out", 0);
}

static void calibrate_apic(void)
{
    uint32_t eax, ebx, ecx, edx;
    uint8_t speaker = inb(0x61);

    __asm volatile ("cpuid" : "=a" (eax), "=b" (ebx), "=c" (ecx),
                    "=d" (edx) : "a" (1), "c" (0));
    configASSERT(edx & (1U << 9));
    __asm volatile ("rdmsr" : "=a" (eax), "=d" (edx) : "c" (0x1b));
    configASSERT((eax & 0xfffff000U) == 0xfee00000U && edx == 0);
    eax = (eax | (1U << 11)) & ~(1U << 10);
    __asm volatile ("wrmsr" :: "a" (eax), "d" (edx), "c" (0x1b));

    APIC_REGISTER(0x320) = 1U << 16;
    APIC_REGISTER(0x3e0) = 3; /* Divide by 16, matching the FreeRTOS port. */
    outb(0x61, speaker & ~3U);
    outb(0x43, 0xb0);
    outb(0x42, PIT_COUNT & 0xff);
    outb(0x42, PIT_COUNT >> 8);
    wait_pit(0);
    APIC_REGISTER(0x380) = 0xffffffffU;
    outb(0x61, (speaker & ~2U) | 1U);
    wait_pit(1);
    uint32_t elapsed = 0xffffffffU - APIC_REGISTER(0x390);
    APIC_REGISTER(0x380) = 0;
    outb(0x61, speaker);

    configASSERT(elapsed > 0 && elapsed < 0x0fffffffU);
    uint64_t frequency = (uint64_t)elapsed * 16U * PIT_HZ / PIT_COUNT;
    configASSERT(frequency > 0 && frequency <= UINT32_MAX);
    ulPlatformAPICClockHz = (uint32_t)frequency;
}

void vPlatformInit(void)
{
    outb(COM1 + 1, 0);
    outb(COM1 + 3, 0x80);
    outb(COM1, 1);
    outb(COM1 + 1, 0);
    outb(COM1 + 3, 3);
    outb(COM1 + 2, 0xc7);
    outb(COM1 + 4, 3);
    outb(0x21, 0xff);
    outb(0xa1, 0xff);
    setup_exceptions();
    calibrate_apic();
}
