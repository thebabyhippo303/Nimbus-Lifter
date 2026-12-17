// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* inc-opt7 fastmem runtime symbols, appended to the tree's sagas_dc_leaf.c (tools/cg). The host
   maps guest memory at sagas_fastmem_base and redirects faults through the cg_extable entries. */
char sagas_fm_dep;
const unsigned long long sagas_fastmem_base = 0x7C0000000000ull;
extern const int __start_cg_extable[] __attribute__((weak, visibility("hidden")));
extern const int __stop_cg_extable[] __attribute__((weak, visibility("hidden")));
/* entries: pairs of self-relative int32 (faulting instruction, slow-path label) */
const int* sagas_fastmem_extable(const int** end) { *end = __stop_cg_extable; return __start_cg_extable; }
