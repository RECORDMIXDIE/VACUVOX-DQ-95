#!/usr/bin/env bash
set -euo pipefail

echo "=== Building Vacuvox DQ-95 (Universal macOS arm64 + x86_64 VST3 & AU) ==="

cmake -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET="11.0"

cmake --build build --config Release --target VacuvoxDQ95_VST3 VacuvoxDQ95_AU dq95_dsp_verify -j"$(sysctl -n hw.ncpu)"

echo "=== Running DSP Verification Suite ==="
./build/dq95_dsp_verify

VST3_PATH="build/VacuvoxDQ95_artefacts/Release/VST3/Vacuvox DQ-95.vst3"
AU_PATH="build/VacuvoxDQ95_artefacts/Release/AU/Vacuvox DQ-95.component"

codesign --force --deep --sign - "$VST3_PATH"
codesign --force --deep --sign - "$AU_PATH"

echo "=== Packaging Vacuvox-DQ95-Universal-macOS.pkg ==="
rm -rf pkg_root pkg_out
mkdir -p pkg_root/vst3 pkg_root/au pkg_out
cp -R "$VST3_PATH" pkg_root/vst3/
cp -R "$AU_PATH" pkg_root/au/

pkgbuild --root pkg_root/vst3 \
  --identifier com.vacuvoxemulation.dq95.vst3 \
  --version 1.0.0 \
  --install-location "/Library/Audio/Plug-Ins/VST3" \
  pkg_out/VacuvoxDQ95_VST3.pkg

pkgbuild --root pkg_root/au \
  --identifier com.vacuvoxemulation.dq95.au \
  --version 1.0.0 \
  --install-location "/Library/Audio/Plug-Ins/Components" \
  pkg_out/VacuvoxDQ95_AU.pkg

productbuild \
  --package pkg_out/VacuvoxDQ95_VST3.pkg \
  --package pkg_out/VacuvoxDQ95_AU.pkg \
  "Vacuvox-DQ95-Universal-macOS.pkg"

echo "Done! Double-click Vacuvox-DQ95-Universal-macOS.pkg to install VST3 & AU."
