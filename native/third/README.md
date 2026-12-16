# Native runtime dependencies

The native build uses local sources. The release archives include the applicable notices in licenses (Windows) or assets/licenses (Android). Keep the notices with redistributed builds. No sample game data, models or fonts are included.

| Component | Use | Source and notices |
|---|---|---|
| BA ClickFX Native 1.0.0 | Pointer bursts, trails and bloom. Includes effect textures and an OpenGL ES 3 adaptation. | [ba-click-fx 1.3.9](https://github.com/CialloKing/ba-click-fx/tree/da861a75bccaf0d8bc6de51596a3e180c0983c98), [MIT](ba-click-fx/LICENSE), [third-party notices](ba-click-fx/THIRD_PARTY_NOTICES.md) |
| Spine C++ 4.2 | Skeletal animation and clipping | [Origin and bounds checks](spine/SOURCE.md), [Spine Runtimes License Agreement](spine/LICENSE) |
| miniaudio 0.11.23 and stb_vorbis | Audio device, mixing and decoding | [Sources and hashes](miniaudio/SOURCES.md), [miniaudio](miniaudio/LICENSE), [Vorbis](miniaudio/STB-LICENSE) |
| libwebp 1.5.0 | Decoder and required DSP routines | [COPYING](libwebp-1.5.0/COPYING), [PATENTS](libwebp-1.5.0/PATENTS), [AUTHORS](libwebp-1.5.0/AUTHORS) |
| zlib 1.3.1 | Windows compression and decompression, Android links the system implementation | [License](zlib-1.3.1/LICENSE) |
| nlohmann/json 3.11.3 | JSON parser | [MIT](nlohmann/LICENSE.MIT) |
| stb | Image and font decoding | [License](stb/LICENSE) |
| NanoSVG | UI icons | [License and notices](nanosvg/LICENSE) |

Spine has its own license terms. See the linked agreement before using or distributing the runtime. The WebView implementation has a separate [runtime directory](../../runtime/).
