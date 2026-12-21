# KestrelEngine

A lightweight, data-oriented **C++20 Vulkan & OpenXR** game and simulation engine built from scratch. Designed around low CPU/GPU overhead, explicit synchronization, bindless resource management, and real-time spatial acceleration.

<!-- Drag and drop a short MP4/GIF of the 6,761 rigid-body pile test here on GitHub -->
<!-- ![6,761 Rigid Body Stress Test](https://github.com) -->



## Core Architecture

* **Modern Vulkan Renderer (`vulkan::raii`):** Multi-object GPU instance buffer rebuilding, descriptor indexing (bindless texture array), and explicit pipeline barriers.
* **Slang Shader Pipeline:** Shaders authored in **Slang** (`shader.slang`) and compiled directly to **SPIR-V 1.6** with unified vertex/fragment entry points.
* **Two-Tier Spatial Acceleration (`spacial.cpp`):** Per-frame bottom-up **BVH2** construction converted into a cache-friendly 4-wide **BVH4**, paired with **SIMD-accelerated raycasting** (`-march=x86-64-v3` / AVX2).
* **Decoupled Fixed-Timestep Physics (`physics.cpp`):** Powered by **Jolt Physics**; BVH rebuilds trigger strictly on physics ticks while rendering and SIMD ray queries run unlocked every frame.
* **VR-Ready Foundation:** Integrated **OpenXR** loader alongside desktop GLFW windowing.

## Performance Benchmarks

Tested on a mid-range desktop (**AMD Ryzen 5 7600X** + **NVIDIA RTX 4070 Super**) compiled with `-O3 -march=x86-64-v3` on Linux (`0.5s` rolling CPU FPS average, hardware-timed GPU frame duration). Every test runs per-frame instance buffer updates, active Jolt rigid-body simulation, per-physics-tick BVH2 → BVH4 rebuilds, and per-frame SIMD BVH4 raycasts.

| Scene Load | Free-Fall CPU | Peak Collision CPU | Settled Pile CPU | Settled GPU Frame Time |
| :--- | :--- | :--- | :--- | :--- |
| **1,621 bodies** (`9×9×20` + floor) | ~5,849 FPS (`0.17 ms`) | ~4,414 FPS (`0.23 ms`) | ~4,950 FPS (`0.20 ms`) | `0.033 ms` (~30,300 FPS eq.) |
| **6,761 bodies** (`13×13×40` + floor) | ~2,829 FPS (`0.35 ms`) | ~744 FPS (`1.34 ms`) | ~1,224 FPS (`0.82 ms`) | `0.138 ms` (~7,240 FPS eq.) |

* **Linear GPU Scaling:** Scaling rigid-body count by **4.17×** (`1,621` → `6,761`) scales settled GPU time by **4.18×** (`0.033 ms` → `0.138 ms`), confirming zero draw-call or descriptor-binding bottlenecks.
* **VR Frame-Budget Headroom:** Even during worst-case simultaneous impact of 6,760 dynamic bodies (`1.34 ms` CPU / `0.179 ms` GPU), total frame time remains **>5× faster** than a strict 120 Hz (`8.33 ms`) VR refresh budget.

## Dependencies & Third-Party Licenses

All dependencies use permissive open-source licenses:
* **Vulkan SDK** (with `slangc` SPIR-V compiler) — Apache 2.0
* **Jolt Physics** (vendored in `JoltPhysics/`) — MIT License
* **OpenXR SDK Loader** — Apache 2.0
* **GLFW** — zlib/libpng License
* **GLM** — MIT License
* **stb_image** & **tinyobjloader** — Public Domain / MIT License

## Building from Source

### Prerequisites
* C++20 compiler (GCC 11+, Clang 14+, or MSVC 2022)
* CMake 3.20+
* [Vulkan SDK](https://lunarg.com) (including `slangc`)
* `glfw3` and `openxr` development packages

### Build & Run (Linux / Windows)

```bash
git clone https://github.com
cd KestrelEngine
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
cd build && ./vulkan_vr_game_app

Roadmap

• [ ] Full OpenXR stereo swapchain & controller input integration
• [ ] Runtime scene serialization & ImGui profiling/BVH debug overlay
• [ ] Frustum & occlusion culling via GPU compute / BVH4 traversal
• [ ] Multi-command-buffer batched texture & mesh streaming

License

This project is licensed under the MIT License — see the LICENSE file for details
