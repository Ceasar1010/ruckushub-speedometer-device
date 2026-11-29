#!/usr/bin/env bash
# Compile the speedometer firmware and copy the four files a USB update writes.
#   build-firmware.sh <sketch folder> <output folder>
# Board settings match firmware/README.md (ESP32S3 Dev Module, USB CDC On Boot, 16 MB
# flash, OPI PSRAM, "16M Flash (3MB APP/9.9MB FATFS)", which has two app slots for OTA).
set -euo pipefail
src="$1"; out="$2"
FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB"
CORE_VERSION="${CORE_VERSION:-3.3.12}"
build="$(mktemp -d)"
arduino-cli compile --fqbn "$FQBN" --output-dir "$build" "$src"
name="$(basename "$src").ino"
mkdir -p "$out"
cp "$build/$name.bootloader.bin" "$out/bootloader.bin"
cp "$build/$name.partitions.bin" "$out/partitions.bin"
cp "$HOME/.arduino15/packages/esp32/hardware/esp32/$CORE_VERSION/tools/partitions/boot_app0.bin" "$out/boot_app0.bin"
cp "$build/$name.bin" "$out/firmware.bin"
# One-file image for other flashing tools (writes from 0x0; replaces saved settings).
if [ -f "$build/$name.merged.bin" ]; then cp "$build/$name.merged.bin" "$out/full-install.bin"; fi
size=$(stat -c %s "$out/firmware.bin")
echo "firmware.bin: $size bytes ($((size * 100 / 3145728)) % of the 3 MB app slot)"
(cd "$out" && sha256sum *.bin > SHA256SUMS.txt)
