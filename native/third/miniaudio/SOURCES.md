# Native audio dependencies

The two upstream files are vendored without changes. Building and playing
audio require no network connection. Only `core/audio.cpp` compiles them.

| File | Upstream | SHA-256 |
|---|---|---|
| `miniaudio.h` | [miniaudio 0.11.23](https://github.com/mackron/miniaudio/blob/0.11.23/miniaudio.h) | `7e4f3f13c8fe66df2080ac3dd12a89193e3c2463cb7f067c798abd7331cd8ee6` |
| `stb_vorbis.c` | [stb f58f558](https://github.com/nothings/stb/blob/f58f558c120e9b32c217290b80bad1a0729fbb2c/stb_vorbis.c) | `4c7cb2ff1f7011e9d67950446b7eb9ca044f2e464d76bfbb0b84dd2e23e65636` |

`LICENSE` comes from miniaudio. `STB-LICENSE` is the license notice embedded
in stb_vorbis.c. Both notices are included in Windows and Android packages.
