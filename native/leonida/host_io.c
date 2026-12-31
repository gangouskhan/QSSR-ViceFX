/* The SDK's per-process memory transport and temporary mdbg context are shared.
 * Serialize complete public API calls, including nested calls inside the SDK.
 * No SDK implementation, authorization policy or code-read refusal is changed. */
#define _DEFAULT_SOURCE 1
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>
#ifndef VFX_HOST_IO_TEST
#include <ps5/kernel.h>
#include <ps5/mdbg.h>
#endif
#include "host_io.h"
static pthread_mutex_t sdk_mutex;
static int enabled;
int vfx_host_io_start(void) {
    if(__atomic_load_n(&enabled,__ATOMIC_ACQUIRE))return 0;
    pthread_mutexattr_t attr;
    int result=pthread_mutexattr_init(&attr);
    if(result)return result;
    result=pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_RECURSIVE);
    if(!result)result=pthread_mutex_init(&sdk_mutex,&attr);
    pthread_mutexattr_destroy(&attr);
    if(!result)__atomic_store_n(&enabled,1,__ATOMIC_RELEASE);
    return result;
}
static int io_enter(void) {
    /* CRT startup is single-threaded and may call SDK functions before main.
     * main enables this guard before it starts either controller. */
    if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE))return 0;
    int result=pthread_mutex_lock(&sdk_mutex);
    if(result) {errno=result;return -1;}
    return 1;
}
static void io_leave(int held,int saved_errno) {
    if(held)pthread_mutex_unlock(&sdk_mutex);
    errno=saved_errno;
}
#define VFX_HOST_IO(type,name,parameters,arguments,error_value) \
    extern type __real_##name parameters; \
    type __wrap_##name parameters { \
        /* The CRT can call us before libc (including __error) exists. */ \
        if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE))return __real_##name arguments; \
        int held=io_enter(); \
        if(held<0)return error_value; \
        type result=__real_##name arguments; \
        int saved_errno=errno; \
        io_leave(held,saved_errno); \
        return result; \
    }
#include "host_io_api.inc"
#undef VFX_HOST_IO
#ifndef VFX_HOST_IO_TEST
#define VFX_HOST_IO(type,name,parameters,arguments,error_value) \
    _Static_assert(__builtin_types_compatible_p(__typeof__(&__real_##name),__typeof__(&name)),"SDK signature: " #name);
#include "host_io_api.inc"
#undef VFX_HOST_IO
#endif
