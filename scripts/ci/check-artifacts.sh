#!/usr/bin/env bash

set -euo pipefail

repo_root="$(git rev-parse --show-toplevel)"
cd "$repo_root"

disallowed=()

while IFS= read -r path; do
  normalized_path="${path#./}"
  lowercase_path="$(printf '%s' "$normalized_path" | tr '[:upper:]' '[:lower:]')"

  case "/$normalized_path" in
    */Debug/*|*/Release/*)
      disallowed+=("$normalized_path")
      continue
      ;;
  esac

  case "$lowercase_path" in
    *.elf|*.hex|*.bin|*.map|*.o|*.obj|*.d|*.su|*.a|*.lib)
      disallowed+=("$normalized_path")
      ;;
  esac
done < <(git ls-files)

if ((${#disallowed[@]} > 0)); then
  printf 'Error: found disallowed build artifacts committed in git:\n' >&2
  printf '  %s\n' "${disallowed[@]}" >&2
  exit 1
fi

echo "Clean - no tracked build artifacts found."
