# DTPK container (M3-D, solved)

Dreamcast-era AM2 "Data TransPacK" used for all 69 BGM/VO/ST/PLAYER/LEVEL/
COIN/ANAUNCE packages in VF3tb.

## Container layout
```
0x00 'DTPK'
0x04 u32  package serial id (load-list ordinal 0..82 across the set)
0x08 u32  total file size
0x0C u32  0
0x10 u32  group tag (e.g. 0x02xxFF09/0A; low byte = package class:
          0x03 COIN, 0x09 VO/ST, 0x0A BGM/ANAUNCE/LEVEL, 0x00 PLAYER)
0x14 u32  ~0x00014D11 (format version constant)
0x18 u32  0x00200000 (bus/DMA size constant)
0x1C u32  0
0x20..    16 x u32 section-offset directory; nonzero slots sorted (zero
          holes are allowed); first nonzero slot always equals 0x60
          (end of the directory)
```
Sections run from each directory offset to the next offset; the final
section runs to EOF.

## Section roles (deduced, consistent across the set)
| index | size | role |
|---|---|---|
| 0 | 312-368 | bank header (voice counts/params; starts 01 00 08 0x00 |
| 1 | 144-7152 | sequence/event table (BGM: big; voices: small) |
| 2 | 132 | constant amplitude/log ramp table (00 07 0e 15 1c 24 ...) |
| 3 | 40-22556 | per-voice pointer/param table (u32 strides visible) |
| 4 | 3112 | constant block **only in ST/VO/PLAYER/LEVEL/COIN/ANAUNCE packs** |
| 5..last | big | **AICA ADPCM payload** (4-bit packed, Yamaha) |

## Payload (#5) codec — SOLVED
AICA on-chip 4-bit ADPCM, algorithm identical to MAME aica.cpp:
```
signal = 0; quant = 0x7F
per byte: low nibble FIRST, then high nibble
  x = (quant * QUANT_MUL[nib]) >> 3          # QUANT_MUL = ±(1,3,5,7,9,11,13,15)
  signal = clip16(signal + x)
  quant  = clamp(quant * TableQuant[nib&7] >> 8, 0x7F, 0x6000)
  TableQuant = [230,230,230,230,307,409,512,614]  (0.8984|1.1992|1.6|2.0|2.4)
```
Container inspection: `tools/dtpk_peek.py`. Payload tools:
`tools/dtpk_extract.py`, `tools/adpcm_decode.py`, `tools/dump_audio.py`,
waveform preview in `tools/wave_png.py`.

Validation: decoded `VO_AKI` WAV shows two clean voice phrases
(waveform-verified; zcr≈0.10, rail<1%).

## Timed sequence packets

`dtpk_event_next` reads the byte stream decoded by the firmware at
`0x5f14..0x6008`. It retains the status for packets that omit it, reads the
argument count from the status family, and uses bit 7 of the final argument
to distinguish a continuation from a following delay. `0xff` hands control
back to the pattern list. `dtpk_track_open` looks up a command and variant
in raw directory slot 3. `dtpk_track_next` follows the list offsets relative
to the track header, reads inline commands, and changes patterns at each
marker. Direct streams use a separate format and are outside this reader.

The packed `BGM_VAN.BIN` test opens command `0xa800`, variant 0. It reads two
inline commands and ten events in total, crossing from the first pattern at
file offset `0x17bc` to the next at `0x5fa4`. The reference FIFO stores
`cb110003`, `9b2f7a03`, and `9b2f0003` in the first pattern, with delays of
138 and 1 ticks before the continuation. The reader yields raw arguments.

```powershell
cmake --build build --target vf3dtpk
.\build\vf3dtpk.exe
python tools/oracle/arm_trace.py extract/analysis/vf3_intro_arm_bgm_window_ref/reference_arm.bin `
    --pc 0x69c4 --pc 0x6034 --pc 0x6004 --pc 0x6008 --pc 0x245c --limit 24
```

## Instrument and waveform selection

Raw slot 0 carries channel setups. At ARM PC `0x1278`, selectable setup 0
resolves to file offset `0x68` in `BGM_VAN.BIN`. Its 32-byte channel records
start eight bytes later. Byte 1's low nibble identifies the channel and
bytes 2 and 3 select the bank and program. The initial registers select
program 1 on channel 0 and program 9 on channel 15.

Raw slot 1 holds two nested tables of 16-bit relative offsets for bank and
program. Four optional layer offsets start at byte 8 of each program.
Within a layer the driver either scans key upper bounds, indexes a key-to-
articulation offset table, or indexes fixed-size articulations directly.
The resulting 64-byte articulation supplies a 16-bit waveform ID at
byte 2. IDs starting at `0x100` refer to the local package.

Raw slot 7 starts with a 32-bit last sample index (the record count minus
one, in all 69 banks of the disc), then 16-byte waveform descriptors.
The first word contains the file offset in bits 0–22, PCM format in
bits 23–24, and the loop flag in bit 25. The next word holds the loop
start and end as 16-bit sample indices. The fourth word gives the stored
byte span, including any padding.

The replay test validates all 44 local waveform descriptors and compares the
first four opening notes with the cold-boot ARM trace. It checks the selected
sample address, PCM format and loop points against writes at
`0x3304..0x3310`, with bank base `0x086e50`. This covers both PCM widths and
looped ADPCM.

`src/media/dtpk_player.c` sends these voices to the AICA mixer in C. It
derives pitch from the articulation, note, and bend range, and attenuation
from the response curve, articulation level, and channel setup. The
sequencer uses a 1 ms tick and accumulates fractions across PCM blocks.
The first audible frame in the native replay is 6130. The reference
key-on follows the play command by 6161 PCM frames, including the time
spent dequeuing and programming the sound device. Concurrent notes in
the native player begin on the same frame.

```powershell
python tools/oracle/arm_trace.py extract/analysis/vf3_intro_arm_bgm_window_ref/reference_arm.bin `
    --pc 0x1278 --pc 0x3144 --pc 0x3304 --pc 0x3308 --pc 0x330c --pc 0x3310 --limit 25
cmake --build build --target vf3nativeaudiotest
$env:SDL_AUDIODRIVER = 'dummy'
.\build\vf3nativeaudiotest.exe
```

## Effects and voices

Their tracks in raw slot 3 are direct streams: a header byte with bit 7 set
and then event packets whose 0xD0 family carries three argument bytes (key,
velocity, and 0x80 for "no delay"). The key picks an articulation of the one
program in raw slot 4, which has the form of slot 1's programs in mode 2.
`dtpk_effects_play` in `src/media/dtpk_player.c` plays them. The game numbers
its sounds; the word at `0x0C1025F0 + 4 * number` holds the command, high byte
first, and the variant (`src/media/stage_music.c`).

## Open items
- Sample rate not embedded visibly; play at ~22.05 kHz nominal
  (or AICA's 44.1k × FNS/OCT from the bank header).
- Playback currently handles the opening track's local instrument bank.
  Shared waveform banks, other commands, and DSP sends need separate validation.
- sec0/sec1/sec3/sec4 fine-grained fields unmapped.
- LV of VOF*FX packs differ from VO_* only by +1 dir slot (the 3112 table).
