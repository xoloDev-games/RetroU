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

static void check_tlb(unsigned long initial_status, unsigned long initial_bd,
                      unsigned long slot, int access, unsigned long address,
                      unsigned long expected_epc, unsigned long expected_bd,
                      unsigned long vector)
{
    Status = initial_status;
    Cause = initial_bd;
    EPC = 0x80003200;
    Context = 0xff80000f;
    interp_addr = 0x80001208;
    delay_slot = slot;
    skip_jump = 0;
    next_interupt = 100;

    TLB_refill_exception(address, access);

    assert(Status == (initial_status | 2));
    assert(EPC == expected_epc);
    assert(Cause == (expected_bd | ((access == 1 ? 3UL : 2UL) << 2)));
    assert(BadVAddr == address);
    assert(EntryHi == (address & 0xffffe000));
    assert(Context == (0xff80000f | ((address >> 9) & 0x007ffff0)));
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

    const unsigned long address = 0x12345678;
    const unsigned long refill = 0x80000000;
    const unsigned long general = 0x80000180;
    check_tlb(0, bd, 0, 0, address, 0x80001204, 0, refill);
    check_tlb(0, 0, 1, 1, address, 0x80001200, bd, refill);
    check_tlb(2, bd, 0, 0, address, 0x80003200, bd, general);
    check_tlb(2, 0, 3, 1, address, 0x80003200, 0, general);
    dynacore = 1;
    check_tlb(0, 0, 0, 2, address, address, 0, refill);
    check_tlb(2, bd, 0, 2, address, 0x80003200, bd, general);
    tlb_e[0].start_even = 0x12345000;
    tlb_e[0].end_even = 0x12345fff;
    check_tlb(0, 0, 0, 0, address, 0x80001204, 0, general);
    puts("OK: VR4300 TLB EPC, BD, EXL, fault registers and vector selection");
    return 0;
}
