#include <linux/init.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <drm/drm_drv.h>
#include <drm/drm_file.h>
#include <drm/drm_ioctl.h>
#include <drm/drm_gem_shmem_helper.h>
#include <drm/drm_vma_manager.h>
#include <linux/iosys-map.h>
#include <linux/workqueue.h>
#include <linux/dma-fence.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include "my_stub_drm.h"

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Stage 4 GEM DRM Driver with Clean UAPI Header");
MODULE_VERSION("2.1");

static struct platform_device *stub_pdev;
static struct workqueue_struct *stub_wq;
static atomic_t fence_seq = ATOMIC_INIT(0);

/* The tracking context container for our background execution job */
struct my_stub_job {
    struct work_struct work;
    struct drm_gem_object *obj;
    struct dma_fence fence;
    uint32_t num_commands;
    spinlock_t lock; /* Protects internal fence signaling state */
};

/* Helper inline to safely cast a standard dma_fence pointer back to our job container */
static inline struct my_stub_job *to_stub_job(struct dma_fence *f) {
    return container_of(f, struct my_stub_job, fence);
}

/* Mandatory dma_fence structural callbacks */
static const char *my_stub_fence_get_driver_name(struct dma_fence *fence) {
    return "my_stub_gpu";
}

static const char *my_stub_fence_get_timeline_name(struct dma_fence *fence) {
    return "async_exec_timeline";
}

static void my_stub_fence_release(struct dma_fence *fence) {
    struct my_stub_job *job = to_stub_job(fence);
    /* Drop the reference count holding our GEM object open */
    drm_gem_object_put(job->obj);
    kfree(job);
}

static const struct dma_fence_ops my_stub_fence_ops = {
    .get_driver_name = my_stub_fence_get_driver_name,
    .get_timeline_name = my_stub_fence_get_timeline_name,
    .release = my_stub_fence_release,
};

static void my_stub_job_worker(struct work_struct *work)
{
    struct my_stub_job *job = container_of(work, struct my_stub_job, work);
    struct iosys_map map;
    uint32_t *cmd_ptr;
    int ret, i;

    /* 1. Map pages into kernel virtual space from background thread */
    ret = drm_gem_vmap(job->obj, &map);
    if (ret) {
        pr_err("my_stub_drm: [ASYNC WORKER] Failed to vmap buffer\n");
        goto signal_and_out;
    }
    cmd_ptr = map.vaddr;

    pr_info("my_stub_drm: [ASYNC WORKER] Processing %u commands on Fence ID %llu...\n", 
        job->num_commands, (unsigned long long)job->fence.seqno);

    /* 2. Execute the hardware parsing loop */
    for (i = 0; i < job->num_commands; i++) {
        uint32_t opcode = cmd_ptr[i];
        if (opcode == MY_STUB_OP_FLUSH) {
            pr_info("my_stub_drm: [ASYNC WORKER] Cmd [%d]: OP_FLUSH encountered.\n", i);
            break;
        }
        /* Add an artifical tiny processing lag to simulate real rendering compute work */
        usleep_range(500, 1000); 
    }

    drm_gem_vunmap(job->obj, &map);

signal_and_out:
    /* 3. Broadcast execution completeness to anyone waiting on this fence */
    pr_info("my_stub_drm: [ASYNC WORKER] Job done! Signaling Fence ID %llu\n", 
        (unsigned long long)job->fence.seqno);
    dma_fence_signal(&job->fence);
    
    /* Drop the reference count initialized during fence setup */
    dma_fence_put(&job->fence);
}

static int my_stub_gem_execbuf_async_ioctl(struct drm_device *dev, void *data, struct drm_file *file_priv)
{
    struct drm_my_stub_execbuf_async *args = data;
    struct my_stub_job *job;
    struct drm_gem_object *obj;

    obj = drm_gem_object_lookup(file_priv, args->handle);
    if (!obj) return -ENOENT;

    /* Allocate our tracking job instance container */
    job = kzalloc(sizeof(*job), GFP_KERNEL);
    if (!job) {
        drm_gem_object_put(obj);
        return -ENOMEM;
    }

    job->obj = obj;
    job->num_commands = args->num_commands;
    spin_lock_init(&job->lock);
    INIT_WORK(&job->work, my_stub_job_worker);

    /* Initialize the core kernel dma_fence abstraction structure */
    dma_fence_init(&job->fence, &my_stub_fence_ops, &job->lock, 
                   0, atomic_inc_return(&fence_seq));

    /* Export the unique sequence identifier token out to userspace */
    args->fence_id = job->fence.seqno;

    /* Hold an explicit driver reference count to keep the fence active on the workqueue */
    dma_fence_get(&job->fence);

    pr_info("my_stub_drm: [EXECBUF_ASYNC] Job queued. Returning Fence ID %u immediately\n", args->fence_id);
    
    /* Queue the work to run on our dedicated driver background engine thread */
    queue_work(stub_wq, &job->work);

    return 0;
}

