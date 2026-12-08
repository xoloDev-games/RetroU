#include <assert.h>
#include <stdio.h>

#include "r4300/r4300.h"
#include "r4300/macros.h"
#include "r4300/exception.h"

/* Machine state supplied to the real exception handler. */
int stop;
unsigned long reg_cop0[32];
unsigned long delay_slot, skip_jump, next_interupt;
unsigned long interp_addr, last_addr, dynacore;
tlb tlb_e[32];

void update_count(void) {}

static void check_general(unsigned long initial_status, unsigned long initial_cause,
                          unsigned long slot, unsigned long expected_epc,
                          unsigned long expected_cause)
{
    const unsigned long vector = 0x80000180;
    Status = initial_status;
    Cause = initial_cause;
    EPC = 0x80003200;
    interp_addr = 0x80001204;
    delay_slot = slot;
    skip_jump = 0;
    next_interupt = 100;

    exception_general();

    assert(Status == (initial_status | 2));
    assert(EPC == expected_epc);
    assert(Cause == expected_cause);
    assert(interp_addr == vector && last_addr == vector);
    assert(skip_jump == (slot ? vector : 0));
    assert(next_interupt == (slot ? 0 : 100));
}

int main(void)
{
    const unsigned long syscall = 8 << 2;
    const unsigned long bd = 0x80000000;
    check_general(0, syscall | bd, 0, 0x80001204, syscall);
    check_general(0, syscall, 1, 0x80001200, syscall | bd);
    check_general(0, syscall, 3, 0x80001200, syscall | bd);
    check_general(2, syscall | bd, 0, 0x80003200, syscall | bd);
    check_general(2, syscall, 1, 0x80003200, syscall);
    puts("OK: VR4300 general exception EPC, BD, EXL and delay-slot dispatch");
    return 0;
}
