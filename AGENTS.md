# AGENTS.md

Captain's Sounds: a VCV Rack 2 plugin (C++17). Modules: Blanks (901/902/904/908), Dip (filter), Nip (clipper),
IMO/MIO (poly mults), Pow (voltage source), VBNO (oscillator), DBug (debug display expander).

DBug's protocol lives in `src/DBugProtocol.hpp`, which other developers copy verbatim into their plugins: keep it
free of this plugin's symbols, and change the struct only with a new `VERSION` and inline namespace (`dbug::v2`).
`examples/dbug-sender` carries a copy that `make -C tests` checks is identical; update both together.

## Building

A Rack 2 plugin builds against the **Rack SDK for the target platform**. There is one SDK per platform, and they are
not interchangeable:

```sh
# from the repo root
PLATFORM=lin-x64                              # or win-x64, mac-x64, mac-arm64
curl -fsSLO "https://vcvrack.com/downloads/Rack-SDK-2.6.6-$PLATFORM.zip"
unzip "Rack-SDK-2.6.6-$PLATFORM.zip"          # unpacks to ./Rack-SDK (git-ignored)
rm "Rack-SDK-2.6.6-$PLATFORM.zip"
export RACK_DIR="$PWD/Rack-SDK"
make dep                                      # fetches dependencies into dep/ (none today)
make dist                                     # -> dist/CaptainsSounds-<version>-<platform>.vcvplugin
make install                                  # optional: copy it into your local Rack plugins folder
```

`RACK_DIR` resolution in the `Makefile`: the environment wins. Without it, `./Rack-SDK` is used if present
(git-ignored), otherwise `../..` (the plugin checked out inside `Rack/plugins`). `make dist` needs `jq` and `zstd`;
Mac targets also need `rsync`.

Cross-compiling uses the target SDK plus a cross compiler: set `CC`/`CXX`/`STRIP` (Windows: `x86_64-w64-mingw32-*`)
or, on a Mac, `CROSS_COMPILE=x86_64-apple-darwin` or `arm64-apple-darwin`. Rack's `arch.mk` picks the platform from
`$(CC) -dumpmachine` or `CROSS_COMPILE`, never from the host.

## How the VCV Library builds it

The Library builds every platform on **GNU/Linux** with
[VCVRack/rack-plugin-toolchain](https://github.com/VCVRack/rack-plugin-toolchain) (crosstool-ng GCC for Linux and
MinGW-w64, osxcross clang for macOS). For each of lin-x64, win-x64, mac-x64 and mac-arm64 it sets `RACK_DIR` to that
platform's SDK and the cross tools in `CC`/`CXX`/`STRIP`, then runs, in a clean checkout:

```sh
make clean && make cleandep && make dep && make dist
```

So:

