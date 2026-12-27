#!/bin/sh
# Build the development tool from any working directory.
set -eu
cd "$(dirname "$0")/../.."
mkdir -p build/host
"${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -pthread tools/mkregion/main.cpp -o build/host/mkregion
