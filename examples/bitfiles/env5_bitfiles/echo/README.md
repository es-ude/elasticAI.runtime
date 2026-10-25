# Echo server for the elastic-node FPGA

A bitfile that tests the [middleware](../../../../src/fpga/middleware) and the
[stub](../../../../src/fpga/stub) on the hardware without a real accelerator.
It implements the FPGA side of both: the MCU can set the LEDs, enable and disable the user logic,
write input bytes, start a "computation" and read the same bytes back.

> [!WARNING]
> Like the other bitfiles built with [openXC7](../../openxc7/README.md), it only works on a board with an XC7S50.

| File                   | Purpose                                              |
| :--------------------- | :--------------------------------------------------- |
| `src/echo_server.v`    | The design                                           |
| `src/constraints.xdc`  | Pins of the enV5 revision 2                          |
| `src/build.sh`         | Builds both stub versions, copies them to `xc7s50`   |
| `src/echo_server_tb.v` | Testbench, acts like the MCU (SPI mode 1, 62 MHz)    |
| `src/simulate.sh`      | Runs the testbench with Icarus Verilog               |

## Build

```bash
devenv shell -- examples/bitfiles/env5_bitfiles/echo/src/build.sh      # stub version 1 and 2
devenv shell -- examples/bitfiles/env5_bitfiles/echo/src/build.sh 2    # only version 2
```

The results are `xc7s50/echo_server_v<N>.bit` and `.bin`. Load the `.bin` to the flash,
for example with the [USB remote-control protocol](../../../usb-protocol/README.md)
or the HTTP test server `python_utils/bitfile_scripts/HW-Test_Webserver.py`.

## Simulate

```bash
nix shell nixpkgs#iverilog -c examples/bitfiles/env5_bitfiles/echo/src/simulate.sh
```

## Address map

The MCU accesses the FPGA with the QXI protocol (SPI mode 1, see `src/hal/qxspi`).
The stub version has to match the stub in your firmware: `include_v1` or `include_v2`
(`MIDDLEWARE_STUB_VERSION` in `src/fpga/stub/CMakeLists.txt`).

| Address  | Register                                      | Access     |
| :------- | :-------------------------------------------- | :--------- |
| `0x0003` | LEDs (4 bit)                                  | read/write |
| `0x0004` | User logic reset, `1` = disabled (default)    | read/write |
| `0x0005` | Multiboot address (3 bytes)                   | ignored    |
| `0x0100` | User logic, the addresses below are relative  |            |

The user logic only reacts while it is enabled (`middlewareUserlogicEnable`).
While it is disabled, writes are ignored and reads return `0`. The echo buffer keeps its content.

| User logic address | Stub version 1 | Stub version 2         |
| :----------------- | :------------- | :--------------------- |
| Model ID           | 2000 (`0x01`)  | 0 (`240823ECHOSERVER`) |
| Computation enable | 100            | 16                     |
| Inputs and results | 0 ... 63       | 18 ... 81              |

Writing `1` to the computation enable register sets the `busy` pin (GPIO 15 of the MCU)
for 10 µs. The result registers return the bytes that were written to the input registers.

## Tests on the hardware

- `test/hardware/TestMiddleware`: LEDs, user logic enable and disable, write and read back.
- `test/hardware/TestStub`: `modelGetId` and `modelPredict` return the ID and the inputs.
  The `modelDeploy` test needs more: it reconfigures the FPGA with the multiboot register,
  which this design ignores. Load a bitfile with multiboot support to the flash
  address 0, and the echo server to the flash address you deploy.

## Limitations

- The multiboot register is not implemented, so the echo server cannot load another bitfile.
- Timing: the SPI part runs in the SCK clock domain.
  nextpnr-xilinx uses one target frequency for all clocks, so `build.sh` uses 62 MHz.
  The read path from the address to MISO is a half cycle path of about 5.3 ns, the half period at 62 MHz is 8 ns.
- Not tested on the hardware yet, only in simulation.
