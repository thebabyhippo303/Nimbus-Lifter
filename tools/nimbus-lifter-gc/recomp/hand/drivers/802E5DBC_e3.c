/* Copyright (c) 2026 The Nimbus Project. All rights reserved.
 * REMOTE ONLY E3 candidate/base contract. Real owned emitted base + attachment,
 * canonical frozen R2 memory/FP helpers. No legacy reference implementation.
 */
#include "generated.h"
#include <fenv.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define ENTRY 0x802E5DBCu
#define RAM_BYTES NIMBUS_GC_MAIN_RAM_SIZE
#define GP_BYTES (NIMBUS_GP_CAP+8u)
#define MAX_EVENTS 64u
static const char *case_name;
static unsigned case_index, fp_mode;
#define CHECK(value) do { if (!(value)) { \
    fprintf(stderr,"FAIL mode=%u case=%u name=%s line=%d: %s\n", \
            fp_mode,case_index,case_name,__LINE__,#value); abort(); } } while (0)

unsigned char sagas_gp_buf[GP_BYTES];
unsigned sagas_gp_n;
int sagas_gp_direct;
unsigned char *sagas_vmem;
char sagas_fm_dep;
unsigned char nimbus_replacement_enabled_flags[1] = {1};
static u8 *ram;
static int ram_fd;
static NimbusCPU cpu, initial_cpu;
static u8 initial_gp[GP_BYTES];
static unsigned initial_count;
static int initial_direct;
static fenv_t initial_environment;
static unsigned audits, audit_accepted;
static uint64_t random_state = UINT64_C(0x8D95CB9A31F2760B);
static unsigned total_cases, accepted_cases, fallback_cases, outer_cases;
static unsigned long long callback_events_compared;

static u32 random32(void) {
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;
    return (u32)random_state;
}
static void protect_ram(int permissions) {
    CHECK(!mprotect(ram, RAM_BYTES, permissions));
    CHECK(!mprotect(NIMBUS_FIXED_RAM, RAM_BYTES, permissions));
}
static void setup_ram(void) {
    ram_fd = memfd_create("nimbus-hand-gx-texmtx", 0);
    CHECK(ram_fd >= 0 && !ftruncate(ram_fd, RAM_BYTES));
    ram = mmap(NULL, RAM_BYTES, PROT_READ|PROT_WRITE, MAP_SHARED, ram_fd, 0);
    CHECK(ram != MAP_FAILED);
    void *fixed = mmap(NIMBUS_FIXED_RAM, RAM_BYTES, PROT_READ|PROT_WRITE,
                       MAP_SHARED|MAP_FIXED_NOREPLACE, ram_fd, 0);
    CHECK(fixed == NIMBUS_FIXED_RAM);
}

typedef struct {
    u32 address, pc;
    u64 value;
    s64 downcount;
    unsigned width, is_write, gp_count;
    NimbusCPU state;
    u8 gp[GP_BYTES];
} Event;
static Event events[MAX_EVENTS];
static unsigned event_count;
static void note_event(NimbusCPU *c, u32 address, u64 value, u8 width, int write) {
    CHECK(event_count < MAX_EVENTS);
    Event *event = &events[event_count++];
    memset(event, 0, sizeof *event);
    event->address = address; event->value = value; event->width = width;
    event->is_write = (unsigned)write; event->pc = c->pc;
    event->downcount = c->downcount; event->gp_count = sagas_gp_n;
    memcpy(&event->state, c, sizeof *c);
    memcpy(event->gp, sagas_gp_buf, GP_BYTES);
}
static u64 external_read(NimbusCPU *c, u32 address, u8 width) {
    const u64 value = UINT64_C(0x3F800000);
    note_event(c, address, value, width, 0);
    return value;
}
static void external_write(NimbusCPU *c, u32 address, u64 value, u8 width) {
    note_event(c, address, value, width, 1);
}

/* Test-only compile flag injects this before ANY hand commit or base fallback.
 * It proves preflight left all CPU/GP state unchanged. Whole RAM is read-only
 * during both executions, so an unexpected RAM write also fails immediately. */
void nimbus_hand_gx_texmtx_audit(NimbusCPU *c, int accepted) {
    ++audits;
    audit_accepted = accepted != 0;
    CHECK(c == &cpu);
    CHECK(!memcmp(c, &initial_cpu, sizeof *c));
    CHECK(!memcmp(sagas_gp_buf, initial_gp, GP_BYTES));
    CHECK(sagas_gp_n == initial_count && sagas_gp_direct == initial_direct);
    CHECK(event_count == 0u && fetestexcept(FE_ALL_EXCEPT) == 0);
}

typedef struct {
    NimbusCPU state;
    u8 gp[GP_BYTES];
    unsigned count, event_count;
    Event events[MAX_EVENTS];
    int fp_exceptions, rounding;
} Outcome;
static Outcome expected, actual;

static void restore_entry(void) {
    memcpy(&cpu, &initial_cpu, sizeof cpu);
    memcpy(sagas_gp_buf, initial_gp, GP_BYTES);
    sagas_gp_n = initial_count; sagas_gp_direct = initial_direct;
    event_count = 0; memset(events, 0, sizeof events);
    audits = audit_accepted = 0;
    CHECK(!fesetenv(&initial_environment));
}
static void snapshot(Outcome *out) {
    memcpy(&out->state, &cpu, sizeof cpu);
    memcpy(out->gp, sagas_gp_buf, GP_BYTES);
    out->count = sagas_gp_n; out->event_count = event_count;
    memcpy(out->events, events, event_count*sizeof(Event));
    out->fp_exceptions = fetestexcept(FE_ALL_EXCEPT);
    out->rounding = fegetround();
}
static void execute_case(int expected_acceptance) {
#if NIMBUS_HAND_FORCE_FALLBACK
    if (expected_acceptance > 0) expected_acceptance = 0;
#endif
    memcpy(&initial_cpu, &cpu, sizeof cpu);
    memcpy(initial_gp, sagas_gp_buf, GP_BYTES);
    initial_count = sagas_gp_n; initial_direct = sagas_gp_direct;
    CHECK(!feclearexcept(FE_ALL_EXCEPT));
    CHECK(!fegetenv(&initial_environment));
    protect_ram(PROT_READ);
    restore_entry(); func_802E5DBC_base(&cpu); snapshot(&expected);
    CHECK(audits == 0u);
    restore_entry(); func_802E5DBC(&cpu); snapshot(&actual);
    CHECK(!memcmp(&expected.state, &actual.state, sizeof cpu));
    CHECK(expected.count == actual.count && !memcmp(expected.gp, actual.gp, GP_BYTES));
    CHECK(expected.event_count == actual.event_count);
    CHECK(!memcmp(expected.events, actual.events, expected.event_count*sizeof(Event)));
    CHECK(expected.fp_exceptions == actual.fp_exceptions && expected.rounding == actual.rounding);
    if (expected_acceptance < 0) {
        CHECK(audits == 0u); ++outer_cases;
    } else {
        CHECK(audits == 1u && audit_accepted == (unsigned)expected_acceptance);
        if (expected_acceptance) {
            CHECK(actual.event_count == 0u); ++accepted_cases;
            CHECK(actual.count == initial_count+53u);
            CHECK(actual.state.pc == (initial_cpu.lr & ~3u));
            CHECK(actual.state.downcount == initial_cpu.downcount-(initial_cpu.gpr[4]<64u?29:32));
        } else ++fallback_cases;
    }
    callback_events_compared += actual.event_count;
    if (!strcmp(case_name,"GP_direct_off") ||
            (!strcmp(case_name,"GP_capacity_or_corrupt_count") && initial_count==NIMBUS_GP_CAP-1u) ||
            !strcmp(case_name,"MSR_FP_off")) {
        printf("OBS mode=%u name=%s gp_before=%u gp_after=%u pc=%08X srr0=%08X downcount=%lld events=%u\n",
               fp_mode,case_name,initial_count,actual.count,actual.state.pc,actual.state.srr0,
               (long long)actual.state.downcount,actual.event_count);
        for (unsigned i=0;i<actual.event_count;++i) {
            const Event *e=&actual.events[i];
            printf("EVENT %c address=%08X width=%u value=%016llX pc=%08X downcount=%lld gp_count=%u\n",
                   e->is_write?'W':'R',e->address,e->width,(unsigned long long)e->value,
                   e->pc,(long long)e->downcount,e->gp_count);
        }
    }
    ++total_cases;
    protect_ram(PROT_READ|PROT_WRITE);
}
static void put_word(unsigned position, u32 bits) {
    const u32 offset = nimbus_ppc_ram_offset(cpu.gpr[3]);
    if (offset > RAM_BYTES-4u || position > (RAM_BYTES-4u-offset)/4u) return;
    u8 *dst = ram+offset+4u*position;
    dst[0]=(u8)(bits>>24); dst[1]=(u8)(bits>>16);
    dst[2]=(u8)(bits>>8); dst[3]=(u8)bits;
}
static void positive_input(unsigned index) {
    protect_ram(PROT_READ|PROT_WRITE);
    memset(&cpu, 0, sizeof cpu);
    for (unsigned i=0; i<32u; ++i) {
        cpu.gpr[i]=random32();
        u64 bits=((u64)random32()<<32)|random32();
        memcpy(&cpu.fpr[i], &bits, sizeof bits);
        bits=((u64)random32()<<32)|random32();
        memcpy(&cpu.ps1[i], &bits, sizeof bits);
    }
    for (unsigned i=0; i<8u; ++i) cpu.gqr[i]=random32();
    cpu.gqr[0]=0;
    cpu.pc=ENTRY; cpu.lr=random32(); cpu.cr=random32(); cpu.xer=random32();
    cpu.fpscr=random32(); cpu.msr=NIMBUS_MSR_FP;
    cpu.hid2=NIMBUS_PPC_HID2_PSE|NIMBUS_PPC_HID2_LSQE;
    cpu.reserve_valid=(index&1u)!=0; cpu.reserve_addr=random32();
    cpu.timebase=((u64)random32()<<32)|random32();
    cpu.ram=ram; cpu.ram_size=RAM_BYTES;
    cpu.external_read=external_read; cpu.external_write=external_write;
    static const s64 counts[] = {-4097,-4096,-4095,-257,-256,-255,0,1,19,20,21,4096,
                                 INT64_MAX,INT64_MIN+32};
    cpu.downcount=counts[index%(sizeof counts/sizeof counts[0])];
    cpu.gpr[3]=(index%4u==0u ? 0xC0004000u : index%4u==1u ? 0x817FFFD0u : 0x80004000u);
    const u32 indices[]={0u,1u,63u,64u,65u,0xFFFFFFFFu,0x40000000u,0x80000000u};
    cpu.gpr[4]=index%9u<8u ? indices[index%9u] : random32();
    cpu.gpr[5]=0u;
    sagas_gp_direct=index%7u==0u ? -1 : 1;
    sagas_gp_n=index%5u==0u ? NIMBUS_GP_CAP-53u : index%5u==1u ? 0u : random32()%(NIMBUS_GP_CAP-52u);
    for (unsigned i=0; i<GP_BYTES; ++i) sagas_gp_buf[i]=(u8)random32();
    for (unsigned i=0; i<12u; ++i) {
        const u32 bits = ((random32()&1u)<<31) | ((1u+random32()%254u)<<23) |
                         (random32()&0x007FFFFFu);
        put_word(i, (index+i)%11u==0u ? ((index+i)&1u)<<31 : bits);
    }
    const int rounds[]={FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO};
    CHECK(!fesetround(rounds[index%4u]));
    nimbus_replacement_enabled_flags[0]=1;
}
static void negative_cases(void) {
    for (unsigned word=1; word<45u; ++word) {
        case_name="interior_entry"; positive_input(word);
        cpu.gpr[4]=0xCC008000u; cpu.pc=ENTRY+4u*word;
        execute_case(-1);
    }
    case_name="disabled_flag"; positive_input(0);
    nimbus_replacement_enabled_flags[0]=0; execute_case(-1);

    const u32 kinds[]={1u,2u,0xFFFFFFFFu,0x80000000u,0x7FFFFFFFu};
    for (unsigned i=0;i<sizeof kinds/sizeof kinds[0];++i) {
        case_name="nonzero_r5_kind_preserves_raw_header_payload"; positive_input(i);
        cpu.gpr[5]=kinds[i]; execute_case(0);
    }
    case_name="MSR_FP_off"; positive_input(1); cpu.msr &= ~NIMBUS_MSR_FP;
    execute_case(0);
    CHECK(actual.count==initial_count+5u && actual.state.srr0==0x802E5E14u);
    CHECK((actual.state.exception&NIMBUS_PPC_EXC_FP_UNAVAILABLE)!=0u);
    CHECK(actual.state.downcount==initial_cpu.downcount-(initial_cpu.gpr[4]<64u?29:32));
    case_name="PSE_off"; positive_input(2); cpu.hid2 &= ~NIMBUS_PPC_HID2_PSE; execute_case(0);
    case_name="LSQE_off"; positive_input(3); cpu.hid2 &= ~NIMBUS_PPC_HID2_LSQE; execute_case(0);
    const u32 gqrs[]={1u,0x00010000u,0x00000100u,0x01000000u,4u,0x00040000u,0xFFFFFFFFu};
    for (unsigned i=0;i<sizeof gqrs/sizeof gqrs[0];++i) {
        case_name="GQR_nonzero"; positive_input(i); cpu.gqr[0]=gqrs[i]; execute_case(0);
    }
    case_name="pending_exception"; positive_input(0); cpu.exception=1u; execute_case(0);
    case_name="null_RAM_identity"; positive_input(0); cpu.ram=NULL; execute_case(0);
    case_name="small_RAM_size"; positive_input(0); cpu.ram_size=32u; execute_case(0);
    case_name="GP_direct_off"; positive_input(0); sagas_gp_direct=0; execute_case(0);
    const unsigned capacities[]={NIMBUS_GP_CAP-52u,NIMBUS_GP_CAP-4u,NIMBUS_GP_CAP-1u,
                                  NIMBUS_GP_CAP,NIMBUS_GP_CAP+1u,UINT_MAX};
    for (unsigned i=0;i<sizeof capacities/sizeof capacities[0];++i) {
        case_name="GP_capacity_or_corrupt_count"; positive_input(i);
        sagas_gp_n=capacities[i]; execute_case(0);
    }
    const u32 addresses[]={0x80004001u,0x817FFFD4u,0x817FFFFCu,0x81800000u,
                           0x00004000u,0xCC008000u,0xFFFFFFFCu};
    for (unsigned i=0;i<sizeof addresses/sizeof addresses[0];++i) {
        case_name="RAM_alignment_bounds_alias_wrap"; positive_input(i);
        cpu.gpr[3]=addresses[i]; execute_case(0);
    }
    const u32 special[]={0x00000001u,0x007FFFFFu,0x80000001u,0x807FFFFFu,
                         0x7F800000u,0xFF800000u,0x7FC12345u,0xFFC12345u,
                         0x7F800001u,0xFF800001u};
    for (unsigned i=0;i<sizeof special/sizeof special[0];++i) {
        for (unsigned at=0;at<12u;++at) {
            case_name="FP_special_payload_each_lane"; positive_input(at);
            put_word(at,special[i]); execute_case(0);
        }
    }
}
int main(void) {
    case_name="setup"; setup_ram();
    for (fp_mode=0;fp_mode<2u;++fp_mode) {
        nimbus_ppc_set_fp_status_exact((int)fp_mode);
        for (case_index=0;case_index<2000u;++case_index) {
            case_name="positive_normal_or_signed_zero";
            positive_input(case_index); execute_case(1);
        }
        negative_cases();
        printf("PASS FP-status=%s: 2000 positive-input cases plus false-precondition/interior/FP-special cases\n",
               fp_mode ? "exact" : "fast");
        fflush(stdout);
    }
    CHECK(callback_events_compared > 0u);
    printf("hand GX texmtx OWN-base E3 candidate: PASS total=%u accepted=%u semantic_fallback=%u outer_fallback=%u callbacks=%llu\n",
           total_cases,accepted_cases,fallback_cases,outer_cases,callback_events_compared);
    CHECK(!munmap(NIMBUS_FIXED_RAM,RAM_BYTES) && !munmap(ram,RAM_BYTES) && !close(ram_fd));
    return 0;
}
