#!/bin/bash
# Decoder tests on a computer (Linux/macOS; needs g++ and the OpenSSL headers, e.g. libssl-dev)
set -euo pipefail
cd "$(dirname "$0")"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
g++ -std=c++17 -Wall -Wextra -fsanitize=undefined -o "$T/t" test_decode.cpp -lcrypto
"$T/t"
