# Death Engine

Death Engine is the gradually extracted, reusable engine foundation for Death Craft, our original voxel sandbox game for Android.

## Direction
- Platform: Android NativeActivity (C++20 / NDK)
- Rendering API: OpenGL ES 3
- Target: mobile-first voxel sandbox
- Engine and game code will be separated incrementally; the current game remains playable during extraction.

## Engine layers (roadmap)
- Core: lifecycle, timing, logging, configuration
- Renderer: shaders, mesh buffers, textures, chunk rendering, lighting
- World: voxel storage, chunk streaming, terrain, biomes, persistence
- Physics: collision, gravity, movement and interaction
- Input: touch controls and controller abstraction
- Audio: sound playback and spatial audio
- Assets: resource loading and cache
- Game: Death Craft rules, crafting, inventory, mobs and UI

## Current extraction
The Core timing service is now in `engine/core/EngineTime`. It uses monotonic time, tracks elapsed time/frame count, and clamps frame delta to avoid huge updates after pauses. Existing systems are being moved behind engine interfaces in small tested steps.

## Build
Android APK builds are performed with the repository's Android CI workflow.
