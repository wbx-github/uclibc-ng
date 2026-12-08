/*
 * PowerPC64 binds all PLT entries at load time (see elfinterp.c), so
 * there is no lazy binding trampoline.  This file only exists because
 * the ld.so and libdl build expect one per architecture.
 */