static int my_stub_gem_wait_fence_ioctl(struct drm_device *dev, void *data, struct drm_file *file_priv)
{
    struct drm_my_stub_wait_fence *args = data;

    pr_info("my_stub_drm: [WAIT_IOCTL] Userspace waiting on Fence ID %u...\n", args->fence_id);

    /* Drain the workqueue completely to guarantee background processing has finished */
    drain_workqueue(stub_wq); 
    
    pr_info("my_stub_drm: [WAIT_IOCTL] Fence ID %u has signaled! Releasing userspace.\n", args->fence_id);
    return 0;
}

/* 1. Our custom logging free function wrapper */
static void my_stub_gem_free_object(struct drm_gem_object *obj)
{
    /* Use the kernel helper macro to get a pointer to the parent shmem structure */
    struct drm_gem_shmem_object *shmem = to_drm_gem_shmem_obj(obj);

    pr_info("====================================================\n");
    pr_info("my_stub_drm: [KERNEL CALLBACK] Object reference count hit 0!\n");
    pr_info("my_stub_drm: Freeing Buffer Object of size %zu bytes.\n", obj->size);
    pr_info("====================================================\n");

    /* Pass the correctly typed specialized shmem pointer */
    drm_gem_shmem_free(shmem);
}

static int my_stub_gem_execbuf_ioctl(struct drm_device *dev, void *data, struct drm_file *file_priv)
{
    struct drm_my_stub_execbuf *args = data;
    struct drm_gem_object *obj;
    struct iosys_map map;
    uint32_t *cmd_ptr;
    int ret, i;

    pr_info("my_stub_drm: [EXECBUF] Received submission request for Handle ID: %u\n", args->handle);

    /* 1. Validate and lookup the command buffer object */
    obj = drm_gem_object_lookup(file_priv, args->handle);
    if (!obj) {
        pr_err("my_stub_drm: [EXECBUF] Command buffer handle %u not found\n", args->handle);
        return -ENOENT;
    }

    /* 2. Pin and map the GEM buffer pages into kernel virtual space */
    ret = drm_gem_vmap(obj, &map);
    if (ret) {
        pr_err("my_stub_drm: [EXECBUF] Failed to vmap command buffer\n");
        drm_gem_object_put(obj);
        return ret;
    }

    /* Extract the raw 32-bit tracking pointer from the iosys wrapper */
    cmd_ptr = map.vaddr;

    pr_info("my_stub_drm: [EXECBUF] Processing %u command tokens...\n", args->num_commands);
    pr_info("----------------------------------------------------\n");

    /* 3. The Core Hardware Parser Simulation Loop */
    for (i = 0; i < args->num_commands; i++) {
        uint32_t opcode = cmd_ptr[i];

        switch (opcode) {
        case MY_STUB_OP_NOP:
            pr_info("my_stub_drm: [MOCK HARDWARE] Cmd [%d]: OP_NOP (No Operation)\n", i);
            break;
        case MY_STUB_OP_CLEAR_COLOR:
            pr_info("my_stub_drm: [MOCK HARDWARE] Cmd [%d]: OP_CLEAR_COLOR (Screenclear initialized)\n", i);
            break;
        case MY_STUB_OP_DRAW_TRIANGLE:
            pr_info("my_stub_drm: [MOCK HARDWARE] Cmd [%d]: OP_DRAW_TRIANGLE (Rasterizing primitive mesh)\n", i);
            break;
        case MY_STUB_OP_FLUSH:
            pr_info("my_stub_drm: [MOCK HARDWARE] Cmd [%d]: OP_FLUSH (Execution pipeline flush complete!)\n", i);
            goto execution_done;
        default:
            pr_err("my_stub_drm: [MOCK HARDWARE] Cmd [%d]: UNKNOWN OPCODE (0x%x)! Halting execution.\n", i, opcode);
            ret = -EINVAL;
            goto execution_done;
        }
    }

execution_done:
    pr_info("----------------------------------------------------\n");

    /* 4. Unmap the kernel-space pointer and drop our tracking object references */
    drm_gem_vunmap(obj, &map);
    drm_gem_object_put(obj);

    return ret;
}

