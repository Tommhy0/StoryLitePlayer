# Native runtime dependencies

The native build uses local sources. The release archives include the applicable notices in licenses (Windows) or assets/licenses (Android). Keep the notices with redistributed builds. No sample game data, models or fonts are included.

| Component | Use | Source and notices |
|---|---|---|
| Spine C++ 4.2 | Skeletal animation and clipping | [Origin and bounds checks](spine/SOURCE.md), [Spine Runtimes License Agreement](spine/LICENSE) |
| miniaudio 0.11.23 and stb_vorbis | Audio device, mixing and decoding | [Sources and hashes](miniaudio/SOURCES.md), [miniaudio](miniaudio/LICENSE), [Vorbis](miniaudio/STB-LICENSE) |
| libwebp 1.5.0 | Decoder and required DSP routines | [COPYING](libwebp-1.5.0/COPYING), [PATENTS](libwebp-1.5.0/PATENTS), [AUTHORS](libwebp-1.5.0/AUTHORS) |
| zlib 1.3.1 | Windows compression and decompression, Android links the system implementation | [License](zlib-1.3.1/LICENSE) |
| nlohmann/json 3.11.3 | JSON parser | [MIT](nlohmann/LICENSE.MIT) |
| stb | Image and font decoding | [License](stb/LICENSE) |
| NanoSVG | UI icons | [License and notices](nanosvg/LICENSE) |

Spine has its own license terms. See the linked agreement before using or distributing the runtime. The WebView implementation has a separate [runtime directory](../../runtime/).