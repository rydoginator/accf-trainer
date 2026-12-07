OUTPUT_ARCH(powerpc)
ENTRY(trainer_home)
SECTIONS {
 . = __trainer_base;
 .payload : { *(.text*) *(.rodata*) *(.sdata*) *(.data*) *(.sbss*) *(.bss*) *(COMMON) . = ALIGN(32); }
 __arena_guard = .;
 __trainer_reserved_end = ALIGN(. + 24, 4096);
 /DISCARD/ : { *(.comment*) *(.eh_frame*) *(.note*) *(.llvm_addrsig*) }
}
