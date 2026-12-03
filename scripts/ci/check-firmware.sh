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
done < <(find Core/Src -type f -name '*.c' -print | sort)

if ((${#firmware_sources[@]} == 0)); then
  echo "Error: no firmware C sources found in Core/Src." >&2
  exit 1
fi

project_defines=(
  -DDEBUG
  -DUSE_HAL_DRIVER
  -DSTM32F411xE
)

IFS='.' read -r gnuc_major gnuc_minor gnuc_patch _ < <(
  arm-none-eabi-gcc -dumpfullversion -dumpversion
)

if [[ -z "$gnuc_major" || -z "$gnuc_minor" || -z "$gnuc_patch" ]]; then
  echo "Error: unable to determine the Arm GNU Toolchain version." >&2
  exit 1
fi

cppcheck_compiler_defines=(
  "-D__GNUC__=${gnuc_major}"
  "-D__GNUC_MINOR__=${gnuc_minor}"
  "-D__GNUC_PATCHLEVEL__=${gnuc_patch}"
)

project_includes=(
  -ICore/Inc
  -IDrivers/STM32F4xx_HAL_Driver/Inc
  -IDrivers/STM32F4xx_HAL_Driver/Inc/Legacy
  -IDrivers/CMSIS/Device/ST/STM32F4xx/Include
  -IDrivers/CMSIS/Include
)

compiler_flags=(
  -fsyntax-only
  -mcpu=cortex-m4
  -std=gnu11
  "${project_defines[@]}"
  "${project_includes[@]}"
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
  find Core/Src Core/Inc -type f \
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
  --suppress='*:Drivers/**' \
  "${project_defines[@]}" \
  "${cppcheck_compiler_defines[@]}" \
  "${project_includes[@]}" \
  "${analysis_sources[@]}"
