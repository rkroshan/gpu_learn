# gpu_learn: Building a Minimal Linux DRM Graphics Driver from Scratch

A progressive, stage-by-stage implementation of a minimal Linux Direct Rendering Manager (DRM) Graphics Driver and Graphics Execution Manager (GEM) memory pipeline. This repository tracks the evolution of a mock GPU driver capable of memory allocation, page-aligned userspace memory mapping (`mmap`), and parallel, asynchronous hardware command execution using kernel `dma_fence` synchronization primitives.

---

## 🚀 Architecture & Pipeline Overview

The project evolves step-by-step from a simple platform device stub into a fully concurrent, dual-threaded graphics processing subsystem:



1. **Userspace Submission:** A custom runtime app utilizes memory mappings to bake graphics commands (`OP_CLEAR_COLOR`, `OP_DRAW_TRIANGLE`) directly into an allocated GEM memory pool.
2. **Asynchronous Handshake:** Userspace requests command dispatch via the `EXECBUF_ASYNC` IOCTL and immediately receives a tracking ticket (**Fence ID**) from the kernel.
3. **Background Compute Engine:** The driver schedules the payload onto a private, out-of-band kernel workqueue (`WQ_UNBOUND`) acting as a single-threaded execution pipeline. This allows userspace to continue intensive CPU physics and frame calculations in parallel.
4. **Hardware Synchronization:** Once background processing wraps up, the background thread fires `dma_fence_signal()`, instantly releasing any userspace thread blocked on the `WAIT_FENCE` synchronization barrier.

---

## 📂 Implementation Roadmap (Stages 1 through 7)

Instead of managing multiple fragmented files, the driver file updates progressively across these historical development milestones:

### 🔹 Stages 1–3: The Kernel Foundation
* **Goal:** Establish a baseline kernel module footprint.
* **Details:** Handcrafts a dummy out-of-tree platform device (`my_stub_platform_gpu`), wires up classic file operation structures (`fops`), and attaches a custom DRM card node under `/dev/dri/cardX`.

### 🔹 Stage 4: Memory Allocation Engine (GEM Objects)
* **Goal:** Dynamic memory assignment.
* **Details:** Introduces Graphics Execution Manager (GEM) helper hooks. Implements the custom `DRM_IOCTL_MY_STUB_CREATE_BO` IOCTL to safely construct and reference-track internal video buffer objects (BOs).

### 🔹 Stage 5: Virtual Memory Bridge (`mmap`)
* **Goal:** Direct CPU-to-GPU memory sharing.
* **Details:** Leverages the core `drm_gem_create_mmap_offset()` utility to expose a page-aligned 64-bit fake mmap offset ticket via `DRM_IOCTL_MY_STUB_MAP_BO`. Connects `drm_gem_mmap` to the driver's layout to resolve standard userspace `mmap()` syscalls directly.

### 🔹 Stage 6: Synchronous Command Processor (`execbuf`)
* **Goal:** Command parsing.
* **Details:** Defines a strict mock GPU Instruction Set Architecture (ISA) containing hardware opcodes (`OP_NOP`, `OP_CLEAR_COLOR`, `OP_DRAW_TRIANGLE`, `OP_FLUSH`). Uses `drm_gem_vmap()` to capture the command stream pointer and read batch inputs sequentially.

### 🔹 Stage 7: Asynchronous Execution & `dma_fence` Pipeline
* **Goal:** Non-blocking parallelism.
* **Details:** Decouples the processing engine entirely from the synchronous IOCTL execution thread using a dedicated worker loop (`my_stub_job_worker`). Employs `dma_fence` handles to track, signal, and clean up asynchronous command boundaries flawlessly.

---

## 🛠️ Building & Verification Environment

The top-level `Makefile` handles cross-compiling the main driver module alongside standalone statically linked binary targets for clean injection into target environments.

### Prerequisites
Ensure your environment exports your relative path hooks, or modify the variable lines at the top of your local `Makefile`:
* `KDIR`: Path to your compiled Linux kernel source