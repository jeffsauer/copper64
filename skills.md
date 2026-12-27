# Skills — knowledge acquired porting zinc64 to Blood

Notes from porting **zinc64** (Rust 0.9.0, a Commodore 64 emulator) to
**copper64** (Blood 0.0.25). Covers the Blood language, `pkg/ui`, the
emulator hardware, and the workflow that made the port work.

## Blood language

- `pub fn main() -> u8` is the process exit status. `std.os.args()[0]`
  is the first argument (not the program name).
- `let` bindings are mutable by default; there is no `let mut`.
  No trailing `;`. `pub` exports items. `@derive(Copy)` on structs.
- Errors: `fails { E }`, propagate with `?` / `??`. Pattern-match with
  `if x is .Some(v)`; range patterns `a..=b` in `match` are forbidden —
  use `if` guards instead.
- Loops: `loop (i: u64 = 0) { continue(i + 1) }` for counted loops;
  `for _ in 0..n { ... }` for plain iteration.
- Pattern bindings in `is` borrow the scrutinee — use `.clone()` on the
  scrutinee before mutating it. `Vec`/`buf` `.clone()` deep-copies;
  plain assignment of a `buf` moves it.
- `std.Vec.view_linear` borrows a `[T]` slice — use it for read-only
  views (e.g. `VicBus` holds RAM/ROM as slices so `Board.tick` per CPU
  cycle copies only fat pointers, not 64 KB of RAM).
- Operator precedence trap: `|` binds tighter than `&` in some spots —
  always parenthesize `&`/`|` mixes. `(1 << bit) & bit_value` is
  always 0; a shift `(bit_value.to_u64() << bit).to_u8()` is what you
  usually want.
- Closures that capture can only go straight into a call whose
  parameter is written `f: T -> R` (no `move`/`mut`); a stored closure
  must be `fn(T) -> R` and capture nothing. `provide { std.sys.Host }`
  inside a `test` block is the way to give tests `std.sys.Fs`/`Stdio`.
- Gates, in order: `blood test`, then `blood check`, `blood lint`
  (0 findings), then `blood build`. `blood guide` and the Blood skill
  beat training-data instincts — Blood is newer than the training set.
- Project layout: `package.blood` (`Package { name, entry }`), flat
  `*.blood` files at the root, one `namespace`, entry `copper64.main`.

## pkg/ui (GUI)

- `ui.run(title, w, h, state, draw, on) -> u8` in `app/runner.blood`.
  Manifest needs `Dep { name: "ui", source: .Blood, allow_ffi: true }`
  and `Dep { name: "ui.app", ... }`, plus
  `allow_callbacks: ["blood_ui_live_relayout_cb"]`, then `blood pkg lock`.
- `ui.run` returns `2` without a renderer: `wgpu-native` v29.0.1.1
  must live at `/usr/local/include/webgpu` + `/usr/local/lib/libwgpu_native.so`
  (the `BLOOD_CC` wrapper approach fails: Blood rejects `-I` paths
  outside the package root).
- `ui.canvas.Ctx` caps at `CTX_TRIS = 128` triangles (only 64 pixels
  survive) — paint with unbounded `View.tris` quads and horizontal
  run-length encoding instead.
- `v.width()` / `v.height()` mark a frame viewport-dependent, so a
  window resize rebuilds the draw with the new size.
- `on_input` must be attached **inside** the `stack` closure, after
  the `col`; inside the `col` closure keys never arrive.
- `Cmds.after` queues an `Effect.After` — use it to re-arm a tick loop
  (here: 50 Hz catch-up against wall time, 20,000,000 ns per frame).
- `ui.run` has no initial-cmds hook: pre-run 150 frames before
  `ui.run` so the first keypress (or any `Tick`) arms the loop.
- `ui.KeyIn.Escape` is a real key event — map it to C64 RUN/STOP.

## Emulator hardware

- **6510 CPU**: micro-op pairs (`MicroOpPair`) from
  `load_program(ProgramId::...)` / `decode_opcode(opcode)`; `clock<B: Bus>`
  runs one cycle. `board_cpu.blood` is generated mechanically from
  `cpu.blood` (`Cpu6510` → `BoardCpu`, `FlatBus` → `Board`,
  `FLAG_*` → `BOARD_FLAG_*`, …) — generate, don't transcribe.
- **Models**: PAL 985248 Hz, 19656 cycles/frame (50.125 Hz),
  frame 504×312, Mos6569 VIC, Mos6581 SID. NTSC 1022727 Hz
  (≈1.023 MHz), 17095 cycles/frame (59.83 Hz), frame 512×263,
  Mos6567 VIC. Frame pacing must derive from the model:
  `frame_ns = cycles_per_frame * 1e9 / cpu_freq` — hardcoding
  20 ms runs NTSC at 50 Hz and slows its CPU to ~855 kHz.
- **VIC-II**: PAL frame = 23184 clocks (312×63+1), not 19656.
  `draw_row` starts at cycle 11, so framebuffer pixels x<76 are never
  drawn; the Rust renderer crops to the model viewport (PAL 76,16 /
  403×284; NTSC 77,16 / 418×235). The 40×25 text area is fixed in
  both models: framebuffer x 124..444, y 51..251 (320×200 px,
  `BorderUnit` thresholds) — paint that at a fixed 4:3 aspect,
  filling the limiting dimension, centered both ways.
- **SID**: replace reSID (external C++) with a native Blood SID —
  3 voices, waveforms, ADSR, simple filter, cycle-accurate sampling,
  identical register map.
- **Keyboard**: drain queued keys per-instruction inside
  `run_frame_until`, spaced 20000 cycles apart (6000/10000 made
  KERNAL GETIN miss keys). A single 20000-cycle RUN/STOP press can
  fall between BASIC's CHRIN polls — queue the press 5× before the
  release. `set_key`'s bit-set term must be a shift, not
  `(1 << bit) & bit_value`.
- **KERNAL/BASIC init**: ~96 frames the screen is still empty,
  128+ frames the greeting appears; pre-run 150 frames before
  showing the GUI.
- **Palette**: use exact Rust `Palette::default()` RGB values —
  index 14 is `(108, 94, 181)` light blue, not grey.

## Workflow that worked

- Generate mechanically from the Rust sources (`uops.blood` all 256
  arms, `board_cpu.blood`, `debug.blood` disassembler) — transcription
  errors are the main source of bugs.
- Verify with numbers, not screenshots alone: `body_topology`,
  `inspect.holes`, `inspect.thickness`, `inspect.interference`,
  `measure` (bbox), and pixel-exact border-bbox checks on screenshots
  (Python + PIL).
- End-to-end GUI checks with Hyprland: launch `./copper64`, drive it
  with `wtype` (use `wtype -k Return`, not typing "Enter"),
  `omarchy agent computer screenshot --window copper64`, and
  `hyprctl dispatch 'hl.dsp.window.resize({ x = 806, y = 500,
  relative = false })'` after focusing via
  `hl.dsp.focus({ window = "class:copper64" })` and floating the
  window first (`hl.dsp.window.float("0xADDR")`).
- CLI parity targets (Rust): `--help`/`--version` exit 0, unknown
  flag exit 1, invalid `--model` exit 101 (panic).
- `6502_functional_test.bin` runs to `42 52 4b ff nvbdizc`.
- `--warp` removes the frame-rate cap (`frame_rate()` returns `None`);
  in the Blood port it is accepted but not yet wired into `gui_on`.

## Commodore 64 Programmers Reference Guide

https://archive.org/details/c64-programmer-ref

