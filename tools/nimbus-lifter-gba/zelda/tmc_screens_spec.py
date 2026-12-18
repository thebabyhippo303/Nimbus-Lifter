#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""BZME01: write the screen spec tmc_render_screens.py replays (Marrow/OPUSB). Each state lists the loads its loader makes, cited from zeldaret/tmc
beaf1ade (read as text); the pause-menu row table gUnk_08128AD8 {u8 paletteGroup, u8 gfxGroup, u16 dispcnt, u16 bg1cnt, u16 bg2cnt}
(include/figurineMenu.h:6-12) is read from the cart.

  tmc_screens_spec.py ROM SPEC.tsv
"""
import collections, struct, sys

B = 0x08000000
rom = open(sys.argv[1], 'rb').read()
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
rows = []
BUFFERS_BG = (0x02034CB0, 0x02021F30, 0x020344B0, 0x02001A40)        # gBG0..3Buffer (src/common.c:503-516)
def state(screen, st, steps):
    for i, (load, arg, cite) in enumerate(steps, 1):
        rows.append((screen, st, i, load, arg, cite))


DEFAULT = [('bgcnt', '0:0x1F0C', 'src/common.c:503-516 ResetScreenRegs'), ('bgcnt', '1:0x1C01', 'src/common.c:509'),
           ('bgcnt', '2:0x1D02', 'src/common.c:511'), ('bgcnt', '3:0x1E03', 'src/common.c:513')]
GAME = [('gfx', '16', 'src/gameUtils.c:806 LoadGfxGroups'), ('gfx', '23', 'src/gameUtils.c:807'), ('pal', '11', 'src/gameUtils.c:811'),
        ('pal', '12', 'src/gameUtils.c:812')]
# logos and title (src/title.c)
state('title', 'logos', DEFAULT + [('gfx', '16', 'src/title.c:169'), ('gfx', '1', 'src/title.c:170'), ('pal', '2', 'src/title.c:176 (not JP)'),
                                   ('dispcnt', '0x540', 'src/title.c:177 BG2 on')])
for rays in (None, 5, 6, 7, 8):
    st = [('gfx', '2', 'src/title.c:224'), ('pal', '4', 'src/title.c:230 (not JP)'), ('gfx', '3', 'src/title.c:317-320 (language text)'),
          ('bgcnt', '0:0x1D02', 'src/title.c:241-250 (not JP)'), ('bgcnt', '1:0x1E03', 'src/title.c:241-250'),
          ('bgcnt', '2:0x7C89', 'src/title.c:241-250 (affine BG2)'), ('dispcnt', '0x1701', 'src/title.c:241-250 mode 1, BG0 BG1 BG2 OBJ')]
    if rays is not None:
        st.append(('pal', str(rays), 'src/title.c:475-488 light rays palette group 5 + (n & 3)'))
    state('title', 'title' + ('' if rays is None else ' light rays %d' % rays), st)
# file select (src/fileselect.c)
FS = DEFAULT + [('clear', '0x0600C000:0x20', 'src/common.c:487 DispReset(1) (fileselect.c:404)'),
                ('clear', '0x06000000:0x80', 'src/fileselect.c:407 (gba #1058)'), ('bgcnt', '3:0x1E0B', 'src/fileselect.c:434'), ('dispcnt', '0x1F40', 'src/fileselect.c:402-441 all BGs + OBJ'),
                ('gfx', '5', 'src/fileselect.c:425'), ('pal', '9', 'src/fileselect.c:426'), ('gfx', '6', 'src/fileselect.c:397'),
                ('gfx', '15', 'src/fileselect.c:398')]
# the backdrop cycles BG palettes 11-14 from gGlobalGfxAndPalettes + gUnk_080FC8DE[1..14] + 0x11AA0 + 0x100 * j (fileselect.c:470-496, USA;
# table fileselect.c:274-276: offsets 0x00-0xE0, 8 distinct), i.e. palette ids 0x8D5 + off / 32 + 8 * j into bank 11 + j
FSPAL = [[('palid', '0x%X:%d:1' % (0x8D5 + off // 32 + 8 * j, 11 + j), 'src/fileselect.c:484-494 gUnk_080FC8DE offset 0x%X' % off) for j in range(4)]
         for off in sorted({u16(0x080FC8DE + 2 * k) for k in range(1, 15)})]
for i, cyc in enumerate(FSPAL):
    sfx = ' palette cycle %d' % i
    state('file_select', 'enter' + sfx, FS + cyc)
    state('file_select', 'file list' + sfx, FS + cyc + [('gfx', '7', 'src/fileselect.c:567')])
    state('file_select', 'new file' + sfx, FS + cyc + [('gfx', '8', 'src/fileselect.c:1112')])
    for col in range(3):
        state('file_select', 'name entry page %d' % col + sfx, FS + cyc + [('gfx', str(9 + col), 'src/fileselect.c:1366-1369 gfx 9 + column')])
    state('file_select', 'language select' + sfx, FS + cyc + [('gfx', '12', 'src/fileselect.c:913-918')])
    state('file_select', 'options' + sfx, FS + cyc + [('gfx', '14', 'src/fileselect.c:985-994')])
# pause / inventory menus (src/menu/figurineMenu.c:556-623, row table gUnk_08128AD8)
SCREENS = {0: 'items (screens 0, 1, 14-19)', 1: 'quest status', 2: 'world map', 3: 'dungeon map', 4: 'map detail', 5: 'kinstones',
           6: 'sword techniques', 7: 'fast travel', 8: 'figurines', 9: 'screen 9', 10: 'screens 10, 11'}
for r in range(11):
    a = 0x08128AD8 + 8 * r
    pg, gg, disp, bg1, bg2 = u8(a), u8(a + 1), u16(a + 2), u16(a + 4), u16(a + 6)
    for h in range(3):
        st = DEFAULT + GAME + [('pal', '0xB5', 'src/menu/figurineMenu.c:560'), ('gfx', '0x%X' % (0x56 + h), 'src/menu/figurineMenu.c:571 health %d' % h),
                               ('bgcnt', '3:0x1E0B', 'src/menu/figurineMenu.c:575'), ('dispcnt', '0x%X' % (disp | 0x1940), 'src/menu/figurineMenu.c:602'),
                               ('bgcnt', '1:0x%X' % bg1, 'src/menu/figurineMenu.c:604 row %d' % r), ('bgcnt', '2:0x%X' % bg2, 'src/menu/figurineMenu.c:605')]
        if pg:
            st.append(('pal', '0x%X' % pg, 'src/menu/figurineMenu.c:618 row %d' % r))
        if gg:
            st.append(('gfx', '0x%X' % gg, 'src/menu/figurineMenu.c:621 row %d' % r))
        if r in (2, 3):
            st.append(('gfx', '0x81', 'src/menu/pauseMenu.c:1418 / :1085'))
        # row 8 (figurines): gfx 0x59 writes char block 2 under the BG3 backdrop map, so BG3 shows what VRAM then holds (drawn as replayed)
        state('pause', '%s, health %d' % (SCREENS[r], h), st)
        if r == 4 and h == 0:
            for region in range(0x10):
                state('pause', 'map detail region %d' % region, st + [('pal', '0x%X' % (0xBA + region), 'src/menu/pauseMenuScreen6.c:139'),
                                                                      ('gfx', '0x%X' % (0x5F + region), 'src/menu/pauseMenuScreen6.c:140-160')])
BASE = DEFAULT + GAME + [('pal', '0xB5', 'src/menu/figurineMenu.c:560'), ('gfx', '0x56', 'src/menu/figurineMenu.c:571')]
for n in range(7):
    state('kinstone', 'fusion name plate %d' % n, BASE + [('pal', '0xCB', 'src/menu/kinstoneMenu.c:135'), ('gfx', '0x75', 'src/menu/kinstoneMenu.c:136'),
                                                            ('gfx', '0x%X' % (0x76 + n), 'src/menu/kinstoneMenu.c:148'),
                                                            ('bgcnt', '3:0x1E0B', 'src/menu/kinstoneMenu.c:124-162'),
                                                            ('dispcnt', '0x1F40', 'src/menu/kinstoneMenu.c:124-162')])
state('game_over', 'menu', BASE + [('pal', '0xA', 'src/subtask/subtaskAuxCutscene.c:146'), ('gfx', '4', 'src/subtask/subtaskAuxCutscene.c:148'),
                                   ('bgcnt', '1:0x1C01', 'subtaskAuxCutscene.c:139-156'), ('bgcnt', '2:0x1D05', 'subtaskAuxCutscene.c:139-156'),
                                   ('dispcnt', '0x0740', 'src/gameOverTask.c:73 BG1 BG2 on')])
for i in range(6):
    state('intro', 'story panel %d' % i, DEFAULT + [('dispcnt', '0x2640', 'src/cutscene.c:222-247'), ('bgcnt', '1:0x1C4E', 'src/cutscene.c:222-247'),
                                                     ('bgcnt', '2:0x1DC1', 'src/cutscene.c:222-247 (8bpp)'),
                                                     ('pal', '0x%X' % (0x8A + i), 'src/cutscene.c:260'), ('gfx', '0x%X' % (0x3A + i), 'src/cutscene.c:261')])
for k, (pg, gg) in enumerate(((95, 39), (96, 40), (97, 41), (98, 42))):
    state('portal', 'variant %d' % k, DEFAULT + [('dispcnt', '0x1240', 'src/enterPortalSubtask.c:171-197'),
                                                 ('bgcnt', '1:0x9E83', 'src/enterPortalSubtask.c:171-197 (8bpp, 256x512)'),
                                                 ('pal', str(pg), 'src/enterPortalSubtask.c:189 gUnk_080D4138'),
                                                 ('gfx', str(gg), 'src/enterPortalSubtask.c:190')])
# staff roll illustrations (src/staffroll.c:105-113 init, :128-133 per entry): gUnk_08127CEC {u8 paletteGroup, u8 gfxGroup} read from the
# cart until 0 (gba #1045: (0xAB, 64) .. (0xB3, 72)); BG2 0x1DC3 is 8bpp; BG1's buffer is cleared (the names are drawn by code)
k = 0
while u8(0x08127CEC + 2 * k):
    pg, gg = u8(0x08127CEC + 2 * k), u8(0x08127CEC + 2 * k + 1)
    state('staff_roll', 'illustration %d' % k, [('pal', '11', 'src/staffroll.c:106'), ('pal', '12', 'src/staffroll.c:107'),
                                                ('color', '0:0', 'src/staffroll.c:108'), ('dispcnt', '0x640', 'src/staffroll.c:109'),
                                                ('bgcnt', '1:0x1E4D', 'src/staffroll.c:112'), ('bgcnt', '2:0x1DC3', 'src/staffroll.c:113 (8bpp)'),
                                                ('pal', '0x%X' % pg, 'src/staffroll.c:132 gUnk_08127CEC[%d]' % k),
                                                ('gfx', str(gg), 'src/staffroll.c:133')])
    k += 1
# rolling barrel room (area 0x48 room 32, manager 0xC in its entity list 080DFA90): RollingBarrelManager_OnEnterRoom
# (src/manager/rollingBarrelManager.c:261-280); BG1 0x5E86 is 8bpp text; BG2 (affine) is not drawn here
BARREL = [('room', '0x48:32', 'room entity list 080DFA90 places ROLLING_BARREL_MANAGER'),
          ('pal', '0x28', 'src/manager/rollingBarrelManager.c:263'), ('gfx', '0x16', 'src/manager/rollingBarrelManager.c:266'),
          ('bgcnt', '2:0xBC82', 'src/manager/rollingBarrelManager.c:270 (affine, 8bpp)'),
          ('bgcnt', '1:0x5E86', 'src/manager/rollingBarrelManager.c:271 (8bpp)'),
          ('dispcnt', '0x0601', 'rollingBarrelManager.c:269 mode 1; BG1 + BG2 drawn here (the room layers are tmc_render_rooms)')]
state('rolling_barrel', 'area 48 room 32', BARREL)
state('rolling_barrel', 'area 48 room 32 LV1TARU_OPEN', BARREL + [('gfx', '0x4A', 'src/manager/rollingBarrelManager.c:278-280 CheckGlobalFlag(LV1TARU_OPEN)')])
# map detail: region 16 (gfx 0x6F) and the alternates of sub_080A67C4 (src/menu/pauseMenuScreen6.c:131-160): region 9 with TATEKAKE_HOUSE
# gfx 0x70, region 0xB with kinstone E fused gfx 0x71, region 0xE in area 8 gfx 0x72 + room % 3
r4 = 0x08128AD8 + 8 * 4
MAPDETAIL = DEFAULT + GAME + [('pal', '0xB5', 'src/menu/figurineMenu.c:560'), ('gfx', '0x56', 'src/menu/figurineMenu.c:571'),
                              ('bgcnt', '3:0x1E0B', 'src/menu/figurineMenu.c:575'), ('dispcnt', '0x%X' % (u16(r4 + 2) | 0x1940), 'figurineMenu.c:602'),
                              ('bgcnt', '1:0x%X' % u16(r4 + 4), 'figurineMenu.c:604 row 4'), ('bgcnt', '2:0x%X' % u16(r4 + 6), 'figurineMenu.c:605')]
for region, gg, why in ((16, 0x6F, 'region 16 (subtaskLocalMapHint.c:50)'), (9, 0x70, 'TATEKAKE_HOUSE set (:142-145)'),
                        (0xB, 0x71, 'KINSTONE_E fused (:147-150)'), (0xE, 0x72, 'area 8, room % 3 = 0 (:152-156)'),
                        (0xE, 0x73, 'area 8, room % 3 = 1'), (0xE, 0x74, 'area 8, room % 3 = 2')):
    state('pause', 'map detail region %d gfx 0x%X' % (region, gg), MAPDETAIL + [('pal', '0x%X' % (0xBA + region), 'src/menu/pauseMenuScreen6.c:139'),
                                                                               ('gfx', '0x%X' % gg, 'src/menu/pauseMenuScreen6.c:160 ' + why)])

# room background managers: placements read from the cart (gAreaTable 080D50FC -> Room {entities0, entities1, ...} -> 16-byte entries
# {kind | collision << 4, pool, id, type, ...}, asm/macros/entity.inc:69-78; manager = kind 9, type = paramA, src/room.c:70), rooms limited
# to those with headers (gAreaRoomHeaders 0811E214). Each state replays the room ('room'), then the manager's loads.
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + len(rom)
placed = collections.defaultdict(list)
STARTS = sorted({u32(0x080D50FC + 4 * a) for a in range(0x90)} | {0x080D50FC})   # an area's Room array ends where the next one starts
for a in range(0x90):
    ap, hp = u32(0x080D50FC + 4 * a), u32(0x0811E214 + 4 * a); n = 0
    while isrom(hp) and u16(hp + 10 * n) != 0xFFFF and n < 64:
        n += 1
    if isrom(ap):
        n = min(n, (min(x for x in STARTS if x > ap) - ap) // 4)
    for r in range(n if isrom(ap) else 0):
        rp = u32(ap + 4 * r)
        if u16(hp + 10 * r + 8) == 0xFFFF or not isrom(rp):
            continue
        for li in (0, 1):
            lp = u32(rp + 4 * li)
            for k in range(64 if isrom(lp) else 0):
                e = lp + 16 * k
                if u8(e) == 0xFF:
                    break
                if u8(e) & 0xF == 9:
                    placed[u8(e + 2)].append((a, r, u8(e + 3), lp))
def room_step(a, r, lp, mgr):
    return ('room', '0x%x:%d' % (a, r), 'room entity list %08x places manager 0x%x' % (lp, mgr))
done = set()
def once(key):
    if key in done:
        return False
    done.add(key); return True
STATIC = [0x14, 0x15, 0x14, 0x2F, 0x4B, 0x4E, 0x4D]                 # gUnk_08108C5C (src/manager/staticBackgroundManager.c:75)
for a, r, t, lp in placed[0x1B]:
    if t < len(STATIC) and once(('static', a, r, t)):
        base = [room_step(a, r, lp, 0x1B), ('gfx', '0x%X' % STATIC[t], 'staticBackgroundManager.c:78 gUnk_08108C5C[%d]' % t),
                ('bgcnt', '3:0x1E07', 'staticBackgroundManager.c:80'), ('dispcnt', '0x0800', 'staticBackgroundManager.c:81 BG3 on (room layers: tmc_render_rooms)')]
        state('static_bg', 'area %02x room %d type %d' % (a, r, t), base)
        if t == 0:                                                       # Mt Crenel top: WeatherChangeManager blends BG palettes 2-14
            for pid, why in ((549, 'clear (factor 0x1F)'), (562, 'storm (factor 0, palette group 0x5B)')):
                state('static_bg', 'area %02x room %d type 0 weather %s' % (a, r, why.split()[0]),
                      base + [('palid', '%d:2:13' % pid, 'src/manager/weatherChangeManager.c:87-99, 163-182 MixColors gPalette_549..561 / 562..574: ' + why)])
                for g in (0x2D, 0x2E):
                    state('weather', 'area %02x room %d gfx %d %s' % (a, r, g, why.split()[0]),
                          [room_step(a, r, lp, 0x1B), ('palid', '%d:2:13' % pid, 'weatherChangeManager.c:87-99 ' + why),
                           ('gfx', '0x%X' % g, 'src/manager/weatherChangeManager.c:141 LoadGfxGroup(unk_22 + 0x2B), unk_22 2..3 (:101-153)'),
                           ('bgcnt', '1:0x1D45', 'BG1 default gUnk_080B77C0[1] (backgroundAnimations.c:2523; not changed by the manager)'),
                           ('dispcnt', '0x0200', 'weatherChangeManager.c BG1')])
        if t == 2:                                                       # Veil Falls top: bigGoron sub_0806D0B0 (src/npc/bigGoron.c:154-166)
            state('static_bg', 'area %02x room %d big goron BG1' % (a, r),
                  [room_step(a, r, lp, 0x1B), ('gfx', '0x30', 'src/npc/bigGoron.c:158'), ('bgcnt', '1:0x1D47', 'src/npc/bigGoron.c:154-166'),
                   ('dispcnt', '0x0200', 'bigGoron.c BG1')])
# light rays (src/manager/lightRayManager.c): gLightRayManagerGfxGroups {0x25, 0, 0x24, 0, 0x25} (:252-254), group 0x25 at init (:44-49);
# BG3 0x1E04 (:71-82); the barrel house (mode 4, :212-242) cycles colours 0x87-0x8A / 0x8C-0x8F from gUnk_085B4180[unk_23 * 16 ..] (0-3)
for a, r, t, lp in placed[0x01]:
    for g in (0x25, 0x24):
        if not once(('ray', a, r, g)):
            continue
        base = [room_step(a, r, lp, 0x01), ('gfx', '0x%X' % g, 'lightRayManager.c:44-49, 252-254'), ('bgcnt', '3:0x1E04', 'lightRayManager.c:71-82'),
                ('dispcnt', '0x0800', 'lightRayManager.c:71-82 BG3')]
        state('light_ray', 'area %02x room %d gfx 0x%X' % (a, r, g), base)
        if g == 0x25:
            for v in range(4):
                cols = [('color', '0x%X:0x%X' % (0x80 + c, u16(0x085B4180 + 2 * (16 * v + c))), 'lightRayManager.c:212-242 gUnk_085B4180[%d * 16 + %d]' % (v, c))
                        for c in (7, 8, 9, 10, 12, 13, 14, 15)]
                state('light_ray', 'area %02x room %d gfx 0x25 colours %d' % (a, r, v), base + cols)
# minish paths: gRoomVars.graphicsGroups[0] set by the rooms' sub_StateChange / sub_unk1 (src/roomInit.c:156-262); maps in gMapDataTopSpecial
# (02002F00: BG3 bytes 0-0x2000, BG1 0x2000-0x4000), windowed / rearranged by code from these fixed blocks (vertical :28-47, horizontal :41-101)
PATHGROUP = {(0x11, 0): (30, 'src/roomInit.c:204-208'), (0x11, 1): (33, 'src/roomInit.c:216-220'), (0x11, 2): (31, 'src/roomInit.c:228-232'),
             (0x11, 3): (32, 'src/roomInit.c:240-244'), (0x11, 4): (32, 'src/roomInit.c:255-262'), (0x12, 0): (35, 'src/roomInit.c:156'),
             (0x12, 1): (35, 'src/roomInit.c:165-169'), (0x12, 2): (34, 'src/roomInit.c:177-181'), (0x12, 3): (34, 'src/roomInit.c:189-196')}
for mgr, b3, b1, fl in ((0x02, '0x1D49', '0x1E49', 'src/manager/verticalMinishPathBackgroundManager.c:54-75'),
                        (0x08, '0x1D09', '0x1E09', 'src/manager/horizontalMinishPathBackgroundManager.c:103-129')):
    for a, r, t, lp in placed[mgr]:
        if (a, r) not in PATHGROUP or not once(('path', a, r)):
            continue
        g, why = PATHGROUP[(a, r)]
        state('minish_path', 'area %02x room %d gfx %d' % (a, r, g),
              [room_step(a, r, lp, mgr), ('gfx', str(g), fl + '; graphicsGroups[0] = %d at %s' % (g, why)), ('bgcnt', '3:' + b3, fl),
               ('bgcnt', '1:' + b1, fl), ('dispcnt', '0', 'layers drawn from their source maps below'),
               ('drawmap', '3:0x02002F00:4', fl + ' BG3 map gMapDataTopSpecial[0..0x2000)'),
               ('drawmap', '1:0x02004F00:4', fl + ' BG1 map gMapDataTopSpecial[0x2000..0x4000)')])
# minish rafters (src/manager/minishRaftersBackgroundManager.c:84-94): palette group type + 0x86, gfx type + 0x36, BG1 0x1D47, map 0x1000
# at 02002F00 arranged by code (:68-82)
for a, r, t, lp in placed[0x09]:
    if once(('rafters', a, r, t)):
        state('minish_rafters', 'area %02x room %d type %d' % (a, r, t),
              [room_step(a, r, lp, 0x09), ('pal', '0x%X' % (0x86 + t), 'minishRaftersBackgroundManager.c:86'),
               ('gfx', '0x%X' % (0x36 + t), 'minishRaftersBackgroundManager.c:87'), ('bgcnt', '1:0x1D47', 'minishRaftersBackgroundManager.c:90'),
               ('dispcnt', '0', 'BG1 drawn from its source map'), ('drawmap', '1:0x02002F00:2', 'minishRaftersBackgroundManager.c:68-82')])
# Temple of Droplets (src/manager/templeOfDropletsManager.c): unk_23 per type (:56-330) -> gUnk_08108648 {0x31..0x35} (:518-523), BG3 0x1E04
# (:525-540); every 8 frames LoadPalettes(gUnk_085A97A0[i], 5, 1), i 0-3 (:498-511; palette ids 0x349-0x34C)
DROPLETS = {0: (1, 2), 1: (1,), 2: (1,), 3: (2,), 4: (3, 4), 6: (0,)}
for a, r, t, lp in placed[0x15]:
    for u in DROPLETS.get(t, ()):
        if not once(('droplets', a, r, u)):
            continue
        for i in range(4):
            state('temple_of_droplets', 'area %02x room %d type %d gfx 0x%X palette %d' % (a, r, t, 0x31 + u, i),
                  [room_step(a, r, lp, 0x15), ('gfx', '0x%X' % (0x31 + u), 'templeOfDropletsManager.c:518-523 unk_23 %d for type %d' % (u, t)),
                   ('palid', '0x%X:5:1' % (0x349 + i), 'templeOfDropletsManager.c:498-511 gUnk_085A97A0[%d]' % i),
                   ('bgcnt', '3:0x1E04', 'templeOfDropletsManager.c:525-540'), ('dispcnt', '0x0800', 'BG3')])
# BG3 maps the area tileset writes to 0600F000: PoW (src/manager/powBackgroundManager.c:38-43, BG3 0x1E03) and the animated backgrounds
# (src/manager/animatedBackgroundManager.c:22-49, BG3 0x1E07); Vaati 3 (src/manager/vaati3BackgroundManager.c:41, gfx 0x4C, BG3 0x1E07)
for mgr, name, cnt, fl in ((0x19, 'pow_background', '0x1E03', 'src/manager/powBackgroundManager.c:38-43'),
                           (0x1D, 'animated_background', '0x1E07', 'src/manager/animatedBackgroundManager.c:22-49')):
    for a, r, t, lp in placed[mgr]:
        if once((name, a, r)):
            state(name, 'area %02x room %d' % (a, r), [room_step(a, r, lp, mgr), ('bgcnt', '3:' + cnt, fl), ('dispcnt', '0', 'BG3 drawn from 0600F000'),
                                                       ('drawmap', '3:0x0600F000:1', fl + '; map from the area tileset (data/map/tileset_headers.s)')])
for a, r, t, lp in placed[0x2F]:
    if once(('vaati3', a, r)):
        state('vaati3_background', 'area %02x room %d' % (a, r), [room_step(a, r, lp, 0x2F), ('gfx', '0x4C', 'src/manager/vaati3BackgroundManager.c:41'),
                                                                   ('bgcnt', '3:0x1E07', 'vaati3BackgroundManager.c'), ('dispcnt', '0x0800', 'BG3')])
# Vaati appearing (src/manager/vaatiAppearingManager.c:46-72): gUnk_08108D74 {0x4F..0x55} by area; the manager comes from npc/vaati.c (a
# cutscene, not a room list), so only the one-room areas are drawn: CASTLE_GARDEN 7 -> 0x4F, SANCTUARY_ENTRANCE 0x81 -> 0x51, EZLO_CUTSCENE 0x38
# -> 0x55 (HYRULE_FIELD, HYRULE_CASTLE, DARK_HYRULE_CASTLE, SANCTUARY have several rooms: which one is not proven, left out)
for a, g in ((0x07, 0x4F), (0x81, 0x51), (0x38, 0x55)):
    state('vaati_appearing', 'area %02x room 0' % a, [('room', '0x%x:0' % a, 'the area has one room'),
                                                       ('gfx', '0x%X' % g, 'vaatiAppearingManager.c:46-71 gUnk_08108D74'),
                                                       ('bgcnt', '3:0x1E04', 'vaatiAppearingManager.c:72'), ('dispcnt', '0x0800', 'BG3')])
# attract demo backdrop (src/demo.c:59-74) not drawn: its 'tiles' gUnk_089FD2F4 hold 4bpp-like pixel pairs (bank 3 / 15 values) while
# BG1 0x1C81 / BG2 0x1D82 are 8bpp and the copied palette is colours 96-223: the replay is not consistent (open)
# in play (LoadGfxGroups / LoadItemGfx, src/gameUtils.c:801-821): groups 16, 23, 26 in Castor Wilds, 24 (remote bombs) or 25, 29 with the
# light arrow, 28 (magic boomerang) or 27; palette groups 11, 12. No layers drawn: these states give --objtail its OBJ owner.
for bombs in (24, 25):
    for rang in (27, 28):
        for extra in ((), (26,), (29,), (26, 29)):
            st = [('gfx', '16', 'src/gameUtils.c:806'), ('gfx', '23', 'src/gameUtils.c:807')]
            st += [('gfx', str(g), 'src/gameUtils.c:808-809 AREA_CASTOR_WILDS') for g in extra if g == 26]
            st += [('gfx', str(bombs), 'src/gameUtils.c:817 LoadItemGfx'), ('gfx', str(rang), 'src/gameUtils.c:820')]
            st += [('gfx', str(g), 'src/gameUtils.c:818-819 ITEM_LIGHT_ARROW') for g in extra if g == 29]
            st += [('pal', '11', 'src/gameUtils.c:811'), ('pal', '12', 'src/gameUtils.c:812'), ('dispcnt', '0', 'OBJ only')]
            state('in_game', 'item gfx %d %d %s' % (bombs, rang, ','.join(map(str, extra)) or '-'), st)
with open(sys.argv[2], 'w') as f:
    f.write('screen\tstate\tstep\tload\targ\tfile_line\n')
    for r in rows:
        f.write('%s\t%s\t%d\t%s\t%s\t%s\n' % r)
print('states', len({(r[0], r[1]) for r in rows}), 'rows', len(rows))