static int my_stub_gem_map_ioctl(struct drm_device *dev, void *data, struct drm_file *file_priv)
{
    struct drm_my_stub_map_bo *args = data;
    struct drm_gem_object *obj;
    int ret;

    pr_info("my_stub_drm: Preparing mmap offset for Handle ID: %u\n", args->handle);

    /* 1. Look up the GEM object using the handle token provided by userspace */
    obj = drm_gem_object_lookup(file_priv, args->handle);
    if (!obj) {
        pr_err("my_stub_drm: Failed to find GEM object for handle %u\n", args->handle);
        return -ENOENT;
    }

    /* 2. Ask the DRM core to allocate a unique, fake 64-bit offset for this object.
     * If an offset was already allocated previously, it safely reuses it.
     */
    ret = drm_gem_create_mmap_offset(obj);
    if (ret) {
        pr_err("my_stub_drm: Failed to allocate fake mmap offset\n");
        drm_gem_object_put(obj);
        return ret;
    }

    /* 3. Extract the fake offset from the object's internal map node structure
     * and pass it back out to userspace via the argument pointer.
     */
    args->offset = drm_vma_node_offset_addr(&obj->vma_node);

    pr_info("my_stub_drm: Generated fake mmap offset ticket: 0x%llx\n", args->offset);

    /* 4. Release our lookup reference tracking count */
    drm_gem_object_put(obj);

    return 0;
}

/* Custom IOCTL Handler: Executes when userspace requests memory allocation */
static int my_stub_gem_create_ioctl(struct drm_device *dev, void *data, struct drm_file *file_priv)
{
    struct drm_my_stub_create_bo *args = data;
    struct drm_gem_shmem_object *shmem;
    int ret;

    pr_info("my_stub_drm: Received request to allocate %llu bytes of video memory!\n", args->size);

    /* Allocate an anonymous shmem-backed GEM object through core helpers */
    shmem = drm_gem_shmem_create(dev, args->size);
    if (IS_ERR(shmem)) {
        return PTR_ERR(shmem);
    }

    /* Create a static tracking structure to hold our slightly modified table copy */
    static struct drm_gem_object_funcs overridden_funcs;
    
    /* If we haven't set up our copy yet, initialize it once */
    if (!overridden_funcs.free) {
        /* Deep-copy the entire standard operational table from the core object */
        overridden_funcs = *shmem->base.funcs; 
        
        /* Surgically replace ONLY the free pointer with our custom logging function */
        overridden_funcs.free = my_stub_gem_free_object; 
    }

    /* Point this specific object allocation to our overridden layout */
    shmem->base.funcs = &overridden_funcs;

    /* Convert the newly created GEM object into a unique integer handle bound to this specific file descriptor */
    ret = drm_gem_handle_create(file_priv, &shmem->base, &args->handle);

    /* Decrement the object's reference counter. The handle creation step hooks the 
     * object to the userspace process context, which holds its own reference. 
     */
    drm_gem_object_put(&shmem->base);

    if (ret) {
        pr_err("my_stub_drm: Failed to generate a GEM handle for userspace.\n");
        return ret;
    }

    pr_info("my_stub_drm: Allocation success! Assigned Handle ID: %u\n", args->handle);
    return 0;
}

/* * Map our custom command ID to our processing function.
 * DRM_MY_STUB_CREATE_BO is parsed out automatically by DRM_IOCTL_DEF_DRV
 */
