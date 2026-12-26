/* Linker GPX : tout le programme est place a partir de 0x1000 (base memoire VM). */
ENTRY(_start)
SECTIONS {
  . = 0x1000;
  .text : { *(.text._start) *(.text*) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) }
  . = 0x70000;
  .bss (NOLOAD) : { *(.bss*) *(COMMON) }
  /DISCARD/ : {
    *(.MIPS.abiflags) *(.MIPS.options) *(.reginfo) *(.pdr) *(.comment) *(.note*)
    *(.eh_frame*) *(.got) *(.got.plt) *(.mdebug*) *(.gnu*) *(.data.rel.ro*)
  }
}
