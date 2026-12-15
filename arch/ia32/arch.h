/* SPDX-License-Identifier: MIT */
#ifndef BSP_ARCH_H
#define BSP_ARCH_H

static inline void arch_disable_interrupts(void)
{
    __asm volatile ("cli" ::: "memory");
}

#endif
