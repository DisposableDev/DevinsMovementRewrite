#include <PR/ultratypes.h>
#include <stdio.h>

#include "sm64.h"
#include "macros.h"
#include "farcall.h"

#include "crash_screen.h"
#include "disasm.h"
#include "map_parser.h"

static char insn_as_string[100];

// Primary opcodes and SPECIAL function codes are both six bits. Empty entries
// fall back to the original instruction word on the crash page.
enum OperandFormat {
    MEMORY,
    FPU_MEMORY,
    IMMEDIATE,
    BRANCH,
    BRANCH_ZERO,
    LUI,
    J,
    JAL,
    JALR,
    RD_RS_RT,
    RD_RT_RS,
    RD,
    RS,
    RS_RT,
    SHIFT,
    TNE,
    SYSCALL,
};

struct Instruction {
    char name[8];
    u8 operands;
};

static const struct Instruction sOpcodes[64] = {
    [0x02] = { "j", J },
    [0x03] = { "jal", JAL },
    [0x04] = { "beq", BRANCH },
    [0x05] = { "bne", BRANCH },
    [0x06] = { "blez", BRANCH_ZERO },
    [0x07] = { "bgtz", BRANCH_ZERO },
    [0x08] = { "addi", IMMEDIATE },
    [0x09] = { "addiu", IMMEDIATE },
    [0x0A] = { "slti", IMMEDIATE },
    [0x0B] = { "sltiu", IMMEDIATE },
    [0x0C] = { "andi", IMMEDIATE },
    [0x0D] = { "ori", IMMEDIATE },
    [0x0E] = { "xori", IMMEDIATE },
    [0x0F] = { "lui", LUI },
    [0x14] = { "beql", BRANCH },
    [0x15] = { "bnel", BRANCH },
    [0x16] = { "blezl", BRANCH_ZERO },
    [0x17] = { "bgtzl", BRANCH_ZERO },
    [0x18] = { "daddi", IMMEDIATE },
    [0x19] = { "daddiu", IMMEDIATE },
    [0x20] = { "lb", MEMORY },
    [0x21] = { "lh", MEMORY },
    [0x22] = { "lwl", MEMORY },
    [0x23] = { "lw", MEMORY },
    [0x24] = { "lbu", MEMORY },
    [0x25] = { "lhu", MEMORY },
    [0x26] = { "lwr", MEMORY },
    [0x28] = { "sb", MEMORY },
    [0x29] = { "sh", MEMORY },
    [0x2A] = { "swl", MEMORY },
    [0x2B] = { "sw", MEMORY },
    [0x2E] = { "swr", MEMORY },
    [0x30] = { "ll", MEMORY },
    [0x31] = { "lwc1", FPU_MEMORY },
    [0x35] = { "ldc1", FPU_MEMORY },
    [0x37] = { "ld", MEMORY },
    [0x38] = { "sc", MEMORY },
    [0x39] = { "swc1", FPU_MEMORY },
    [0x3C] = { "scd", MEMORY },
    [0x3D] = { "sdc1", FPU_MEMORY },
    [0x3F] = { "sd", MEMORY },
};

static const struct Instruction sSpecialFunctions[64] = {
    [0x00] = { "sll", SHIFT },      [0x02] = { "srl", SHIFT },      [0x03] = { "sra", SHIFT },
    [0x04] = { "sllv", RD_RT_RS },  [0x06] = { "srlv", RD_RT_RS },  [0x07] = { "srav", RD_RT_RS },
    [0x08] = { "jr", RS },          [0x09] = { "jalr", JALR },      [0x0C] = { "syscall", SYSCALL },

    [0x10] = { "mfhi", RD },        [0x11] = { "mthi", RS },        [0x12] = { "mflo", RD },
    [0x13] = { "mtlo", RS },        [0x14] = { "dsllv", RD_RT_RS }, [0x16] = { "dsrlv", RD_RT_RS },
    [0x17] = { "dsrav", RD_RT_RS }, [0x18] = { "mult", RS_RT },     [0x19] = { "multu", RS_RT },
    [0x1A] = { "div", RS_RT },      [0x1B] = { "divu", RS_RT },     [0x1D] = { "dmultu", RS_RT },
    [0x1E] = { "ddiv", RS_RT },     [0x1F] = { "ddivu", RS_RT },

    [0x20] = { "add", RD_RS_RT },   [0x21] = { "addu", RD_RS_RT },  [0x22] = { "sub", RD_RS_RT },
    [0x23] = { "subu", RD_RS_RT },  [0x24] = { "and", RD_RS_RT },   [0x25] = { "or", RD_RS_RT },
    [0x26] = { "xor", RD_RS_RT },   [0x27] = { "nor", RD_RS_RT },   [0x2A] = { "slt", RD_RS_RT },
    [0x2B] = { "sltu", RD_RS_RT },  [0x2D] = { "daddu", RD_RS_RT }, [0x2E] = { "dsub", RD_RS_RT },
    [0x2F] = { "dsubu", RD_RS_RT },

    [0x34] = { "teq", RS_RT },      [0x36] = { "tne", TNE },        [0x3C] = { "dsll32", SHIFT },
    [0x3E] = { "dsrl32", SHIFT },   [0x3F] = { "dsra32", SHIFT },
};

