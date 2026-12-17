# Glossary

Terms used in the code, the tests and the changelog.

## Rack module

One of the plugin's products as a user sees it in VCV Rack: Dip, Nip, Pow, VBNO, IMO, MIO, DBug and the Blanks. In
code, a `rack::Module` subclass (`src/X.hpp`/`src/X.cpp`) plus its widget. Its `process()` is a thin adapter: it
reads ports and knobs, calls a kernel and writes the outputs. Its param and port ids, their order and its slug are
saved in patches and never change.

## Kernel

The DSP of a Rack module as plain C++ with no `#include <rack.hpp>`, so `tests/` can build and test it without the
Rack SDK (like `src/DBugProtocol.hpp` and `src/DBugReceiver.hpp`). A header, or a header plus a `.cpp`. Kernels
hold the maths and state; the Rack module holds the ports, knobs, widgets and patch format.

## Voice kernel

VBNO's kernel, `captainssounds::VoiceKernel` in `src/VoiceKernel.hpp`. It quantises the octave and note knobs and
CVs to a pitch in semitones from C4, turns that into a frequency, advances the phase, handles sync and shapes the
wave (sine, triangle, saw, square, +/-5 V). Tested in `tests/test_vbno.cpp`.

## Dip filter kernel

Dip's kernel (planned): takes the LP and HP knob values (0..1) and the sample rate, maps them to cutoff frequencies
and returns the low-pass and high-pass outputs.

## Control-input kernel

The shared kernel (planned) that resolves a knob plus an optional CV into one value, and the polyphonic channel
count, using each Rack module's own rule (for example, CV multiplies the knob in Nip but replaces it in VBNO).

## Panel

A Rack module's widget layout: the SVG it draws, its width in HP, and where its knobs, ports, lights and screws sit.
Built by `CSModuleWidget` (`src/CSModuleWidget.*`).
