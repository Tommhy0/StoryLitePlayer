# Spine C++ runtime

The local source comes from [EsotericSoftware/spine-runtimes, branch 4.2](https://github.com/EsotericSoftware/spine-runtimes/tree/4.2/spine-cpp/spine-cpp). The 91 headers and 67 C++ files were checked against their upstream Git blob IDs on 2026-12-15. The [Spine Runtimes License Agreement](LICENSE) applies.

StoryLite adds bounds checks to `src/spine/SkeletonBinary.cpp` to reject truncated byte reads, truncated strings and invalid string references. It releases the partially built skeleton when those checks throw. The player reads only local data and supplies its own texture loader and extension in `core/memorial.cpp`. The runtime has no example models or bundled media.