static const char sGpr[][4] = { "$r0", "$at", "$v0", "$v1", "$a0", "$a1", "$a2", "$a3",
                                "$t0", "$t1", "$t2", "$t3", "$t4", "$t5", "$t6", "$t7",
                                "$s0", "$s1", "$s2", "$s3", "$s4", "$s5", "$s6", "$s7",
                                "$t8", "$t9", "$k0", "$k1", "$gp", "$sp", "$fp", "$ra" };

static const char sFpr[][5] = {
    "$f0",  "$f1",  "$f2",  "$f3",  "$f4",  "$f5",  "$f6",  "$f7",  "$f8",  "$f9",  "$f10",
    "$f11", "$f12", "$f13", "$f14", "$f15", "$f16", "$f17", "$f18", "$f19", "$f20", "$f21",
    "$f22", "$f23", "$f24", "$f25", "$f26", "$f27", "$f28", "$f29", "$f30", "$f31",
};

u8 insn_is_j(Insn *i) {
    return (i->opcode == 0b000010);
}

u8 insn_is_jal(Insn *i) {
    return (i->opcode == 0b000011);
}

u8 insn_is_jalr(Insn *i) {
    return (i->opcode == 0) && (i->rdata.function == 0b001001);
}

// COP1 decoding based on the Last Resort disassembler from libdragon.
static void disassemble_cop1(u32 pc, u32 op) {
    static const char *const transfers[] = {
        [0] = "mfc1",
        [1] = "dmfc1",
        [4] = "mtc1",
        [5] = "dmtc1",
    };
    static const char *const branches[] = { "bc1f", "bc1t", "bc1fl", "bc1tl" };
    static const char formats[] = { [16] = 's', [17] = 'd', [20] = 'w', [21] = 'l' };
    static const char *const operations[64] = {
        "add",          "sub",     "mul",          "div",     "sqrt",    "abs",     "mov",    "neg",
        "round.l",      "trunc.l", "ceil.l",       "floor.l", "round.w", "trunc.w", "ceil.w", "floor.w",

        [32] = "cvt.s", "cvt.d",   [36] = "cvt.w", "cvt.l",

        [48] = "c.f",   "c.un",    "c.eq",         "c.ueq",   "c.olt",   "c.ult",   "c.ole",  "c.ule",
        "c.sf",         "c.ngle",  "c.seq",        "c.ngl",   "c.lt",    "c.nge",   "c.le",   "c.ngt",
    };
    u32 fmt = (op >> 21) & 31;
    u32 ft = (op >> 16) & 31;
    u32 fs = (op >> 11) & 31;
    u32 fd = (op >> 6) & 31;
    u32 function = op & 63;
    if (fmt < ARRAY_COUNT(transfers) && transfers[fmt] != NULL) {
        sprintf(insn_as_string, "%-9s %s, %s", transfers[fmt], sGpr[ft], sFpr[fs]);
    } else if (fmt == 8 && ft < ARRAY_COUNT(branches)) {
        // Branch offsets count signed words relative to the delay slot.
        u32 target = pc + 4 + (s16) op * 4;
#ifdef DEBUG_EXPORT_SYMBOLS
        char symbol[64];
        sprintf(insn_as_string, "%-9s %08x <%s>", branches[ft], target,
                parse_map(symbol, sizeof(symbol), target, TRUE));
#else
        sprintf(insn_as_string, "%-9s %08x", branches[ft], target);
#endif
    } else if (fmt < ARRAY_COUNT(formats) && formats[fmt] && operations[function] != NULL) {
        char mnemonic[12];
        sprintf(mnemonic, "%s.%c", operations[function], formats[fmt]);
        if (function < 4) {
            sprintf(insn_as_string, "%-9s %s, %s, %s", mnemonic, sFpr[fd], sFpr[fs], sFpr[ft]);
        } else if (function >= 48) {
            sprintf(insn_as_string, "%-9s %s, %s", mnemonic, sFpr[fs], sFpr[ft]);
        } else {
            sprintf(insn_as_string, "%-9s %s, %s", mnemonic, sFpr[fd], sFpr[fs]);
        }
    } else {
        sprintf(insn_as_string, "unimpl %08X", op);
    }
}

