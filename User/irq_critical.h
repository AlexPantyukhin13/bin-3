/******************************************************************************
 * File: irq_critical.h
 * Description: Interrupt-state-preserving critical sections (RISC-V, CH32).
 *
 * A bare __disable_irq()/__enable_irq() pair unconditionally re-enables
 * interrupts on exit -- wrong if the caller already had them disabled
 * (nested critical sections, calls from an ISR). enter_critical() atomically
 * reads mstatus and clears MIE in a single csrrc instruction;
 * exit_critical() restores only what was set on entry.
 *
 * Usage:
 *     uint32_t s = enter_critical();
 *     ... shared-data access ...
 *     exit_critical(s);
 ******************************************************************************/

#ifndef __IRQ_CRITICAL_H
#define __IRQ_CRITICAL_H

#include <stdint.h>

#define MSTATUS_MIE 0x8UL

static inline uint32_t enter_critical(void)
{
    uint32_t prev;
    /* "memory" clobber = compiler barrier: no memory access may be
       reordered into/out of the critical section by the optimizer. */
    __asm volatile ("csrrc %0, mstatus, %1"
                    : "=r"(prev) : "r"(MSTATUS_MIE) : "memory");
    return prev;
}

static inline void exit_critical(uint32_t prev)
{
    if(prev & MSTATUS_MIE)  /* MIE was set on entry -- re-enable */
    {
        __asm volatile ("csrs mstatus, %0" : : "r"(MSTATUS_MIE) : "memory");
    }
}

#endif /* __IRQ_CRITICAL_H */
