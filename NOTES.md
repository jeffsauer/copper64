# Porting notes: copper64 (Blood port of zinc64 Rust 0.9.0)

Full port: headless core, VIC, SID, CIA, board/PLA, peripherals, C64
glue, app layer, debug crate, GUI and sound. `blood test` (48 tests),
`blood check`, `blood lint` (0 findings) and `blood build` all pass.

## Ported

- `cpu.blood` / `uops.blood` — 6510 micro-op CPU, all 256 opcodes.
  `board_cpu.blood` is generated mechanically from `cpu.blood` with
  `FlatBus` replaced by `Board` (the Rust `Bus` trait is concrete here).
- `ram.blood`, `rom.blood`, `cycle_counter.blood`, `timer.blood` —
  RAM/ROM, delay counter, 6526 CIA Timer.
- `cia.blood` — 6526 CIA: ports, timers, TOD, IRQ control.
- `vic.blood` — 6567/6569 VIC-II: raster unit, border/GFX/mux/sprite
  sequencers, bad lines, sprite DMA, framebuffer (504x312 PAL).
- `sid.blood` — native 6581 SID (replaces reSID C++): 3 voices,
  waveforms, ADSR, simple filter, cycle-accurate sampling. Identical
  register map.
- `board.blood` — PLA memory map (32 modes), expansion port, `Board`
  bus (RAM/ROM/IO, VIC/SID/CIA wiring, `tick`).
- `c64.blood` — `C64` glue: reset, mount, `run_frame`/`step`/`clock`,
  autostart, jam detection, `KEY_EVENT_CYCLES` keyboard draining.
- `peripherals.blood` — keyboard matrix, joystick, datassette/TAP,
  cartridge (all 7 hardware types).
- `loader.blood` — PRG, P00, BIN, TAP, CRT.
- `app.blood` — `SoundBuffer` circular buffer, `AudioRenderer`
  volume/mute, `Session` (jam handling, breakpoints), `KeyMap`,
  console commands (`load`/`ls`/`reset`/`help`).
- `debug.blood` — disassembler (all 154 valid opcodes, generated from
  `disassembler.rs`), instruction/operand enums, breakpoint manager,
  `DebugExecutor`.
- `gui.blood` — `pkg/ui` window: canvas paints the VIC framebuffer
  (1.6x tri pairs), ticks run one C64 frame and drain SID samples,
  keyboard Text/Key input enqueues into the C64 keyboard.
- `main.blood` — CLI matching Rust: `--help` byte-identical,
  `--version`, `--model`, `--console` (headless `Session` run),
  `--basic`/`--charset`/`--kernal` ROM paths (default `res/rom/`),
  `--bp`, `--warp`, `--nosound`, `--nosidfilters`, `--joydev*`,
  `--jamaction`, `--log*`, `--speed`, `--sound-rate`, `--sound-samples`.
  Exit codes: help/version 0, unknown flag 1, invalid `--model` 101.
  GUI mode runs `pkg/ui` with the same image mounted.

## Unportable / done differently

- OpenGL/glutin video + cpal audio device -> `pkg/ui` canvas and a
  plain `SoundBuffer` drain (no audio hardware in Blood).
- reSID (C++) -> native `sid.blood`.
- Debug Monitor/RAP/charset TCP servers -> `DebugExecutor` only.
- Rust `dyn Read` loaders -> whole-file `Vec<u8>`; `dyn Tape` ->
  `TapTape`; `Box<dyn Handler>` -> `ConsoleCmd` enum.
- Rust `panic!` -> `std.Malformed` failure / exit code 101.
- `uops.blood`, `board_cpu.blood`, `debug.blood` disassembler are
  generated mechanically from the Rust sources (all arms).
- `log`/`info!` traces dropped; `cpu_show` reproduces the Rust
  `Display` format.

## Verification

```
blood test    # 48 passed
blood check   # ok
blood lint    # 0 findings
blood build   # ok: built copper64.main -> copper64
./copper64 --help   # header says copper64 (Rust original: zinc64)
./copper64 --version  # copper64 0.9.0
./copper64 --bogus; echo $?    # 1 (Rust: 1)
./copper64 --model bogus; echo $?  # 101 (Rust: 101)
timeout 5 ./copper64 --console ../zinc64/original/bin/6502_functional_test.bin
# runs without trap (BASIC loops forever, as in Rust console mode)
```

## GUI viewport (fixed)
The VIC framebuffer (504×312 PAL) has a black margin: `draw_row` starts at
cycle 11, so pixels x<76 are never drawn. The Rust renderer crops to the
model viewport (PAL offset 76,16 size 403×284; NTSC 77,16 size 418×235) and
scales that to fit. `gui_paint` does the same via `SystemModel`
`viewport_offset_*`/`viewport_width`/`viewport_height`, scaling the cropped
region to fit `v.width()`/`v.height()` (viewport-dependent, so resizes
rebuild) and centering it. `on_input` must be attached inside the `stack`
closure after the `col` — inside the `col` closure keys never arrive.
