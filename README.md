# KestrelEngine

A lightweight, data-oriented **C++20 Vulkan & OpenXR** game and simulation engine built from scratch. Designed around low CPU/GPU overhead, explicit synchronization, bindless resource management, and real-time spatial acceleration.

https://github.com/user-attachments/assets/b08ebf30-4fad-49eb-be38-8041b65e828b

## Core Architecture

* **Modern Vulkan Renderer (`vulkan::raii`):** Multi-object GPU instance buffer rebuilding, descriptor indexing (bindless texture array), and explicit pipeline barriers.
* **Slang Shader Pipeline:** Shaders authored in **Slang** (`shader.slang`) and compiled directly to **SPIR-V 1.6** with unified vertex/fragment entry points.
* **Two-Tier Spatial Acceleration (`spacial.cpp`):** Per-frame bottom-up **BVH2** construction converted into a cache-friendly 4-wide **BVH4**, traversed via **AVX2 SIMD intrinsics** (`-march=x86-64-v3`).
* **Decoupled Fixed-Timestep Physics (`physics.cpp`):** Powered by **Jolt Physics**; BVH rebuilds trigger strictly on physics ticks while rendering and SIMD ray queries run unlocked every frame.
* **VR-Ready Foundation:** Integrated **OpenXR** loader alongside desktop GLFW windowing.

## Performance Benchmarks

Tested on a mid-range desktop (**AMD Ryzen 5 7600X** + **NVIDIA RTX 4070 Super**) compiled with `-O3 -march=x86-64-v3` on Linux (`0.5s` rolling CPU FPS average, hardware-timed GPU frame duration). Every test runs per-frame instance buffer updates, active Jolt rigid-body simulation, per-physics-tick BVH2 → BVH4 rebuilds, and per-frame AVX2 SIMD BVH4 raycasts.

| Scene Load | Free-Fall CPU | Active Impact CPU | Settled (Sleeping) CPU | Settled GPU Frame Time |
| :--- | :--- | :--- | :--- | :--- |
| **1,621 bodies** (`9×9×20` cubes + floor) | ~6,798 FPS (`0.15 ms`) | ~5,574–6,078 FPS (`0.16–0.18 ms`) | ~6,885 FPS (`0.15 ms`) | `0.039 ms` |
| **6,761 bodies** (`13×13×40` cubes + floor) | ~4,447 FPS (`0.22 ms`) | ~102–288 FPS (`3.47–9.83 ms`) | ~5,487 FPS (`0.18 ms`) | `0.085 ms` |

* **Solver & Floor-Bounds Changelog:** Cached `modelMatrix` and world-space AABBs directly on `Object` (raising free-fall speed), raised Jolt's contact-constraint cap so zero cubes clip through the floor (increasing transient peak-impact solver cost), and enlarged the static floor so no cubes spill off and keep simulation islands awake indefinitely—allowing the settled `6,761`-body pile to sleep at `~5,487 FPS` (`0.18 ms` CPU) and `0.085 ms` GPU.
* **VR Frame-Budget Headroom:** Even under full `6,761`-body contact solving (`3.67 ms` active pile CPU / `0.31–0.60 ms` GPU), total frame time stays well inside a **120 Hz (`8.33 ms`)** VR frame budget.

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
git clone https://github.com/cv2violet-sys/KestrelEngine
cd KestrelEngine
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
cd build && ./vulkan_vr_game_app
```

## Roadmap

* [ ] Full OpenXR stereo swapchain & controller input integration
* [ ] Runtime scene serialization & ImGui profiling/BVH debug overlay
* [ ] Frustum & occlusion culling via GPU compute / BVH4 traversal
* [ ] Multi-command-buffer batched texture & mesh streaming

## License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file for details.
