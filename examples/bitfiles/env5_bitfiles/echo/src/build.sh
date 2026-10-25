#!/usr/bin/env bash
# Builds the echo server bitfiles for the Spartan-7 XC7S50 of the elastic-node, one for
# each stub version, with the openXC7 toolchain of the devenv shell
# (run `devenv shell` in the repository root).
# Copies the results to ../xc7s50.
#
# Usage: ./build.sh [stub_version ...]    (default: 1 2)
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
bitfiles_dir="$(cd "${script_dir}/../../.." && pwd)"
out_dir="$(cd "${script_dir}/.." && pwd)/xc7s50"
versions=("$@")
[[ ${#versions[@]} -gt 0 ]] || versions=(1 2)

# nextpnr-xilinx applies one target frequency to all clocks. The SPI clock (SCK, 62 MHz) is
# the fastest clock that is actually constrained: the read data path is a half cycle path
# there (about 8 ns). The 100 MHz clock only drives the busy timer and has plenty of slack.
freq_mhz=62

mkdir -p "$out_dir"

for version in "${versions[@]}"; do
  (cd "${bitfiles_dir}" && bash openxc7/build.sh \
    top=echo_server name="echo_server_v${version}" \
    src=env5_bitfiles/echo/src/echo_server.v \
    xdc=env5_bitfiles/echo/src/constraints.xdc \
    param.STUB_VERSION="${version}" freq_mhz="${freq_mhz}" \
    out=openxc7/build)
  cp "${bitfiles_dir}/openxc7/build/echo_server_v${version}".{bit,bin} "$out_dir/"
done

echo "Bitfiles written to ${out_dir}"
