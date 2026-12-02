#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p tests/.build
cc="${CC:-cc}"
cxx="${CXX:-c++}"
# macOS 27 / Apple clang ASan can hang in its runtime before main(). UBSan is
# the portable default. Set SANITIZERS=address,undefined on a supported host.
flags="-g -O1 -Wall -Wextra -fsanitize=${SANITIZERS:-undefined} -fno-omit-frame-pointer"
"$cc" $flags -Wno-deprecated-declarations -DCJSON_NESTING_LIMIT=32 -Ivendor/cjson -c vendor/cjson/cJSON.c -o tests/.build/cJSON.o
"$cxx" $flags -std=c++17 -Iinclude -Ivendor/cjson source/core.cpp tests/core_tests.cpp tests/.build/cJSON.o -o tests/.build/core_tests
tests/.build/core_tests
"$cxx" $flags -std=c++17 -pthread -Iinclude -Ivendor/cjson source/core.cpp source/network.cpp tests/network_driver.cpp tests/.build/cJSON.o -lcurl -o tests/.build/network_driver
python3 tests/https_fixture.py tests/.build/network_driver
"$cxx" $flags -std=c++17 -Iinclude -Ivendor/cjson source/core.cpp source/ui.cpp tests/render_preview.cpp tests/.build/cJSON.o -o tests/.build/render_preview
tests/.build/render_preview
printf 'PASS shared framebuffer renderer produced host previews\n'
