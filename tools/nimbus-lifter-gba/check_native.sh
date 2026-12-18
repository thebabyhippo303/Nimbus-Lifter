#!/usr/bin/env bash
# Compile actual translated code and compare it to the reference hardware model.
set -euo pipefail
if (( $# < 3 )); then
  echo 'usage: check_native.sh GENERATED.c ROM SAVE [checker arguments]' >&2
  exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
source_root=${NIMBUS_SOURCE_ROOT:-$here/../../..}/runtime/nimbus-agb
generated=$(realpath "$1")
rom=$(realpath "$2")
save=$(realpath "$3")
shift 3
check_dir=$(mktemp -d "${TMPDIR:-/tmp}/nimbus-native-check.XXXXXX")
trap 'rm -rf "$check_dir"' EXIT
"${CC:-clang-20}" -std=gnu11 "${NATIVE_CHECK_OPT:--O1}" -w -DAGB_NRT_STATS \
  "-DAGB_NATIVE_CODE=\"$generated\"" -I "$source_root" \
  -I "$source_root/third_party/skyemu-agb" -I "$source_root/third_party/skyemu" \
  "$here/native_check.c" -o "$check_dir/check" -lm -lpthread
cd "$check_dir"
./check "$rom" "$save" "$@"
