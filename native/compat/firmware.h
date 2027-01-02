/* The linked payload SDK owns firmware offsets. Do not infer support from a
 * numeric range: require initialized SDK state and a readable current process.
 * This checks host access only, not QSSR PRX or game compatibility. */
#ifndef G6_FIRMWARE_H
#define G6_FIRMWARE_H
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <ps5/kernel.h>

static inline const char *g6_firmware_error(void) {
    uint32_t fw = kernel_get_fw_version() & 0xffff0000u;
    if (!fw) return "firmware version is unreadable";
    if (!KERNEL_ADDRESS_DATA_BASE || !KERNEL_ADDRESS_ALLPROC ||
        !KERNEL_OFFSET_PROC_P_PID || !KERNEL_OFFSET_PROC_P_VMSPACE ||
        !KERNEL_OFFSET_VMSPACE_VM_PMAP)
        return "payload SDK firmware offsets are not initialized";
    pid_t self = getpid(), observed = -1;
    intptr_t proc = kernel_get_proc(self);
    if (!proc || proc == -1 ||
        kernel_copyout(proc + KERNEL_OFFSET_PROC_P_PID, &observed, sizeof observed) || observed != self)
        return "payload SDK cannot verify access to this process";
    return NULL;
}
#endif
