// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Export macro of the PSP CPU runtime (VFPU/FPU helpers, memory model). The game core is built with
// -fvisibility=hidden; without this every runtime symbol would be hidden.
//   ELF/Mach-O: default visibility, always (definitions and declarations).
//   Windows:    __declspec(dllexport) only while building the runtime itself (-DNIMBUS_PSP_RUNTIME_BUILD); consumers see
//               a plain declaration (no dllimport: the runtime is linked statically into the core DLL or the host EXE).
#pragma once
#if defined(_WIN32)
#if defined(NIMBUS_PSP_RUNTIME_BUILD)
#define NIMBUS_PSP_RT_API __declspec(dllexport)
#else
#define NIMBUS_PSP_RT_API
#endif
#elif defined(__GNUC__)
#define NIMBUS_PSP_RT_API __attribute__((visibility("default")))
#else
#define NIMBUS_PSP_RT_API
#endif
