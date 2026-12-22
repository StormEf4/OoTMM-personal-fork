/*
 * Fork: link_ovl.ld for the Chaos Mode module and its effect packs, built
 * with -ffunction-sections -fdata-sections and linked with --gc-sections:
 * the overlay's info (.meta) is what everything kept is reached from, so a
 * pack keeps only the shared helpers (Custom_Chaos/chaos_pack.inc, its own
 * main file) that its effects use. See docs/custom/chaos-mode.md.
 */
SECTIONS
{
  .text : { SORT(*)(.text*); }
  .data : { SORT(*)(.data*); SORT(*)(.bss*); }
  .rodata : { SORT(*)(.rodata*); }
  .meta : { KEEP(SORT(*)(.meta*)); }

  .symbols_addr : { KEEP(SORT(*)(.symbols_addr)); }
  .symbols_name : { KEEP(SORT(*)(.symbols_name)); }

  /DISCARD/ : { *(.*); }
}
