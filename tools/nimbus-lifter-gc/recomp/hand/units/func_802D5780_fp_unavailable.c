/* Owned IR FP-unavailable prefixes; identity 45e20597d0a1379de6263d8b21c9489a78bfc31a1c597a2735eed55ea6309c7d */
#include "nimbus_hand.h"
#ifndef NIMBUS_HAND_TX_AUDIT
#define NIMBUS_HAND_TX_AUDIT(cpu, accepted) ((void)0)
#endif
void func_802D5780(NimbusCPU *cpu) {
    if (NIMBUS_HAND_FORCE_FALLBACK || (cpu->msr & NIMBUS_MSR_FP) || cpu->exception ||
            nimbus_ppc_mem_write_journal || cpu->ram_write_counter) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_802D5780_base(cpu);
        return;
    }
    switch (cpu->pc) {
        case 0x802D5788u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5788u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5788u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D578Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D578Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D578Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5790u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5790u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5790u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5794u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5794u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5794u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5798u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5798u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5798u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D579Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D579Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D579Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57A0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57A0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57A0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57A8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57A8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57A8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57B0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57B0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57B0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57B8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57B8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57B8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57BCu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57BCu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57BCu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57C0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57C0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57C0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57C4u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57C4u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57C4u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57C8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57C8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57C8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57CCu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57CCu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57CCu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57E4u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57E4u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57E4u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57E8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57E8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57E8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D57F4u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D57F4u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D57F4u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5838u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5838u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5838u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D583Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D583Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D583Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5860u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5860u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5860u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5864u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5864u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5864u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5884u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5884u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5884u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5888u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5888u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5888u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5894u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5894u;
            cpu->downcount -= 2;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5894u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D589Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D589Cu;
            cpu->downcount -= 5;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D589Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D58A8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D58A8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D58A8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D58B4u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D58B4u;
            cpu->downcount -= 18;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D58B4u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D58BCu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D58BCu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D58BCu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D58C0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D58C0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D58C0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D58C8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D58C8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D58C8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D58CCu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D58CCu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D58CCu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D58D4u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D58D4u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D58D4u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D58E8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D58E8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D58E8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D58F0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D58F0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D58F0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5904u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5904u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5904u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D591Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D591Cu;
            cpu->downcount -= 4;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D591Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5920u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5920u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5920u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5930u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5930u;
            cpu->downcount -= 5;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5930u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5950u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5950u;
            cpu->downcount -= 16;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5950u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5954u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5954u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5954u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5958u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5958u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5958u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D595Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D595Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D595Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5960u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5960u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5960u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5964u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5964u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5964u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5968u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5968u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5968u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D596Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D596Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D596Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5970u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5970u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5970u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D597Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D597Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D597Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5988u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5988u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5988u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59A0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59A0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59A0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59A4u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59A4u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59A4u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59ACu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59ACu;
            cpu->downcount -= 2;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59ACu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59B4u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59B4u;
            cpu->downcount -= 5;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59B4u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59C0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59C0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59C0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59CCu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59CCu;
            cpu->downcount -= 17;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59CCu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59D0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59D0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59D0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59D4u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59D4u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59D4u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59DCu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59DCu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59DCu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59E0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59E0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59E0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59E8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59E8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59E8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D59FCu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D59FCu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D59FCu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A04u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A04u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A04u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A14u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A14u;
            cpu->downcount -= 2;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A14u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A28u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A28u;
            cpu->downcount -= 4;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A28u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A2Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A2Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A2Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A3Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A3Cu;
            cpu->downcount -= 5;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A3Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A5Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A5Cu;
            cpu->downcount -= 20;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A5Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A60u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A60u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A60u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A68u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A68u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A68u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A6Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A6Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A6Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A78u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A78u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A78u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A7Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A7Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A7Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A80u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A80u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A80u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A84u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A84u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A84u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A90u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A90u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A90u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5A9Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5A9Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5A9Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5AB8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5AB8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5AB8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5AD0u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5AD0u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5AD0u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5AD4u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5AD4u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5AD4u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5AF8u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5AF8u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5AF8u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5AFCu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5AFCu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5AFCu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5B00u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5B00u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5B00u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5B0Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5B0Cu;
            cpu->downcount -= 20;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5B0Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5B10u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5B10u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5B10u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5B14u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5B14u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5B14u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5B18u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5B18u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5B18u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5B1Cu: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5B1Cu;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5B1Cu);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5B20u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5B20u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5B20u);
            if ((!v0)) {
                return;
            }
            return;
        }
        case 0x802D5B24u: {
            NIMBUS_HAND_TX_AUDIT(cpu, 1);
            cpu->pc = 0x802D5B24u;
            const bool v0 = nimbus_ppc_fp_available_inline(cpu, 0x802D5B24u);
            if ((!v0)) {
                return;
            }
            return;
        }
        default: NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_802D5780_base(cpu); return;
    }
}
