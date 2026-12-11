#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/device-web build/preview
cp web/{style.css,report.mjs,device-view.mjs,robust-view.mjs,ingest-view.mjs,app.mjs} build/device-web/
cp web/device.html build/device-web/index.html
if [[ "${1:-}" == --device-only ]]; then exit; fi
emcmake cmake -S . -B build/wasm -DCMAKE_BUILD_TYPE=Release
cmake --build build/wasm -j 4
cp web/{style.css,report.mjs,device-view.mjs,robust-view.mjs,ingest-view.mjs,app.mjs,lab.mjs,lab-view.mjs,lab-observation.mjs,lab.css,scenarios.mjs} build/preview/
cp web/lab.html build/preview/index.html
cp build/wasm/breathe-lab.{mjs,wasm} build/preview/
cp LICENSE.md NOTICE LICENSING.md THIRD_PARTY_NOTICES.md build/preview/
mkdir -p build/preview/licenses
cp -R licenses/third-party build/preview/licenses/
touch build/preview/.nojekyll
