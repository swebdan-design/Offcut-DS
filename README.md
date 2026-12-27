# OFFCUT DS

An MPC-style sampler for the Nintendo DSi XL (and DS), by Synth Centric. Sibling to ETCH DS, but nothing here is generative: you load, cut, play and arrange your own sounds.

**Status: console test 0.1.** The first milestone measures the real console before the full app is built on those numbers. It has run in an emulator in DS and DSi mode, not yet on hardware.

- **Download:** [`release/Offcut_DS_Test_0.1.zip`](release/Offcut_DS_Test_0.1.zip)
- **Manual:** [`docs/MANUAL.md`](docs/MANUAL.md), also as a PDF in the zip. It covers setup, use, and where to find free, legal sounds.

## Folders

| Path | Holds |
|---|---|
| `arm9/source` | `engine.arm.c` voices, bass, effects · `samples.c` memory, WAV, SoundFonts · `bench.c` the check · `ui.c` the screens |
| `arm7/source` | Audio clock, buttons, touch |
| `common/ipc.h` | What the two processors share |
| `card/offcut` | The loop and SoundFont that go on the SD card |
| `tools` | `make_sounds.py` generates every sound; `package.py` makes the manual PDF and the zip; `melonds_harness` runs the ROM without a screen |
| `tests/host` | Tests that run on a computer |
| `design` | The mock-ups (`mockups/index.html`) and the feasibility measurements |

## Build and test

Needs [BlocksDS](https://blocksds.skylyrac.net/) (built with 2.1.0).

```
make            # offcut_test.nds
make test       # WAV import, SoundFont loading, damaged files, the sound engine
make -C tests/host SF="path/to/other.sf2"    # loads and plays every sound in another bank
```

## Design in brief

- 32,728 Hz, blocks of 128 samples (3.91 ms), rendered two blocks ahead. Buttons are read once per block, so a hit sounds 8 to 12 ms later.
- 24 voices: 16 for pads and 8 for the instrument, each with a filter.
- SoundFonts load one instrument at a time: one loudness layer, mono, C2 to C6, resampled with exact loop lengths.

See [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) for licences of the parts used.
