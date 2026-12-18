// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Owned restatement of the Sagas native mesh boundary ABI.
#ifndef NIMBUS_SAGAS_NATIVE_MESH_ABI_H
#define NIMBUS_SAGAS_NATIVE_MESH_ABI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SAGAS_NATIVE_MESH_ABI 1u

typedef struct SagasNativeMesh {
    uint32_t abi_size;
    uint32_t abi_version;
    uint32_t instance;
    uint32_t node;
    uint32_t matrix;
    uint32_t positions;
    uint32_t texcoords;
    uint32_t list_address;
    uint32_t list_size;
    uint32_t flags;
} SagasNativeMesh;

typedef int (*SagasNativeMeshPublish)(void *context, const SagasNativeMesh *mesh);
typedef void (*SagasSetNativeMeshPublisher)(void *context, SagasNativeMeshPublish publish);

#ifdef __cplusplus
}
#endif

#endif
