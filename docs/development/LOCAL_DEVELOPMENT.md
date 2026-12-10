# Local development guide

How to go from a clean machine to building, testing and flashing BreatheSense. Every command here comes from the repository scripts, `CMakeLists.txt`, `platformio.ini` or `.github/workflows/c1.yml`; where a step has **not** been run on a given platform, it says so.

**Status of the instructions**

| Marker | Meaning |
|---|---|
| **Verified (Mac)** | Run by the Product Owner on a macOS Intel Mac |
| **Verified (CI)** | Run by GitHub Actions on Ubuntu 24.04 (`.github/workflows/c1.yml`) |
| **Untested** | Follows the CI recipe; not yet run by us on this platform |

Just want to flash a downloaded firmware on a Mac? Use the shorter [macOS quick start](../hardware/MACOS_QUICK_START.md).

## A. Initial setup

### A1. Git and the repository

```sh
git clone https://github.com/solimena/breathe-sense.git
cd breathe-sense
```

### A2. uv and Python 3.13 (Verified, Mac)

[uv](https://docs.astral.sh/uv/) manages Python and runs tools in isolated environments (`uvx`). Install it (for example `brew install uv`) and then:

```sh
uv python install 3.13
```

**Why not the system `pip`?** On the Product Owner's Mac a global `pip install` failed with `externally-managed-environment`: the system Python is marked as managed by the OS (PEP 668) and refuses global installs. Use `uvx`/`uv run`, never `pip install` into the system Python.

**Why pin `cryptography`?** `esptool` depends on `cryptography`. Unpinned, uv selected a release for which the Mac had no prebuilt wheel, so it tried to build it from source, which needs a Rust toolchain and failed. The working combination is `--with "cryptography==48.0.1" --no-build-package cryptography` with `esptool==5.3.0` on Python 3.13. Keep it exactly (Verified, Mac).

### A3. Toolchain versions used by CI

| Tool | Version | Needed for |
|---|---|---|
| C++17 compiler, CMake | CMake 3.31.6 | native build and contract tests |
| Node.js | 24.23.0 (CI); the tests also ran on Node 22 | Node tests, parity, browser tests |
| Emscripten SDK | 4.0.23 | WASM / browser simulator |
| PlatformIO | 6.1.19 | firmware build (pioarduino platform 55.03.39 is downloaded by `platformio.ini`) |
| Playwright | 1.57.0 | browser tests only |

CI installs them like this (Verified, CI; on your machine use any equivalent install, **Untested** on macOS):

```sh
python -m pip install cmake==3.31.6 platformio==6.1.19      # CI uses a venv-like runner Python; on macOS use uvx, see below
git clone --branch 4.0.23 --depth 1 https://github.com/emscripten-core/emsdk.git /tmp/breathe-emsdk
/tmp/breathe-emsdk/emsdk install 4.0.23
/tmp/breathe-emsdk/emsdk activate 4.0.23
source /tmp/breathe-emsdk/emsdk_env.sh                       # needed in every new shell before tools/build-web.sh
```

With uv you can run PlatformIO without installing it globally (**Untested**): `uvx --python 3.13 --from platformio==6.1.19 pio --version`.

No special environment variables are required. For the firmware step CI puts the RISC-V toolchain that PlatformIO downloads on `PATH`: `export PATH="$HOME/.platformio/tools/toolchain-riscv32-esp/bin:$PATH"`.

## B. Daily development (no hardware needed)

Everything in this section runs without the kit. Results are simulated or synthetic and are not physical validation.

### B1. Native build and contract tests (Verified, CI)

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native -j 4
ctest --test-dir build/native --output-on-failure
```

`build/native/contract` can also be run directly. The build also produces `led-curves`, `led-profiles` and `native-replay` (used by the parity test).

### B2. Node tests (Verified, CI and local)

```sh
node --test tests/*.test.mjs
```

### B3. Dashboard-only build, no Emscripten

```sh
tools/build-web.sh --device-only      # copies the dashboard into build/device-web
```

This is also the filesystem image source for the firmware (`data_dir = build/device-web`).

### B4. WASM build, parity and local browser simulator (Verified, CI; needs the Emscripten SDK)

```sh
source /tmp/breathe-emsdk/emsdk_env.sh
tools/build-web.sh                    # builds WASM and fills build/preview and build/device-web
node tests/parity.mjs                 # needs the native build from B1
node tests/report.mjs
uv run --python 3.13 python -m http.server 3000 --bind 127.0.0.1 --directory build/preview
```

Open <http://127.0.0.1:3000>. (CI runs the same server with `python -m http.server`.)

### B5. Browser tests (Verified, CI; Playwright)

```sh
npm install --prefix /tmp/breathe-browser playwright@1.57.0
/tmp/breathe-browser/node_modules/.bin/playwright install --with-deps --only-shell chromium
python -m http.server 3000 --bind 127.0.0.1 --directory build/preview &
python -m http.server 3001 --bind 127.0.0.1 --directory build/device-web &
export BROWSER_MODULE=/tmp/breathe-browser/node_modules/playwright/index.mjs
node tests/browser.mjs && node tests/browser-scenarios.mjs && node tests/browser-dashboard.mjs
```

`tests/browser-dashboard.mjs` only needs the dashboard build (B3) served on port 3001. Set `BROWSER_EXECUTABLE=/path/to/chrome` to use an installed Chrome.

### B6. Compile the firmware and package it (Verified, CI; needs PlatformIO)

```sh
tools/build-web.sh --device-only
export PATH="$HOME/.platformio/tools/toolchain-riscv32-esp/bin:$PATH"
pio run -t buildfs
cp .pio/build/xiao_esp32c6/littlefs.bin build/c1-littlefs.bin
pio run -j 4
tools/package-firmware.sh build/c1-littlefs.bin     # writes build/firmware-bundle/ with SHA256SUMS
```

The first `pio run` downloads the platform, toolchain and NimBLE library, so it needs internet. The firmware cannot be compiled by the native or WASM builds; compile errors in `firmware/` appear only here or in CI. The bundle has the same four-file layout as the CI artifact (`bootloader.bin`, `partitions.bin`, `firmware.bin`, `littlefs.bin`). Flashing and serial use are the same as in the [macOS quick start](../hardware/MACOS_QUICK_START.md); read the [hardware runbook](../C1_HARDWARE.md) first for backup and restore.

## C. Installing a CI firmware artifact (macOS, Verified)

Follow the [macOS quick start](../hardware/MACOS_QUICK_START.md): download `breathesense-xiao-esp32c6` from the green Actions run, `shasum -a 256 -c SHA256SUMS`, find the port with `ls /dev/cu.usbmodem*` (the port in the examples is only an example) and flash with the pinned `uvx` command. Keep the factory backup and export sessions before flashing `littlefs.bin`, which replaces stored sessions.

## D. Serial terminal and physical testing (Verified, Mac)

```sh
uvx --python 3.13 --from pyserial \
  pyserial-miniterm /dev/cu.usbmodem14201 \
  115200 --eol LF --echo
```

- Close with **Ctrl+]**. Unplugging USB while it is open raises a serial disconnection exception; this is expected.
- After flashing, **unplug and reconnect USB**. The first boot after a flash is not eligible for automatic start; each later deliberate USB power-on starts the continuous standalone guidance (6 breaths/min, white until acquisition is reliable, then soft green) with no computer, Wi-Fi or BLE.
- `standalone` shows the policy and last start; `standalone on 6` persistently enables automatic start at 6/min; `standalone default` restores the built-in profile; `power` prints software load counters; `stop` ends the session; `enable` starts the Wi-Fi access point.
- After `enable`, connect to the `BreatheSense-xxxx` network printed in the terminal, open <http://192.168.4.1> and use the printed access code.

Physical acceptance (optical comfort, timing, thermal, electrical) is **not** established by any of the automated checks above; see the runbook.

## E. Quick reference

**1. Software only (no hardware)**

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release && cmake --build build/native -j 4 && ctest --test-dir build/native --output-on-failure
node --test tests/*.test.mjs
tools/build-web.sh --device-only            # dashboard only
# with Emscripten active: tools/build-web.sh && node tests/parity.mjs
```

**2. Compiling your own firmware**

```sh
tools/build-web.sh --device-only
export PATH="$HOME/.platformio/tools/toolchain-riscv32-esp/bin:$PATH"
pio run -t buildfs && cp .pio/build/xiao_esp32c6/littlefs.bin build/c1-littlefs.bin
pio run -j 4 && tools/package-firmware.sh build/c1-littlefs.bin
# then flash build/firmware-bundle as in section C
```

**3. Installing a precompiled artifact (macOS)**

```sh
cd "$HOME/Documents/Breathe Sense/firmware-<commit>" && shasum -a 256 -c SHA256SUMS
ls /dev/cu.usbmodem*
uvx --python 3.13 --with "cryptography==48.0.1" --no-build-package cryptography --from esptool==5.3.0 \
  esptool --chip esp32c6 --port /dev/cu.usbmodem14201 write-flash \
  0x0000 bootloader.bin 0x8000 partitions.bin 0x10000 firmware.bin 0x2a0000 littlefs.bin
uvx --python 3.13 --from pyserial pyserial-miniterm /dev/cu.usbmodem14201 115200 --eol LF --echo
```
