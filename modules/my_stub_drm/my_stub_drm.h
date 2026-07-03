#ifndef _UAPI_MY_STUB_DRM_H_
#define _UAPI_MY_STUB_DRM_H_

#include <linux/types.h>
#include <linux/ioctl.h>

/* * If compiling in userspace where DRM internal headers aren't explicitly included,
 * provide the fallback value. In the Linux kernel, DRM_COMMAND_BASE is always 0x40.
 */
#ifndef DRM_COMMAND_BASE
#define DRM_COMMAND_BASE 0x40
#endif

/* ==========================================================================
 * Mock GPU Hardware Instruction Set (Opcodes)
 * ========================================================================== */
#define MY_STUB_OP_NOP           0x00  /* No Operation */
#define MY_STUB_OP_CLEAR_COLOR   0x01  /* Clear screen color buffer */
#define MY_STUB_OP_DRAW_TRIANGLE 0x02  /* Render a triangle mesh primitive */
#define MY_STUB_OP_FLUSH         0x03  /* End of command stream / Execute hardware */

/* --- STAGE 7 structures: Async Execbuf and Fence Waiting --- */
struct drm_my_stub_execbuf_async {
    __u32 handle;       /* Input: Handle ID of the command buffer BO */
    __u32 num_commands; /* Input: Total number of 32-bit opcodes */
    __u32 fence_id;     /* Output: Unique tracking fence ID returned by kernel */
    __u32 pad;          /* Explicit alignment padding */
};

struct drm_my_stub_wait_fence {
    __u32 fence_id;     /* Input: The fence ID userspace wants to wait for */
    __u32 timeout_ms;   /* Input: Max time to wait in milliseconds */
};

/* --- structures: Command Execution Packet --- */
struct drm_my_stub_execbuf {
    __u32 handle;       /* Input: Handle ID of the command buffer BO */
    __u32 num_commands; /* Input: Total number of 32-bit opcodes inside the BO */
};

/* Define the memory allocation exchange structure */
struct drm_my_stub_create_bo {
    __u64 size;   /* Input: Size of buffer allocation in bytes */
    __u32 handle; /* Output: Gem handle returned to userspace */
    __u32 pad;    /* Explicit 64-bit alignment padding */
};

struct drm_my_stub_map_bo {
    __u32 handle; /* Input: Handle ID received during creation */
    __u32 pad;    /* Explicit 64-bit alignment padding */
    __u64 offset; /* Output: The fake offset assigned by the DRM core */
};

/* Our private driver command offset relative to DRM_COMMAND_BASE */
#define DRM_MY_STUB_CREATE_BO      0x00
#define DRM_MY_STUB_MAP_BO         0x01
#define DRM_MY_STUB_EXECBUF        0x02
#define DRM_MY_STUB_EXECBUF_ASYNC  0x03 /* Stage 7 Async version */
#define DRM_MY_STUB_WAIT_FENCE     0x04 /* Stage 7 Wait tracking hook */

/* The unique macro that userspace invokes */
#define DRM_IOCTL_MY_STUB_CREATE_BO \
    _IOWR('d', DRM_COMMAND_BASE + DRM_MY_STUB_CREATE_BO, struct drm_my_stub_create_bo)

#define DRM_IOCTL_MY_STUB_MAP_BO \
    _IOWR('d', DRM_COMMAND_BASE + DRM_MY_STUB_MAP_BO, struct drm_my_stub_map_bo)

#define DRM_IOCTL_MY_STUB_EXECBUF \
    _IOW('d', DRM_COMMAND_BASE + DRM_MY_STUB_EXECBUF, struct drm_my_stub_execbuf)

#define DRM_IOCTL_MY_STUB_EXECBUF_ASYNC \
    _IOWR('d', DRM_COMMAND_BASE + DRM_MY_STUB_EXECBUF_ASYNC, struct drm_my_stub_execbuf_async)

#define DRM_IOCTL_MY_STUB_WAIT_FENCE \
    _IOW('d', DRM_COMMAND_BASE + DRM_MY_STUB_WAIT_FENCE, struct drm_my_stub_wait_fence)

#endif /* _UAPI_MY_STUB_DRM_H_ */