# macOS quick start: install and test a precompiled firmware

This is the procedure used by the Product Owner on a Mac to install a firmware built by GitHub Actions. It needs no compiler, CMake, PlatformIO or Emscripten. Paths and the USB port below are **examples**: use the ones on your machine. Research prototype only; see the [hardware runbook](../C1_HARDWARE.md) for safety and validation status.

## One-time setup

1. Install [uv](https://docs.astral.sh/uv/) (for example `brew install uv`, or the installer from the uv documentation).
2. Install Python 3.13 under uv: `uv python install 3.13`.

Do **not** install tools with the system `pip`: current macOS Python is marked "externally managed" and refuses global installs (`externally-managed-environment`). `uvx` runs each tool in its own isolated environment instead.

Keep the `cryptography==48.0.1` pin and `--no-build-package cryptography` in the flash command below. An unpinned `cryptography` made the Product Owner's Mac try to compile it from source, which needs a Rust toolchain and failed. The pin selects a prebuilt wheel; `--no-build-package` makes uv fail early instead of compiling.

## 1. Download the firmware

On the successful GitHub Actions run of the desired commit, download the artifact `breathesense-xiao-esp32c6` (a ZIP) and extract it into its own directory, for example `$HOME/Documents/Breathe Sense/firmware-<commit>`. It contains `bootloader.bin`, `partitions.bin`, `firmware.bin`, `littlefs.bin`, `SHA256SUMS` and `BUILD_COMMIT`. The four `.bin` files are one set: flash all of them.

## 2. Verify the checksums

```sh
cd "$HOME/Documents/Breathe Sense/firmware-<commit>"
shasum -a 256 -c SHA256SUMS
```

Every line must say `OK`.

## 3. Find the USB port

Connect the kit with a data-capable USB-C cable.

```sh
ls /dev/cu.usbmodem*
```

The name (`/dev/cu.usbmodem14201` below) is an example and differs between Macs and ports.

## 4. Flash

> **Before the first install:** keep a verified backup of the factory flash ([runbook](../C1_HARDWARE.md#back-up-the-original-flash)). Flashing `littlefs.bin` also replaces sessions stored on the device, so export any session you want to keep first.

```sh
uvx --python 3.13 \
  --with "cryptography==48.0.1" \
  --no-build-package cryptography \
  --from esptool==5.3.0 \
  esptool --chip esp32c6 \
  --port /dev/cu.usbmodem14201 \
  write-flash \
  0x0000 bootloader.bin \
  0x8000 partitions.bin \
  0x10000 firmware.bin \
  0x2a0000 littlefs.bin
```

If the kit does not enter download mode, hold BOOT while connecting USB and run the command again.

**Then unplug USB and plug it in again.** The first boot after flashing is not eligible for automatic start; every later deliberate USB power-on starts the standalone guidance by itself. The standalone mode needs no computer, serial terminal or Wi-Fi.

## 5. Serial terminal (optional)

```sh
uvx --python 3.13 --from pyserial \
  pyserial-miniterm /dev/cu.usbmodem14201 \
  115200 --eol LF --echo
```

Close it with **Ctrl+]**. If you unplug USB while it is open, a serial disconnection exception is normal: close the terminal and reopen it after reconnecting.

| Command | Effect |
|---|---|
| `standalone` | Show the standalone policy, reset class and last start outcome |
| `standalone on 6` | Persistently enable automatic start at 6 breaths/min (pace 6–30) |
| `standalone default` | Remove the stored policy; the built-in profile applies |
| `power` | Print software load and timing counters (not an electrical measurement) |
| `memory` | Stack high-water marks and heap diagnostics |
| `robust off` / `robust on` | Diagnostic bypass / enable of observational scalar conditioning (not persistent) |
| `stop` | Stop the running session |
| `enable` | Start the private Wi-Fi access point for the dashboard (see below) |

## 6. Dashboard (optional)

Type `enable` and press Enter. The terminal prints the network name (`BreatheSense-xxxx`), its WPA passphrase and a local access code. Connect to that Wi-Fi network, open <http://192.168.4.1> and enter the access code. The dashboard and Wi-Fi are optional; ordinary standalone use needs neither.
