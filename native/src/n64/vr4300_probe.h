#ifndef RETROU_VR4300_PROBE_H
#define RETROU_VR4300_PROBE_H

#include <stdint.h>

enum {
    VR4300_PROBE_OFFSET = 0x1000,
    VR4300_PROBE_VECTOR = 0x180,
    VR4300_PROBE_TLB_HANDLER = 0x200,
    VR4300_PROBE_CODE = 0x3000,
    VR4300_PROBE_DONE = 39,
    VR4300_PROBE_MAGIC = 0x600d
};

/* Executed from SP DMEM at a4000040 after cpu_init. Results go to KSEG0
 * RDRAM at 80001000 in execution order, followed by the completion word. */
static const uint32_t vr4300_probe[] = {
    0x3c108000, /* lui   s0,0x8000 */
    0x6408ffff, /* daddiu t0,zero,-1 */
    0x0008483c, /* dsll32 t1,t0,0 */
    0x65290001, /* daddiu t1,t1,1 */
    0xfe091000, /* sd    t1,0x1000(s0) */
    0x240a0000, /* addiu t2,zero,0 */
    0x11080002, /* beq   t0,t0,taken */
    0x254a0007, /* addiu t2,t2,7 (delay slot) */
    0x254a0063, /* addiu t2,t2,99 (skipped) */
    0xae0a1008, /* taken: sw t2,0x1008(s0) */
    0x154a0002, /* bne   t2,t2,after */
    0x254a0003, /* addiu t2,t2,3 (delay slot) */
    0x254a0002, /* addiu t2,t2,2 (fallthrough) */
    0xae0a100c, /* after: sw t2,0x100c(s0) */
    0x240b0081, /* addiu t3,zero,0x81 */
    0xa20b1080, /* sb    t3,0x1080(s0) */
    0x820c1080, /* lb    t4,0x1080(s0) */
    0x920d1080, /* lbu   t5,0x1080(s0) */
    0xae0c1010, /* sw    t4,0x1010(s0) */
    0xae0d1014, /* sw    t5,0x1014(s0) */
    0x26111018, /* addiu s1,s0,0x1018 (handler's result cursor) */
    0x3c0fa400, /* lui   t7,0xa400 */
    0x35ef00a0, /* ori   t7,t7,0x00a0 (first return address) */
    0x0000000c, /* syscall at a400009c */
    0x35ef00b0, /* ori   t7,t7,0x00b0 (second return address) */
    0x10000002, /* beq   zero,zero,after_syscalls at a40000a4 */
    0x0000000c, /* syscall at a40000a8 (delay slot) */
    0x00000000, /* nop (skipped) */
    0x40086000, /* after_syscalls: mfc0 t0,Status */
    0x31080002, /* andi  t0,t0,2 (EXL after ERET) */
    0xae081030, /* sw    t0,0x1030(s0) */
    /* Cause.BD is still set by the delay-slot syscall. Re-enter EXL and
     * seed the outer EPC, then issue a load from an unmapped address. */
    0x26111034, /* addiu s1,s0,0x1034 (TLB result cursor) */
    0x40086000, /* mfc0  t0,Status */
    0x35080002, /* ori   t0,t0,2 */
    0x40886000, /* mtc0  t0,Status */
    0x3c0fa400, /* lui   t7,0xa400 */
    0x35ef00e8, /* ori   t7,t7,0x00e8 */
    0x408f7000, /* mtc0  t7,EPC */
    0x3c0c1234, /* lui   t4,0x1234 */
    0x358c5678, /* ori   t4,t4,0x5678 */
    0x8d8d0000, /* lw    t5,0(t4) at a40000e0 (nested TLB fault) */
    0x00000000, /* nop */
    /* ERET cleared EXL. A different unmapped load now uses refill vector. */
    0x3c0fa400, /* lui   t7,0xa400 at a40000e8 */
    0x35ef00fc, /* ori   t7,t7,0x00fc */
    0x3c0c2345, /* lui   t4,0x2345 */
    0x358c678c, /* ori   t4,t4,0x678c */
    0x8d8d0000, /* lw    t5,0(t4) at a40000f8 (first-level TLB fault) */
    0x40086000, /* mfc0  t0,Status at a40000fc */
    0x31080002, /* andi  t0,t0,2 (EXL after ERET) */
    0xae08106c, /* sw    t0,0x106c(s0) */
    /* Run cached code twice, then modify it through the uncached alias
     * and explicitly invalidate the cached instruction before calling it. */
    0x36143000, /* ori   s4,s0,0x3000 (80003000) */
    0x0280f809, /* jalr  ra,s4 */
    0x00000000, /* nop */
    0xae021070, /* sw    v0,0x1070(s0) */
    0x0280f809, /* jalr  ra,s4 */
    0x00000000, /* nop */
    0xae021074, /* sw    v0,0x1074(s0) */
    0x3c15a000, /* lui   s5,0xa000 */
    0x3c082402, /* lui   t0,0x2402 */
    0x3508002a, /* ori   t0,t0,0x002a (addiu v0,zero,42) */
    0xaea83000, /* sw    t0,0x3000(s5) */
    0x0000000f, /* sync */
    0xbe900000, /* cache 0x10,0(s4) (Hit Invalidate I) */
    0x0280f809, /* jalr  ra,s4 */
    0x00000000, /* nop */
    0xae021078, /* sw    v0,0x1078(s0) */
    /* SP DMA: RDRAM 4000 -> DMEM 0800 -> RDRAM 4008, eight bytes. */
    0x3c08a404, /* lui   t0,0xa404 (SP registers) */
    0x24090800, /* addiu t1,zero,0x0800 */
    0xad090000, /* sw    t1,0(t0) (SP_MEM_ADDR) */
    0x240a4000, /* addiu t2,zero,0x4000 */
    0xad0a0004, /* sw    t2,4(t0) (SP_DRAM_ADDR) */
    0x240b0007, /* addiu t3,zero,7 */
    0xad0b0008, /* sw    t3,8(t0) (SP_RD_LEN) */
    0xad090000, /* sw    t1,0(t0) */
    0x240a4008, /* addiu t2,zero,0x4008 */
    0xad0a0004, /* sw    t2,4(t0) */
    0xad0b000c, /* sw    t3,12(t0) (SP_WR_LEN) */
    0x8e094008, /* lw    t1,0x4008(s0) */
    0x8e0a400c, /* lw    t2,0x400c(s0) */
    0xae09107c, /* sw    t1,0x107c(s0) */
    0xae0a1080, /* sw    t2,0x1080(s0) */
    /* SI DMA: read 64 bytes from PIF, wait for IRQ, then acknowledge it. */
    0x3c08a480, /* lui   t0,0xa480 (SI registers) */
    0x3c0da430, /* lui   t5,0xa430 (MI registers) */
    0x240a4100, /* addiu t2,zero,0x4100 */
    0xad0a0000, /* sw    t2,0(t0) (SI_DRAM_ADDR) */
    0x3c0b1fc0, /* lui   t3,0x1fc0 */
    0x356b07c0, /* ori   t3,t3,0x07c0 */
    0x400e4800, /* mfc0  t6,Count */
    0xae0e10a0, /* sw    t6,0x10a0(s0) */
    0xad0b0004, /* sw    t3,4(t0) (SI_PIF_ADDR_RD64B) */
    0x8d090018, /* lw    t1,24(t0) (SI_STATUS) */
    0x31291000, /* andi  t1,t1,0x1000 */
    0xae091084, /* sw    t1,0x1084(s0) (before IRQ) */
    0x8d090018, /* poll: lw t1,24(t0) */
    0x31291000, /* andi  t1,t1,0x1000 */
    0x1120fffd, /* beq   t1,zero,poll */
    0x00000000, /* nop */
    0x400e4800, /* mfc0  t6,Count */
    0xae0e10a4, /* sw    t6,0x10a4(s0) */
    0xae091088, /* sw    t1,0x1088(s0) */
    0x8daa0008, /* lw    t2,8(t5) (MI_INTR) */
    0x314a0002, /* andi  t2,t2,2 */
    0xae0a108c, /* sw    t2,0x108c(s0) */
    0xad000018, /* sw    zero,24(t0) (acknowledge) */
    0x8d090018, /* lw    t1,24(t0) */
    0x31291000, /* andi  t1,t1,0x1000 */
    0xae091090, /* sw    t1,0x1090(s0) */
    0x8daa0008, /* lw    t2,8(t5) */
    0x314a0002, /* andi  t2,t2,2 */
    0xae0a1094, /* sw    t2,0x1094(s0) */
    0x8e09413c, /* lw    t1,0x413c(s0) (last DMA word) */
    0xae091098, /* sw    t1,0x1098(s0) */
    0x240e600d, /* addiu t6,zero,0x600d */
    0xae0e109c, /* sw    t6,0x109c(s0) */
    0x1000ffff, /* wait: beq zero,zero,wait */
    0x00000000  /* nop */
};

