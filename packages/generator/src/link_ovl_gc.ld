/*
 * Fork: link_ovl.ld for the Chaos Mode module and its effect packs, built
 * with -ffunction-sections and linked with --gc-sections: the overlay's info
 * (.meta) is what everything kept is reached from, so a pack keeps only the
 * functions that its effects use. What starts as zeros (.bss) stays apart and
 * goes last: it isn't in the file (packages/tools/src/zovlc.c). See
 * docs/custom/chaos-mode.md.
 */
SECTIONS
{
  .text : { SORT(*)(.text*); }
  .data : { SORT(*)(.data*); }
  .rodata : { SORT(*)(.rodata*); }
  .bss : { SORT(*)(.bss*); *(COMMON); }
  .meta : { KEEP(SORT(*)(.meta*)); }

  .symbols_addr : { KEEP(SORT(*)(.symbols_addr)); }
  .symbols_name : { KEEP(SORT(*)(.symbols_name)); }

  /DISCARD/ : { *(.*); }
}
