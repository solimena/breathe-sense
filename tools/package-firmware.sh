#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
app=.pio/build/xiao_esp32c6
mkdir -p build/firmware-bundle
cp "$app"/{bootloader,partitions,firmware}.bin build/firmware-bundle/
cp "${1:-$app/littlefs.bin}" build/firmware-bundle/littlefs.bin
cp docs/C1_HARDWARE.md build/firmware-bundle/
cp LICENSE.md NOTICE LICENSING.md THIRD_PARTY_NOTICES.md build/firmware-bundle/
mkdir -p build/firmware-bundle/licenses
cp -R licenses/third-party build/firmware-bundle/licenses/
git rev-parse HEAD > build/firmware-bundle/BUILD_COMMIT
(
  cd build/firmware-bundle
  sha256sum ./*.bin > SHA256SUMS
)
