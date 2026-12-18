# Game profile: <TITLE> (<GAMEID>)

Fill in during Phase 0-2. Copy to `~/ports/<GAMEID>/GAME_PROFILE.md`.

| Item | Value | How to find it |
|---|---|---|
| Game ID / region | | disc header 0x000 |
| Disc SHA-256 / DOL SHA-256 | | sha256sum |
| RELs | | FST listing |
| Symbol map | | decomp/naming project, or none |
| SDK date / version strings | | strings main.dol |
| 0xC00 syscall handler words | | dump RAM 0xC00 after OS init (host logs them if the PPCSync HLE does not match) |
| DSP ucode | AX / other | DSP mail trace (`SAGAS_TRACE_DSP=1`) |
| OS idle loop PC + SDA offset | | SelectThread disassembly (Sagas 0x8016F394, -0x70D0) -> `SAGAS_IDLE_PC` |
| Asset archive formats | | FST extensions; gxtex plugin needed? |
| Movies | Bink / THP / none | |
| Benchmark scene + input script | | scripted `--input` that reaches it by ~70 s emulated |
| Dolphin reference (uncapped %) | | quiet machine, 2 runs |
| Game-specific host code | | debug pokes (Sagas: level unlock table 0x8035E654, pad object 0x803DCC60) |
| Known quirks | | |
