// Copyright (c) 2026 The Nimbus Project. All rights reserved.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Guest-cycle costs of BIOS services executed natively.
 *
 * The native BIOS services in nimbus_agb_bios.c run in zero guest time; the real BIOS routines take
 * hundreds to hundreds of thousands of cycles, which changes in which frame loads finish and therefore
 * the game's animation/music phase. This module charges a modelled duration per call.
 *
 * PROVISIONAL (development model, not hardware timing): the constants were fitted on 2026-11-03 to the
 * reference harness (SkyEmu executing the Cult-of-GBA replacement BIOS, Supersonic Warriors boot and menus:
 * 142 CpuSet/CpuFastSet calls, 20 LZ77 calls, 1 RegisterRamReset; the fight: 131745 Div, 9282 ArcTan2, 40918 BgAffineSet, 6660 more copies). CpuSet/CpuFastSet fit as base + n*k per
 * bus class within 10 cycles; LZ77 as a function of the stream's literal/match structure within 265 cycles.
 * Classes and services the game did not exercise use a bus-cost formula or rough constants, marked below.
 * None of this is qualified against Nintendo's BIOS on hardware; replace the table when measured. */

enum { NIMBUS_AGB_BIOS_TIMING_NONE=0, NIMBUS_AGB_BIOS_TIMING_ORACLE_V1=1 };

typedef enum NimbusAgbBiosRegion { NIMBUS_AGB_REGION_IWRAM, NIMBUS_AGB_REGION_EWRAM, NIMBUS_AGB_REGION_VIDEO, NIMBUS_AGB_REGION_ROM, NIMBUS_AGB_REGION_OTHER } NimbusAgbBiosRegion;
NimbusAgbBiosRegion nimbus_agb_bios_region(uint32_t address);

/* CpuSet (0x0b) / CpuFastSet (0x0c): r0 source, r1 destination, r2 control (count | fill<<24 | word<<26). */
uint32_t nimbus_agb_bios_timing_copy(unsigned service, uint32_t source, uint32_t destination, uint32_t control);
/* LZ77 (0x11 WRAM, 0x12 VRAM): counts of the compressed stream the service consumed. */
uint32_t nimbus_agb_bios_timing_lz77(unsigned service, uint32_t literals, uint32_t matches, uint32_t match_bytes);
/* Div (0x06, 0x07 with the same cost): numerator r0, denominator r1. ArcTan2 (0x0a): x r0, y r1 (signed 16-bit). */
uint32_t nimbus_agb_bios_timing_div(uint32_t numerator, uint32_t denominator);
uint32_t nimbus_agb_bios_timing_arctan2(uint32_t x, uint32_t y);
/* RegisterRamReset (0x01): flag bits as the service receives them. */
uint32_t nimbus_agb_bios_timing_ram_reset(unsigned flags);
/* Services with no measurement (arithmetic, affine, other decoders): rough constants; out_bytes for decoders. */
uint32_t nimbus_agb_bios_timing_other(unsigned service, uint32_t out_bytes);
/* 1 when the service's model comes from measurements, 0 when it is a placeholder constant. */
int nimbus_agb_bios_timing_measured(unsigned service);
#ifdef __cplusplus
}
#endif
