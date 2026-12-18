#pragma GCC visibility push(default)
#include "native_mesh_api.h"
#include <stdatomic.h>
static atomic_flag publisher_lock=ATOMIC_FLAG_INIT;
static void* publisher_user;
static SagasNativeMeshPublish publisher;
unsigned long long native_mesh_descriptors_published;
void sagas_set_native_mesh_publisher(void* user,SagasNativeMeshPublish fn){
 while(atomic_flag_test_and_set_explicit(&publisher_lock,memory_order_acquire)){}
 publisher_user=user;publisher=fn;
 atomic_flag_clear_explicit(&publisher_lock,memory_order_release);
}
void sagas_publish_native_mesh(const SagasNativeMesh* mesh){
 while(atomic_flag_test_and_set_explicit(&publisher_lock,memory_order_acquire)){}
 if(publisher&&publisher(publisher_user,mesh))native_mesh_descriptors_published++;
 atomic_flag_clear_explicit(&publisher_lock,memory_order_release);
}

#pragma GCC visibility pop
