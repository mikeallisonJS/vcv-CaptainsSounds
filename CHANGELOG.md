### 2.2.0
- VBNO's DSP is now a voice kernel with unit tests (`make -C tests`). Pitch from the knobs is unchanged.
- Fix VBNO's pitch after the engine sample rate changes: it played about 8 semitones sharp after switching from
  44.1 kHz to 96 kHz, and its phase started from uninitialised memory.
- VBNO's pitch CV follows 1V/oct with 0 V = C4: octave CV rounds down, note CV takes the semitone above C, and the
  same V/oct into both plays its nearest semitone. A, A# and B no longer jump 21 semitones up (0.75 V was F#5, now A4).
- VBNO's sync input is a hard sync: each rising edge (0 V to 1 V or more, such as MIDI-CV's retrigger) restarts the
  wave's cycle. It used to do nothing audible.
- Dip's DSP is now a filter kernel with unit tests; it sounds the same. It no longer reads an uninitialised sample
  rate when created, and recomputes a cutoff only when its knob, CV or the sample rate changes.
- Tidy the headers and remove dead code; no change to sound or panels.
- The build no longer downloads MoogLadders: Dip's ladder filter lives in `src/DipFilterKernel.hpp` and used only
  its value of pi.

### 2.1.0
- Bring back DBug for Rack 2 (#39). It now uses a small versioned protocol over Rack's expander messages
  (`src/DBugProtocol.hpp`): the sender copies text into DBug's own buffer and never passes pointers, DBug is found
  by plugin and model slug, and DBug validates every message before showing it. Next to any module that doesn't
  speak the protocol (Audio-8, third-party modules, another DBug) it shows a waiting screen and never reads that
  module's memory. Any plugin can send to it by copying the one header, which is MIT-licensed so plugins under
  any license can use it; see `examples/dbug-sender`.
- Fix the cause of DBug's crashes (#39, and earlier #24, #35): its 20x256 text buffer was cast to an array of
  pointers, so text was read as addresses; it drew 8 lines instead of 20; and its buffers were never freed.
- Nip sends one line per polyphonic channel to DBug.
- Dip sends its six lines to DBug again.
- Add unit tests for the DBug protocol (`make -C tests`), run in CI.

### 2.0.0
- Update to VCV Rack SDK 2.0 pre-release
- Remove DBug for now due to crashes with new SDK.
- Build with the VCV Library's cross-compiling toolchain: drop the Makefile's host-OS SDK check (#53), use the
  standard `RACK_DIR`, and pin the MoogLadders download to a commit with a checksum.
- Build all four platforms (lin-x64, win-x64, mac-x64, mac-arm64) in CI against Rack SDK 2.6.6.
- Fix the compiler warnings raised by GCC 16 and Apple clang (no behaviour change).

### 1.0.7
- Fix Dbug crashes on 3rd party non-CSModule modules

### 1.0.6
- Cleaned up Dbug output
- Fixed Several Dbug crash scenarios (core modules still causing issues)
- Added Test Rack to project
- Added 2x oversampling in Nip to avoid aliasing (Not original plan, but it felt & sounded right)
- Fixed several bugs that caused crashing & strange results in DBug
- Added polyphony to Nip
- Added polyphony to Pow
- Cleaned up Dip internal code
- Fix polyphony in MIO
- Switched all non-blank modules to CSModule base internally
- Added DBugMessages debugMsg to CSModule base class

### 1.0.5 (6/5/2020)
- Added DIP module parallel HP/LP filter - Huovilainen Moog Ladder based
- Added DBug module debug extender for developers
- Added 8hp blank module
- Added CSFilterBase base internally
- Added CSModule base internally
- Added clang-format
- Added vscode project files to repo
- Added MoogLadders dependency

### 1.0.4 (5/23/2020)
- Added MIO 3->1 dual polyphonic mixer
- Added IMO 1->3 dual polyphonic multiplier
- Internal oscillator refactor
- Create custom internal generic maths for min/max/clamping
- Refactor non-rack namespace to not require rack
- Move oscillator methods out of dsp namespace
- exclude Illustrator files from build

### 1.0.3 (5/21/2020)
- Added Nip hard clipper
- Added Pow voltage generator and attenuator
- Added initial internal layout methodology
- Added internal voltage clamp methods

### 1.0.2 (5/20/2020)
- Added custom knobs & inputs
- Added Blank901, Blank902, Blank904 Blank Panels

### 1.0.1 (5/18/2020)
- Fixed VBNO - Wave input CV - 10v
- Added Changelog

### 1.0.0 (5/18/2020)
- Added VBNO
