#!/usr/bin/env bash

set -euo pipefail

repo_root="$(git rev-parse --show-toplevel)"
cd "$repo_root"

for required_tool in arm-none-eabi-gcc cppcheck; do
  if ! command -v "$required_tool" >/dev/null 2>&1; then
    echo "Error: required tool '$required_tool' is not available." >&2
    exit 1
  fi
done

firmware_sources=()
while IFS= read -r source; do
  firmware_sources+=("$source")
done < <(find Core/Src -maxdepth 1 -type f -name '*.c' -print | sort)

if ((${#firmware_sources[@]} == 0)); then
  echo "Error: no firmware C sources found in Core/Src." >&2
  exit 1
fi

compiler_flags=(
  -fsyntax-only
  -mcpu=cortex-m4
  -std=gnu11
  -DDEBUG
  -DUSE_HAL_DRIVER
  -DSTM32F411xE
  -ICore/Inc
  -IDrivers/STM32F4xx_HAL_Driver/Inc
  -IDrivers/STM32F4xx_HAL_Driver/Inc/Legacy
  -IDrivers/CMSIS/Device/ST/STM32F4xx/Include
  -IDrivers/CMSIS/Include
  -Wall
  --specs=nano.specs
  -mfpu=fpv4-sp-d16
  -mfloat-abi=hard
  -mthumb
)

echo "Checking firmware syntax with Arm GNU Toolchain..."
for source in "${firmware_sources[@]}"; do
  echo "  $source"
  arm-none-eabi-gcc "${compiler_flags[@]}" "$source"
done

analysis_sources=()
while IFS= read -r source; do
  analysis_sources+=("$source")
done < <(
  find Core/Src Core/Inc -maxdepth 1 -type f \
    \( -name '*.c' -o -name '*.h' \) \
    ! -name 'syscalls.c' \
    ! -name 'sysmem.c' \
    ! -name 'system_stm32f4xx.c' \
    -print | sort
)

if ((${#analysis_sources[@]} == 0)); then
  echo "Error: no application sources found for static analysis." >&2
  exit 1
fi

echo "Running cppcheck on application-owned firmware sources..."
cppcheck \
  --enable=warning,performance,portability \
  --error-exitcode=1 \
  --inline-suppr \
  --platform=unix32 \
  --std=c11 \
  --suppress=missingIncludeSystem \
  -DDEBUG \
  -DUSE_HAL_DRIVER \
  -DSTM32F411xE \
  -ICore/Inc \
  -IDrivers/STM32F4xx_HAL_Driver/Inc \
  -IDrivers/STM32F4xx_HAL_Driver/Inc/Legacy \
  -IDrivers/CMSIS/Device/ST/STM32F4xx/Include \
  -IDrivers/CMSIS/Include \
  "${analysis_sources[@]}"
