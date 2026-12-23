/* elf.h - the parts of the ELF64 format used by as.c and ld.c */
#ifndef ELF_H
#define ELF_H

enum { ET_REL = 1, ET_EXEC = 2, EM_X86_64 = 62 };
enum {
    SHT_NULL = 0, SHT_PROGBITS = 1, SHT_SYMTAB = 2, SHT_STRTAB = 3,
    SHT_RELA = 4, SHT_NOBITS = 8
};
enum {
    SHF_WRITE = 1, SHF_ALLOC = 2, SHF_EXECINSTR = 4, SHF_INFO_LINK = 0x40,
    SHF_TLS = 0x400
};
enum { SHN_UNDEF = 0, SHN_ABS = 0xfff1, SHN_COMMON = 0xfff2 };
enum { STB_LOCAL = 0, STB_GLOBAL = 1, STB_WEAK = 2 };
enum { STT_NOTYPE = 0, STT_OBJECT = 1, STT_FUNC = 2, STT_SECTION = 3 };
enum { STV_HIDDEN = 2 };
enum { PT_LOAD = 1, PT_GNU_STACK = 0x6474e551 };
enum {
    R_X86_64_NONE = 0, R_X86_64_64 = 1, R_X86_64_PC32 = 2,
    R_X86_64_PLT32 = 4, R_X86_64_GOTPCREL = 9, R_X86_64_32 = 10,
    R_X86_64_32S = 11, R_X86_64_PC64 = 24, R_X86_64_GOTPCRELX = 41,
    R_X86_64_REX_GOTPCRELX = 42
};

#endif
