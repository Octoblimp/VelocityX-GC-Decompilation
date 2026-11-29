/* Dolphin SDK program entry point: sets up the registers, copies and clears the data
   sections, starts the debugger if one is attached, then runs OSInit and main. */

#include <dolphin/os.h>

#pragma section code_type ".init"

typedef struct RomCopyInfo {
    u32 rom;
    u32 addr;
    u32 size;
} RomCopyInfo;

typedef struct BssInitInfo {
    u32 addr;
    u32 size;
} BssInitInfo;

/* Section tables and register bases, filled in by the linker. */
extern RomCopyInfo _rom_copy_info[];
extern BssInitInfo _bss_init_info[];
extern char _stack_addr[];
extern char _SDA_BASE_[];
extern char _SDA2_BASE_[];

void *memcpy(void *dst, const void *src, u32 n);
void *memset(void *dst, int val, u32 n);
void __flush_cache(void *addr, u32 size);
void __init_hardware(void);
void __init_user(void);
void InitMetroTRK(void);
void DBInit(void);
int main(int argc, char **argv);
void exit(int status);

static void __init_registers(void);
static void __init_data(void);

/* Resets the console when the boot pad report has the reset combination held. */
static void __check_pad3(void) {
    if ((*(u16 *)0x800030E4 & 0xEEF) == 0xEEF) {
        OSResetSystem(0, 0, 0);
    }
}

#pragma weak __start
asm void __start(void) {
    nofralloc
    bl __init_registers
    bl __init_hardware
    li r0, -1
    stwu r1, -8(r1)
    stw r0, 4(r1)
    stw r0, 0(r1)
    bl __init_data
    li r0, 0
    lis r6, 0x8000
    addi r6, r6, 0x44
    stw r0, 0(r6)

    /* Start MetroTRK when booted under a debug monitor (DVD device code 2 or 3). */
    lis r6, 0x8000
    addi r6, r6, 0xF4
    lwz r6, 0(r6)
    cmplwi r6, 0
    beq _no_bi2
    lwz r7, 0xC(r6)
    b _check_trk
_no_bi2:
    lis r5, 0x8000
    addi r5, r5, 0x34
    lwz r5, 0(r5)
    cmplwi r5, 0
    beq _goto_main
    lis r7, 0x8000
    addi r7, r7, 0x30E8
    lwz r7, 0(r7)
_check_trk:
    li r5, 0
    cmplwi r7, 2
    beq _trk
    cmplwi r7, 3
    bne _goto_main
    li r5, 1
_trk:
    lis r6, InitMetroTRK@ha
    addi r6, r6, InitMetroTRK@l
    mtlr r6
    blrl

    /* Relocate the argument vector from the boot info, if there is one. */
_goto_main:
    lis r6, 0x8000
    addi r6, r6, 0xF4
    lwz r5, 0(r6)
    cmplwi r5, 0
    beq+ _no_args
    lwz r6, 8(r5)
    cmplwi r6, 0
    beq+ _no_args
    add r6, r5, r6
    lwz r14, 0(r6)
    cmplwi r14, 0
    beq _no_args
    addi r15, r6, 4
    mtctr r14
_loop:
    addi r6, r6, 4
    lwz r7, 0(r6)
    add r7, r7, r5
    stw r7, 0(r6)
    bdnz _loop
    lis r5, 0x8000
    addi r5, r5, 0x34
    clrrwi r7, r15, 5
    stw r7, 0(r5)
    b _end_args
_no_args:
    li r14, 0
    li r15, 0
_end_args:
    bl DBInit
    bl OSInit
    lis r4, 0x8000
    addi r4, r4, 0x30E6
    lhz r3, 0(r4)
    andi. r5, r3, 0x8000
    beq _check_pad
    andi. r3, r3, 0x7FFF
    cmplwi r3, 1
    bne _skip_pad
_check_pad:
    bl __check_pad3
_skip_pad:
    bl __init_user
    mr r3, r14
    mr r4, r15
    bl main
    b exit
}

static asm void __init_registers(void) {
    nofralloc
    lis r1, _stack_addr@h
    ori r1, r1, _stack_addr@l
    lis r2, _SDA2_BASE_@h
    ori r2, r2, _SDA2_BASE_@l
    lis r13, _SDA_BASE_@h
    ori r13, r13, _SDA_BASE_@l
    blr
}

static inline void __copy_rom_section(void *dst, const void *src, u32 size) {
    if (size && dst != src) {
        memcpy(dst, src, size);
        __flush_cache(dst, size);
    }
}

static inline void __init_bss_section(void *dst, u32 size) {
    if (size) {
        memset(dst, 0, size);
    }
}

/* Copies each initialised section from ROM, then clears each .bss section. */
static void __init_data(void) {
    RomCopyInfo *dci;
    BssInitInfo *bii;

    dci = _rom_copy_info;
    while (TRUE) {
        if (dci->size == 0) {
            break;
        }
        __copy_rom_section((void *)dci->addr, (void *)dci->rom, dci->size);
        dci++;
    }

    bii = _bss_init_info;
    while (TRUE) {
        if (bii->size == 0) {
            break;
        }
        __init_bss_section((void *)bii->addr, bii->size);
        bii++;
    }
}