static const struct drm_ioctl_desc my_stub_ioctls[] = {
    {
        .cmd = DRM_IOCTL_MY_STUB_CREATE_BO,
        .func = my_stub_gem_create_ioctl,
        .flags = DRM_RENDER_ALLOW,
        .name = "MY_STUB_CREATE_BO"
    },
    {
        .cmd = DRM_IOCTL_MY_STUB_MAP_BO,
        .func = my_stub_gem_map_ioctl,
        .flags = DRM_RENDER_ALLOW,
        .name = "MY_STUB_MAP_BO"
    },
    {
        .cmd = DRM_IOCTL_MY_STUB_EXECBUF,
        .func = my_stub_gem_execbuf_ioctl,
        .flags = DRM_RENDER_ALLOW,
        .name = "MY_STUB_EXECBUF"
    },
    {
        .cmd = DRM_IOCTL_MY_STUB_EXECBUF_ASYNC,
        .func = my_stub_gem_execbuf_async_ioctl,
        .flags = DRM_RENDER_ALLOW,
        .name = "MY_STUB_EXECBUF_ASYNC"
    },
    {
        .cmd = DRM_IOCTL_MY_STUB_WAIT_FENCE,
        .func = my_stub_gem_wait_fence_ioctl,
        .flags = DRM_RENDER_ALLOW,
        .name = "MY_STUB_WAIT_FENCE"
    },
};

/* 1. File Operations configuration for the DRM Node */
static const struct file_operations stub_drm_fops = {
    .owner          = THIS_MODULE,
    .open           = drm_open,
    .release        = drm_release,
    .unlocked_ioctl = drm_ioctl,
#ifdef CONFIG_COMPAT
    .compat_ioctl   = drm_compat_ioctl,
#endif
    .fop_flags      = FOP_UNSIGNED_OFFSET,
    .mmap           = drm_gem_mmap,
};

/* 2. Main DRM Driver Identity Configuration */
static struct drm_driver stub_driver = {
    .driver_features = DRIVER_GEM, /* Prepare flags for future stages */
    .fops            = &stub_drm_fops,
    .ioctls             = my_stub_ioctls,
    .num_ioctls         = ARRAY_SIZE(my_stub_ioctls),
    .name            = "my_stub_gpu",
    .desc            = "Custom Minimal Stub DRM Driver",
    .major           = 1,
    .minor           = 0,
};

/* 3. Platform Probe: Triggered when our virtual platform device matches */
static int stub_probe(struct platform_device *pdev)
{
    struct drm_device *ddev;
    int ret;

    // Allocate and initialize a basic DRM device structure bound to our platform
    ddev = drm_dev_alloc(&stub_driver, &pdev->dev);
    if (IS_ERR(ddev)) {
        pr_err("my_stub_drm: Failed to allocate DRM device\n");
        return PTR_ERR(ddev);
    }

    // Save the DRM device pointer inside the platform device for tracking
    platform_set_drvdata(pdev, ddev);

    // Register the DRM device with the operating system core
    ret = drm_dev_register(ddev, 0);
    if (ret) {
        pr_err("my_stub_drm: Failed to register DRM device\n");
        drm_dev_put(ddev);
        return ret;
    }

    pr_info("my_stub_drm: Stub DRM Driver registered successfully as card node!\n");
    return 0;
}

/* 4. Platform Remove: Clean up when the module is unloaded */
static void stub_remove(struct platform_device *pdev)
{
    struct drm_device *ddev = platform_get_drvdata(pdev);

    if (ddev) {
        drm_dev_unregister(ddev);
        drm_dev_put(ddev);
    }

    pr_info("my_stub_drm: Stub DRM Driver unloaded cleanly.\n");
}

/* 5. Virtual Platform Bus Matching Configuration */
static struct platform_driver stub_platform_driver = {
    .probe  = stub_probe,
    .remove = stub_remove,
    .driver = {
        .name = "my_stub_platform_gpu",
    },
};

/* Module Initialization Entry Point */
static int __init my_stub_drm_init(void)
{
    int ret;

    // Step A: Register the platform driver backend
    ret = platform_driver_register(&stub_platform_driver);
    if (ret)
        return ret;

    // Step B: Manually instantiate a virtual hardware platform device 
    // This forces the platform bus to match names and call our .probe() function
    stub_pdev = platform_device_register_simple("my_stub_platform_gpu", -1, NULL, 0);
    if (IS_ERR(stub_pdev)) {
        platform_driver_unregister(&stub_platform_driver);
        return PTR_ERR(stub_pdev);
    }

    stub_wq = alloc_workqueue("my_stub_engine_wq", WQ_UNBOUND, 1);

    return 0;
}

/* Module Unload/Exit Entry Point */
static void __exit my_stub_drm_exit(void)
{
    if (stub_wq) {
        destroy_workqueue(stub_wq);
    }
    platform_device_unregister(stub_pdev);
    platform_driver_unregister(&stub_platform_driver);
}

module_init(my_stub_drm_init);
module_exit(my_stub_drm_exit);