/* Called at 80003000, on a different page from the caller and results. */
static const uint32_t vr4300_probe_code[] = {
    0x24020007, /* addiu v0,zero,7 */
    0x03e00008, /* jr    ra */
    0x00000000  /* nop */
};

/* RSP IMEM: two vector loads, signed saturating add, store and break. */
static const uint32_t vr4300_rsp_code[] = {
    0xc8012010, /* lqv v1[0],0x100(zero) */
    0xc8022011, /* lqv v2[0],0x110(zero) */
    0x4a0208d0, /* vadd v3,v1,v2 (all eight lanes) */
    0xe8032012, /* sqv v3[0],0x120(zero) */
    0x0000000d  /* break */
};

static const uint32_t vr4300_rsp_vectors[] = {
    0x00000001, 0x7fff8000, 0x0004fff9, 0x0064ff9c,
    0x002a0002, 0x0001ffff, 0x00060002, 0xff9c0064
};

/* At 80000000, record entry via the refill vector in the jump delay slot. */
static const uint32_t vr4300_probe_refill[] = {
    0x08000080, /* j     0x80000200 */
    0x24130000  /* addiu s3,zero,0 */
};

/* General vector at 80000180. Route SYSCALL and nested TLB loads separately. */
static const uint32_t vr4300_probe_handler[] = {
    0x400a6800, /* mfc0  t2,Cause */
    0x314a007c, /* andi  t2,t2,0x007c */
    0x240b0020, /* addiu t3,zero,0x20 */
    0x114b0003, /* beq   t2,t3,syscall_handler */
    0x00000000, /* nop */
    0x08000080, /* j     0x80000200 */
    0x24130180, /* addiu s3,zero,0x180 */
    0x401a7000, /* mfc0  k0,EPC */
    0x401b6800, /* mfc0  k1,Cause */
    0x40086000, /* mfc0  t0,Status */
    0x3c098000, /* lui   t1,0x8000 */
    0x3529007c, /* ori   t1,t1,0x007c (Cause.BD | ExcCode) */
    0x0369d824, /* and   k1,k1,t1 */
    0x31080002, /* andi  t0,t0,2 (EXL in the handler) */
    0xae3a0000, /* sw    k0,0(s1) */
    0xae3b0004, /* sw    k1,4(s1) */
    0xae280008, /* sw    t0,8(s1) */
    0x2631000c, /* addiu s1,s1,12 */
    0x408f7000, /* mtc0  t7,EPC */
    0x00000000, /* nop */
    0x00000000, /* nop */
    0x00000000, /* nop */
    0x42000018  /* eret */
};

