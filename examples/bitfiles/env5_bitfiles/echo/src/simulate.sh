#!/usr/bin/env bash
# Simulates the echo server with Icarus Verilog for both stub versions.
# Usage: ./simulate.sh    (needs iverilog, e.g. `nix shell nixpkgs#iverilog -c ./simulate.sh`)
set -euo pipefail
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
cd "$(dirname "${BASH_SOURCE[0]}")"
for version in 1 2; do
    echo "== STUB_VERSION=${version}"
    iverilog -g2012 -P "echo_server_tb.STUB_VERSION=${version}" -o "${tmp}/tb_${version}.vvp" \
        echo_server.v echo_server_tb.v
    vvp "${tmp}/tb_${version}.vvp" | tee "${tmp}/tb_${version}.log"
    grep -q "ALL TESTS PASSED" "${tmp}/tb_${version}.log"
done
