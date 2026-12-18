// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Tiny SIGPROF sampler (LD_PRELOAD) for lifter performance work (perf is not usable without privileges on the test
// machine). Interrupted PCs go to a MAP_SHARED file $PSP_SAMPLER_OUT (raw u64 array, survives _exit); after 100
// samples /proc/self/maps is copied to $PSP_SAMPLER_OUT.maps. Post-process with psp_sampler_report.py. 10 kHz ITIMER_PROF.
#define _GNU_SOURCE
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <ucontext.h>
#include <unistd.h>
#define N (1u << 22)
static unsigned long* pcs; static volatile unsigned n; static char maps_path[4096];
static void on_prof(int sig, siginfo_t* si, void* uc_) {
  (void)sig; (void)si; ucontext_t* uc = uc_;
  if (n < N - 1) { pcs[n + 1] = (unsigned long)uc->uc_mcontext.gregs[REG_RIP]; n++; pcs[0] = n; }
  if (n == 100) {
    int in = open("/proc/self/maps", O_RDONLY), out = open(maps_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    char b[4096]; ssize_t k;
    while (in >= 0 && out >= 0 && (k = read(in, b, sizeof b)) > 0) if (write(out, b, (size_t)k) != k) break;
    if (in >= 0) close(in);
    if (out >= 0) close(out);
  }
}
__attribute__((constructor)) static void start(void) {
  const char* out = getenv("PSP_SAMPLER_OUT"); if (!out) return;
  strncpy(maps_path, out, sizeof maps_path - 6); strcat(maps_path, ".maps");
  int fd = open(out, O_RDWR | O_CREAT | O_TRUNC, 0644); if (fd < 0) return;
  if (ftruncate(fd, (off_t)N * 8) != 0) return;
  pcs = mmap(0, (size_t)N * 8, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); close(fd);
  if (pcs == MAP_FAILED) { pcs = 0; return; }
  struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_prof; sa.sa_flags = SA_SIGINFO | SA_RESTART;
  sigaction(SIGPROF, &sa, 0);
  struct itimerval it = {{0, 100}, {0, 100}}; setitimer(ITIMER_PROF, &it, 0);
}