/* Shared TLB handler at 80000200. Capture CP0 state before changing EPC. */
static const uint32_t vr4300_probe_tlb[] = {
    0x401a7000, /* mfc0  k0,EPC */
    0x401b6800, /* mfc0  k1,Cause */
    0x40086000, /* mfc0  t0,Status */
    0x3c098000, /* lui   t1,0x8000 */
    0x3529007c, /* ori   t1,t1,0x007c */
    0x0369d824, /* and   k1,k1,t1 */
    0x31080002, /* andi  t0,t0,2 */
    0xae330000, /* sw    s3,0(s1) */
    0xae3a0004, /* sw    k0,4(s1) */
    0xae3b0008, /* sw    k1,8(s1) */
    0xae28000c, /* sw    t0,12(s1) */
    0x400a4000, /* mfc0  t2,BadVAddr */
    0x400b2000, /* mfc0  t3,Context */
    0x400c5000, /* mfc0  t4,EntryHi */
    0xae2a0010, /* sw    t2,16(s1) */
    0xae2b0014, /* sw    t3,20(s1) */
    0xae2c0018, /* sw    t4,24(s1) */
    0x2631001c, /* addiu s1,s1,28 */
    0x408f7000, /* mtc0  t7,EPC */
    0x00000000, /* nop */
    0x00000000, /* nop */
    0x00000000, /* nop */
    0x42000018  /* eret */
};

#endif
