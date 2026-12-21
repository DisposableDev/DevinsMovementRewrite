#pragma once

typedef struct PACKED {
    u16 rd : 5;
    u16 shift_amt : 5;
    u16 function : 6;
} RTypeData;

typedef struct PACKED {
    u16 opcode : 6;
    u16 rs : 5;
    u16 rt : 5;
    union {
        RTypeData rdata;
        u16 immediate;
    };
} Insn;

typedef struct PACKED {
    u16 opcode : 6;
    u16 fmt : 5;
    u16 ft : 5;
    u16 fs : 5;
    u16 fd : 5;
    u16 func : 6;
} CzInsn;

typedef struct PACKED {
    u16 regimm : 6;
    u16 rs : 5;
    u16 sub : 5;
    u16 offset;
} BranchInsn;

typedef union {
    Insn i;
    CzInsn f;
    BranchInsn b;
    u32 d;
} InsnData;

#define OP_COP0 0b010000
#define OP_COP1 0b010001
#define OP_BRANCH 0b000001 // technically "REGIMM"

// The returned text is valid until the next call. The crash thread owns the buffer.
extern char *insn_disasm(InsnData *insn);
extern u8 insn_is_j(Insn *i);
extern u8 insn_is_jal(Insn *i);
extern u8 insn_is_jalr(Insn *i);