char *insn_disasm(InsnData *addr) {
    static const char *const regimm[32] = {
        [0] = "bltz",    [1] = "bgez",    [2] = "bltzl",    [3] = "bgezl",
        [16] = "bltzal", [17] = "bgezal", [18] = "bltzall", [19] = "bgezall",
    };
    InsnData insn = *addr;
    u32 opcode = insn.i.opcode;
    const char *rs = sGpr[insn.i.rs];
    const char *rt = sGpr[insn.i.rt];
    const char *rd = sGpr[insn.i.rdata.rd];
    if (insn.d == 0) {
        return "nop";
    }
    if (opcode == OP_COP0) {
        return "cop0 (UNIMPL)";
    }
    if (opcode == OP_COP1) {
        disassemble_cop1((u32) addr, insn.d);
        return insn_as_string;
    }
    if (opcode == OP_BRANCH && regimm[insn.b.sub] != NULL) {
        sprintf(insn_as_string, "%-9s %s %04X", regimm[insn.b.sub], rs, insn.b.offset);
        return insn_as_string;
    }

    const struct Instruction *entry =
        opcode == 0 ? &sSpecialFunctions[insn.i.rdata.function] : &sOpcodes[opcode];
    const char *name = entry->name;
    if (name[0] == '\0') {
        sprintf(insn_as_string, "unimpl %08X", insn.d);
        return insn_as_string;
    }

    switch (entry->operands) {
        case MEMORY:
            sprintf(insn_as_string, "%-9s %s %04X (%s)", name, rt, insn.i.immediate, rs);
            break;
        case FPU_MEMORY:
            sprintf(insn_as_string, "%-9s %s, %04X (%s)", name, sFpr[insn.i.rt], insn.i.immediate, rs);
            break;
        case IMMEDIATE:
            sprintf(insn_as_string, "%-9s %s %s  %04X", name, rt, rs, insn.i.immediate);
            break;
        case BRANCH:
            sprintf(insn_as_string, "%-9s %s %s  %04X", name, rs, rt, insn.i.immediate);
            break;
        case BRANCH_ZERO:
            sprintf(insn_as_string, "%-9s %s  %04X", name, rs, insn.i.immediate);
            break;
        case LUI:
            sprintf(insn_as_string, "%-9s %s %04X", name, rt, insn.i.immediate);
            break;
        case J:
        case JAL: {
            u32 target = (((u32) addr + 4) & 0xF0000000) | ((insn.d & 0x03FFFFFF) << 2);
#ifdef DEBUG_EXPORT_SYMBOLS
            if (entry->operands == JAL) {
                char symbol[64];
                char label[sizeof(symbol) + 10];
                sprintf(label, "%s(%08X)", parse_map(symbol, sizeof(symbol), target, FALSE), target);
                sprintf(insn_as_string, "%-9s %s", name, crash_screen_ellide_string(label, 30));
                break;
            }
#endif
            sprintf(insn_as_string, "%-9s %08X", name, target);
            break;
        }
        case RS:
            sprintf(insn_as_string, "%-9s %s", name, rs);
            break;
        case JALR:
            sprintf(insn_as_string, "%-9s %s %s", name, rd, rs);
            break;
        case RD_RS_RT:
            sprintf(insn_as_string, "%-9s %s %s %s", name, rd, rs, rt);
            break;
        case RD_RT_RS:
            sprintf(insn_as_string, "%-9s %s %s %s", name, rd, rt, rs);
            break;
        case RD:
            sprintf(insn_as_string, "%-9s %s", name, rd);
            break;
        case SHIFT:
            sprintf(insn_as_string, "%-9s %s %s %04X", name, rd, rt, insn.i.rdata.shift_amt);
            break;
        case TNE:
        case RS_RT:
            if (entry->operands == TNE && insn.i.rs == insn.i.rt) {
                sprintf(insn_as_string, "%-9s %s 0x%02X", "emux", rs, (insn.d >> 6) & 0x3FF);
            } else {
                sprintf(insn_as_string, "%-9s %s %s", name, rs, rt);
            }
            break;
        case SYSCALL:
            sprintf(insn_as_string, "%-9s %d", name, (insn.d & 0x03FFFFC0) >> 6);
            break;
    }
    return insn_as_string;
}