- The `Makefile` must never look at the host OS (`uname`), and must never validate the SDK or stop the build based on
  which SDK files exist. A Windows or Mac SDK has no `libRack.so`, and the build host is always Linux. v2.0.0 was
  dropped from the Library for exactly this (#53). The one file test allowed is the optional `./Rack-SDK` default,
  which only applies when `RACK_DIR` is unset (the Library always sets it) and never errors.
- `make dep` must work after `make cleandep` (an empty `dep/`), with nothing but the SDK's `dep.mk` tools.
  Dependencies are downloaded pinned to a commit and checked with `$(SHA256)`.
- Don't add shared-library dependencies or host-specific link flags; link static code into the plugin.

Releasing to the Library: bump `version` in `plugin.json`, add a `CHANGELOG.md` entry, merge to `main`, then comment
on [VCVRack/library#647](https://github.com/VCVRack/library/issues/647) with `version X.Y.Z` / `commit: <full sha>`.
Only Mike posts there; it is a public thread with an outside maintainer.

## CI

`.github/workflows/build.yml` (**Build**) runs on every push and PR to `main`. It builds all four platforms against
the 2.6.6 SDKs (lin-x64 and win-x64 with GCC/MinGW-w64 in Arch Linux, mac-x64 and mac-arm64 with Apple clang on
macOS) and uploads each `.vcvplugin` as an artifact. **All four Build jobs must be green before a PR asks for
review.** Each job also builds `examples/dbug-sender`, and lin-x64 runs `make -C tests` (DBug protocol and kernel unit tests, ASan +
UBSan, host compiler only). CI builds with `EXTRA_FLAGS=-Werror`, so a warning from any of the four compilers fails it; fix the
code, don't silence the warning. Reproduce locally with `make EXTRA_FLAGS=-Werror`.

GitHub's macOS arm64 pool often never gives `mac` a runner. So a push or `workflow_dispatch` on `main` runs `mac` on
agentx, Mike's self-hosted Mac (`[self-hosted, macos, agentx]`); pull requests stay on hosted `macos-26`. agentx's job hook
fails any job of this repo but a push or dispatch on `main` before a step runs, because anyone can open a PR that names
those labels; never route a PR job there. It is set up in Mike's `dev-setup` repo (`machines/agentx.md`).
`.github/workflows/rerun-unacquired.yml` re-runs a Build job GitHub cancelled without ever giving it a runner, up to
three attempts. It watches Build by its `name:`, so renaming Build means updating it too.

When the Library toolchain moves (new SDK, new GCC/clang), update `RACK_SDK_VERSION` and the container tag in the
workflow, the SDK version above, and the version and checksum in `.phoebe/get-rack-sdk.sh`.

## Phoebe

[Phoebe](https://github.com/JesusFilm/phoebe) works issues labelled `ready-for-agent` and opens a PR for each.
`phoebe.config.ts` holds its gates (CI's lin-x64 build and tests) and `.phoebe/` its prompts, which are
phoebe-agent 0.19.1's with three small fixes (#73): put repo rules in this file, not there, and take the shipped copies
again when Phoebe is upgraded. `.phoebe/get-rack-sdk.sh` pins the SDK version and checksum.

## Code conventions

- C++17, `.clang-format` (Chromium, 4-space indent, no column limit). Keep edits minimal and in the existing style.
- Everything lives in `namespace captainssounds` except the plugin glue (`pluginInstance`, `init`, the `modelX`
  globals), which is at global scope and declared once, in `src/plugin.hpp`; nothing else goes in that header.
  `src/captainssounds.hpp` holds the voltage clamps more than one Rack module uses (`clamp10VUnipolar`,
  `clamp5VBipolar`); use Rack's `clamp` otherwise, and keep a helper only one file uses in that file. Dip's
  knob-to-Hz mapping is `DipFilterKernel::knobToHz`/`hzToKnob`, shown on the knobs by `CutoffParamQuantity`
  (`src/Dip.hpp`). Each file includes what it uses.
- DSP lives in Rack-free **kernels** (see `GLOSSARY.md`), such as `src/VoiceKernel.hpp` for VBNO and `src/DipFilterKernel.hpp` for Dip: no `rack.hpp`, so
  `tests/` builds them without the SDK. A module's `process()` only reads ports and knobs, calls its kernel and writes
  outputs. Change a kernel's sound only with tests in `tests/` that pin the old and new values.
- Rack modules derive from `CSModule` (`src/CSModule.hpp`), the DBug sender base; the Blanks, which have no ports,
  derive from `rack::Module`. Widgets derive from `CSModuleWidget` / `CSSplitModuleWidget`
  (`addScrews`, `addParamKnob`, `addParamKnobWithInput`, `addInputJack`, `addOutputJack`). Set `hp` before layout.
- Enums `ParamIds`, `InputIds`, `OutputIds`, `LightIds` with `NUM_*` terminators; `config(...)`, `configParam(...)`.
- A new module needs all of: `src/X.hpp`/`src/X.cpp` (DSP + widget, and `Model* modelX = createModel<X, XWidget>("X")`
  at global scope in `X.cpp`), `extern Model* modelX;` in `src/plugin.hpp`, `res/X.svg`, `p->addModel(modelX)` in
  `src/plugin.cpp`, an entry in `plugin.json`, and a green Build.
- Module behaviour and DSP are user-facing: patches saved in Rack depend on param/port order and slugs. Never reorder
  enums or rename slugs; a behaviour change bumps the version.
- `make`-centric: no npm/yarn/pnpm here.

## Agent skills

Skills live in `.agents/skills/`, symlinked into `.claude/skills/`, installed from `mattpocock/skills`, `t3dotgg/tstack`,
`anthropics/skills` (`frontend-design`) and `pbakaus/impeccable`, and pinned by `skills-lock.json`. Don't edit them here; update with `npx skills update -p -y` (the one use of `npx` in this repo).
A skill added to the lock also needs its line in `.coderabbit.yaml`.

### Issue tracker

GitHub Issues on `mikeallisonJS/vcv-CaptainsSounds`, via the `gh` CLI. See `docs/agents/issue-tracker.md`.

### Triage labels

The five defaults (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`).
`ready-for-agent` sets Phoebe to work. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `GLOSSARY.md` at the root, and `docs/adr/` once there is a decision to record. See
`docs/agents/domain.md`.
