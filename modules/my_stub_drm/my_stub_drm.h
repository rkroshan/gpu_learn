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

/* Define the memory allocation exchange structure */
struct drm_my_stub_create_bo {
    __u64 size;   /* Input: Size of buffer allocation in bytes */
    __u32 handle; /* Output: Gem handle returned to userspace */
    __u32 pad;    /* Explicit 64-bit alignment padding */
};

/* Our private driver command offset relative to DRM_COMMAND_BASE */
#define DRM_MY_STUB_CREATE_BO      0x00

/* The unique macro that userspace invokes */
#define DRM_IOCTL_MY_STUB_CREATE_BO \
    _IOWR('d', DRM_COMMAND_BASE + DRM_MY_STUB_CREATE_BO, struct drm_my_stub_create_bo)

#endif /* _UAPI_MY_STUB_DRM_H_ */