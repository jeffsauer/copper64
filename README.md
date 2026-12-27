# copper64

A Blood port of [zinc64](https://github.com/binaryfields/zinc64) (Rust
0.9.0) — a Commodore 64 emulator: 6510 CPU, 6567/6569 VIC-II, 6581 SID,
6526 CIA, loader, debug disassembler, and a `pkg/ui` GUI.

## Build

```sh
blood test    # 48 tests
blood check
blood lint
blood build   # -> ./copper64
./copper64    # GUI (NTSC by default; --model pal for PAL)
```

See `NOTES.md` for porting notes, unportable parts, and verification.
