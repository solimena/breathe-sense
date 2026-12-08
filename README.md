# BreatheSense

Experimental contactless respiratory biofeedback platform for voluntary adult rest sessions. One Seeed MR60BHA2 kit with XIAO ESP32-C6, its integrated RGB LED and ambient light sensor, optional generic BLE Heart Rate Service, and a local web interface.

Research prototype. Use the technical gates before autonomous use. Physical adaptation is disabled. The repository contains synthetic tests and no participant data. The project license decision is pending.

## Virtual Lab

Install CMake, Node.js and the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) at version **4.0.23**. Activate the SDK in your shell.

```sh
tools/build-web.sh
python -m http.server 3000 --bind 127.0.0.1 --directory build/preview
```

Open `http://127.0.0.1:3000/`. The Lab uses the same C++17 sensing and controller implementation as native tests and the embedded build. Try 1×, 10× or single step, or load S01–S18 from Replay. Record explicitly to obtain a session report, or export an input trace to replay it. The preview accepts synthetic data. Static hosts can serve the contents of `build/preview/` at any base path, with `.wasm` served as `application/wasm`. For GitHub Pages, select GitHub Actions as the Pages source and deploy this generated directory with the Pages artifact actions after owner approval of the repository deployment.

## Firmware and verification

```sh
python -m pip install cmake==3.31.6 platformio==6.1.19
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native -j 4
ctest --test-dir build/native --output-on-failure
tools/build-web.sh
node tests/parity.mjs
node tests/report.mjs
export PATH="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/tools/toolchain-riscv32-esp/bin:$PATH"
pio run -t buildfs
cp .pio/build/xiao_esp32c6/littlefs.bin build/c1-littlefs.bin
pio run -j 4
tools/package-firmware.sh build/c1-littlefs.bin
```

The local dashboard bundle can be built with `tools/build-web.sh --device-only` without Emscripten. The CI workflow publishes checksummed firmware and a synthetic-only static site bundle. Follow the [hardware runbook](docs/C1_HARDWARE.md) for factory backup, flashing, restore and field validation. See the [C1 acceptance matrix](docs/C1_EVIDENCE.md) for results and remaining gaps, and the [Engineering Bible v2.0](docs/ENGINEERING_BIBLE.md) for normative requirements.
