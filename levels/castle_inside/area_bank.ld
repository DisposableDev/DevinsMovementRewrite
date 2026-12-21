/* The runtime loader reads the header at offset 0 and the payload at 0x20. */
SECTIONS
{
    .castle_area_bank_header 0x0E000000 : { *(.castle_area_bank_header) }
    .data 0x0E000020 : { *(.data .data.*) }

    /DISCARD/ : { *(.MIPS.abiflags .reginfo) }
}
