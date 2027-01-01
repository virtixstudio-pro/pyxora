/* Linker GPX : programme a partir de 0x1000, BSS apres les donnees. */
ENTRY(_start)
SECTIONS {
  . = 0x1000;
  .text : { *(.text._start) *(.text*) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) }
  .bss (NOLOAD) : { *(.bss*) *(COMMON) }
  /DISCARD/ : {
    *(.MIPS.abiflags) *(.MIPS.options) *(.reginfo) *(.pdr) *(.comment) *(.note*)
    *(.eh_frame*) *(.got) *(.got.plt) *(.mdebug*) *(.gnu*) *(.data.rel.ro*)
  }
}
