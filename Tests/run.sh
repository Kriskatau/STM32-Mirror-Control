#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build_dir=$(mktemp -d)
trap 'rm -rf "$build_dir"' EXIT HUP INT TERM
if [ "${SANITIZE:-0}" = 1 ]; then
    set -- -fsanitize=address,undefined -fno-omit-frame-pointer
else
    set --
fi
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pedantic "$@" \
    -IApp/Inc -IHardware/Inc App/Src/*.c Tests/test_application.c \
    -o "$build_dir/test_application"
"$build_dir/test_application"
