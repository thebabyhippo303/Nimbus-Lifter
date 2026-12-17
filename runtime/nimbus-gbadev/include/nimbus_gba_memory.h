// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Owned shared-host address space. No game-specific addresses or emulator types.
// ROM and device callbacks are external resources, never raw-serialized as state.
typedef struct NimbusGbaMemory NimbusGbaMemory;
typedef struct NimbusGbaGraphicsVersions {uint64_t vram[24],palette,oam;} NimbusGbaGraphicsVersions;
// Renderer-only write epochs scoped to this memory instance, not global hashes
// and not game state. CPU/device writers publish changes before scene capture.
const NimbusGbaGraphicsVersions* nimbus_gba_memory_graphics_versions(const NimbusGbaMemory*);
typedef struct NimbusGbaMemoryDevices {
  void* user;
  // Return 1 handled, 0 unhandled, -1 fault. Access widths are 1/2/4.
  int (*read)(void*, uint32_t address, unsigned width, uint32_t* value);
  int (*write)(void*, uint32_t address, unsigned width, uint32_t value);
} NimbusGbaMemoryDevices;
NimbusGbaMemory* nimbus_gba_memory_create(const void* rom, size_t bytes, NimbusGbaMemoryDevices devices);
void nimbus_gba_memory_destroy(NimbusGbaMemory*);
// CPU handles unaligned-load rotation; this bus sees aligned physical transfers.
int nimbus_gba_memory_read(NimbusGbaMemory*, uint32_t address, unsigned width, uint32_t* value);
int nimbus_gba_memory_write(NimbusGbaMemory*, uint32_t address, unsigned width, uint32_t value);
// RegisterRamReset memory bits0..4; IWRAM top512 bytes (stacks/IRQ data) survive.
void nimbus_gba_memory_reset(NimbusGbaMemory*, unsigned flags);
void nimbus_gba_memory_display_mode(NimbusGbaMemory*, unsigned mode);
// Immutable views for the host's graphics snapshot builder. Returned pointer is
// valid until destruction; caller must copy spans before the machine resumes.
const uint8_t* nimbus_gba_memory_vram(const NimbusGbaMemory*);
const uint8_t* nimbus_gba_memory_palette(const NimbusGbaMemory*);
const uint8_t* nimbus_gba_memory_oam(const NimbusGbaMemory*);
// Same contract for the work RAMs (256 KB EWRAM, 32 KB IWRAM): digests, snapshots and diagnostics only.
const uint8_t* nimbus_gba_memory_ewram(const NimbusGbaMemory*);
// Writes into cartridge ROM space that no device claimed are ignored (mask ROM behaviour) and counted here.
uint64_t nimbus_gba_memory_rom_writes_ignored(const NimbusGbaMemory*);
// Snapshot of the RAMs and display mode (explicit layout, no ROM/device/epoch state). validate is side-effect free; load
// replaces the RAMs and bumps every graphics epoch so renderer caches refresh.
size_t nimbus_gba_memory_snapshot_size(void);
size_t nimbus_gba_memory_snapshot_save(const NimbusGbaMemory*, uint8_t* out, size_t cap);
int nimbus_gba_memory_snapshot_validate(const uint8_t*, size_t);
int nimbus_gba_memory_snapshot_load(NimbusGbaMemory*, const uint8_t*, size_t);
const uint8_t* nimbus_gba_memory_iwram(const NimbusGbaMemory*);
#ifdef __cplusplus
}
#endif
