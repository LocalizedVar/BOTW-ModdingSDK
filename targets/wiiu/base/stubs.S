// Room for the code that hooks need (hook.cpp writes it), and what is the same for all of them.
//
// The game's compiler keeps two small numbers in one floating point register and expects f14 to f31 to come back whole. Ours only saves the first
// of the two, so both routines here take care of the second. psq_st and psq_l, which our assembler doesn't know, are written as numbers.

.macro save_pair n, at
    .long 60 << 26 | \n << 21 | 1 << 16 | (\at)
.endm
.macro load_pair n, at
    .long 56 << 26 | \n << 21 | 1 << 16 | (\at)
.endm
#define PRESERVED 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
#define ALL 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, PRESERVED

    .section .text.stubs, "ax"
    .balign 32
    .globl g_Stubs
g_Stubs:                                       // 128 hooks of 16 words
    .fill 2048, 4, 0x7FE00008
    .globl g_Places
g_Places:                                      // 160 places of 28 words
    .fill 4480, 4, 0x7FE00008

// Calls the function in r12 with everything as the caller left it, also up to 16 words of arguments on the stack.
    .globl g_CallOurs
g_CallOurs:
    stwu 1, -368(1)
    mflr 0
    stw 0, 372(1)
    .irp n, PRESERVED
    save_pair \n, 72+(\n-14)*16
    stfd \n, 80 + (\n - 14) * 16(1)
    .endr
    .irp n, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
    lwz 0, 376 + \n * 4(1)
    stw 0, 8 + \n * 4(1)
    .endr
    mtctr 12
    bctrl
    .irp n, PRESERVED
    load_pair \n, 72+(\n-14)*16
    lfd \n, 80 + (\n - 14) * 16(1)
    .endr
    lwz 0, 372(1)
    mtlr 0
    addi 1, 1, 368
    blr

// For a place inside a function. The stub has made room for base::Registers at r1 + 8 and put r0, r12 and lr there; the handler is in r12, its number in r0.
#define R(n) 8 + (n) * 4(1)
#define F(n) 136 + (n) * 8(1)
#define MORE(n) 648 + (n) * 4(1)
    .globl g_SaveAndCall
g_SaveAndCall:
    clrlwi 0, 0, 16
    stw 0, MORE(4)
    .irp n, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
    stw \n, R(\n)
    .endr
    addi 3, 1, 672
    stw 3, R(1)
    mfcr 3
    stw 3, MORE(0)
    mfxer 3
    stw 3, MORE(1)
    mfctr 3
    stw 3, MORE(2)
    .irp n, ALL
    stfd \n, F(\n)
    save_pair \n, 392+\n*8
    .endr
    mflr 31                                    // back into the stub. The handler keeps r31
    addi 3, 1, 8
    mtctr 12
    bctrl
    mtlr 31
    .irp n, ALL
    load_pair \n, 392+\n*8
    lfd \n, F(\n)
    .endr
    lwz 3, MORE(0)
    mtcrf 255, 3
    lwz 3, MORE(1)
    mtxer 3
    lwz 3, MORE(2)
    mtctr 3
    .irp n, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
    lwz \n, R(\n)
    .endr
    blr
