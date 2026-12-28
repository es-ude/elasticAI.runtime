# elastic-ai.runtime.enV5

<!--toc:start-->

- [elastic-ai.runtime.enV5](#elastic-airuntimeenv5)
  - [Project Layout](#project-layout)
  - [System Requirements](#system-requirements)
  - [Set Up](#set-up)
    - [Get the Source Code](#get-the-source-code)
    - [Setup devenv](#setup-devenv)
      - [Python Environment](#python-environment)
    - [Compile the Source Code](#compile-the-source-code)
    - [Local Test Execution](#local-test-execution)
    - [Elastic-node executables](#elastic-node-executables)
    - [Flash the elastic-node](#flash-the-elastic-node)
    - [Get output from the elastic-node](#get-output-from-the-elastic-node)
  - [Add a library](#add-a-library)
  - [External Dependencies](#external-dependencies)
  - [Troubleshooting](#troubleshooting)
  - [Glossary](#glossary)
  <!--toc:end-->

[![GitHub Actions Workflow Status](https://img.shields.io/github/actions/workflow/status/es-ude/elastic-ai.runtime.enV5/run_checks.yml)](https://github.com/es-ude/elastic-ai.runtime.enV5/actions/workflows/run_checks.yml)
[![GitHub Release](https://img.shields.io/github/v/release/es-ude/elastic-ai.runtime.enV5)](https://github.com/es-ude/elastic-ai.runtime.enV5/releases/latest)
[![GitHub Stars](https://img.shields.io/github/stars/es-ude/elastic-ai.runtime.enV5?color=232323&label=elastic-ai.runtime.enV5&logo=github&labelColor=232323)](https://github.com/es-ude/elastic-ai.runtime.enV5)
[![Author es-ude](https://img.shields.io/badge/es-ude-b820f9?labelColor=b820f9&logo=githubsponsors&logoColor=fff)](https://github.com/es-ude)

> [!IMPORTANT]
> If you want to create your own project with the enV5 platform refer to
> the [base-project](https://github.com/es-ude/enV5-base-project) as a starting point.

This repository provides the Elastic-AI runtime implementation for the
Elastic Node version 5 (enV5).
A modular hardware platform with FPGA integration.

> [!TIP]
> The [project homepage](https://www.uni-due.de/es/elastic_ai.php)
> provides additional information.

## Project layout

```text
.
├── cmake/             CMake helpers, target and toolchain setup
├── documentation/     Images used in the documentation
├── examples/          Example firmware, host tools and FPGA bitfile builds
├── python_utils/      Python tools (bitfile flashing, USB remote-control protocol)
├── src/               Libraries of the runtime
├── test/              Unit and hardware tests
├── CMakePresets.json  Build presets (host, unit_test, env5_rev2_*)
└── devenv.nix         Development environment
```

| Module                                                | Description                                                   |
| :---------------------------------------------------- | :------------------------------------------------------------ |
| [src/common](src/common)                              | Shared definitions and helper macros                          |
| [src/hal](src/hal/README.md)                          | Hardware abstraction layer (GPIO, I2C, SPI, UART, QXSPI, ...) |
| [src/flash](src/flash/README.md)                      | Driver for the external Flash chip                            |
| [src/filesystem](src/filesystem)                      | Simple file system on top of the Flash                        |
| [`src/fpga`](src/fpga/README.md)                      | FPGA configuration, middleware and stub                       |
| [src/network](src/network/README.md)                  | Wi-Fi, HTTP and MQTT through the ESP32 module                 |
| [src/rtos](src/rtos/README.md)                        | FreeRTOS wrappers for tasks, queues and mutexes               |
| [src/sensor](src/sensor)                              | Sensor drivers: ADXL345B, BMI323, PAC193X, SHT3X              |
| [src/usb_protocol](src/usb_protocol)                  | Command protocol for communication over USB                   |
| [test/unit](test/unit)                                | Unit tests that run on the host                               |
| [test/hardware](test/hardware)                        | Tests that run on the elastic-node                            |
| [`python_utils`](python_utils/usb-protocol/README.md) | Python tools for the elastic-node                             |
| [`examples`](examples/usb-protocol/README.md)         | USB protocol firmware with a host CLI, FPGA bitfile builds    |

## System requirements

- **[devenv](https://devenv.sh/getting-started/)**
  -> Tool for reproducible development environments
- **[GCC](https://gcc.gnu.org/)** (through devenv)
  -> C Compiler
- **[ARM-None-EABI GCC](https://gitlab.arm.com/tooling/gnu-toolchains-for-arm)** (through devenv)
  -> C Cross-Compiler for ARM
- **[CMake](https://cmake.org)** (through devenv)
  -> Build System
- **[Ninja](https://ninja-build.org/)** (through devenv)
  -> Build Tool
- **[Astral-UV](https://docs.astral.sh/uv/)** (through devenv)
  -> Python Runtime/Package Manager

## Set up

> [!IMPORTANT]
> This Guide assumes you are using a devenv compatible operating system.

### Get the source code

At first, you have to download the source code from GitHub:

```bash
# Download the Repository
git clone https://github.com/es-ude/elastic-ai.runtime.enV5.git enV5

# Move inside the repository
cd enV5
```

### Setup devenv

1. At first you have to install devenv,
   by following their instructions in their [Getting-Started-Guide](https://devenv.sh/getting-started/).
2. Install [direnv](https://direnv.net/),
   to automatically load the development environment provided by devenv.
3. Run `direnv allow` inside the repository to load the development environment.

### Python environment

> [!IMPORTANT]
> If you use devenv this step is not required,
> devenv automatically initializes and syncs a virtual Python environment.

> [!NOTE]
> The Python environment is only required if you want to use
> the provided python utilities to interact with the elastic-node.

To minimize the potential corruption of your system we recommend
installing the dependencies inside a [virtual environment](https://python.land/virtual-environments/virtualenv#How_to_create_a_Python_venv).
Create a python environment by running:

```bash
# create a virtual python environment under `.venv/`
uv venv .venv
uv sync --all-groups       # install all python dependencies
```

### Compile the source code

> [!IMPORTANT]
> You have to adjust the network/MQTT broker credentials as mentioned
> in [network README](src/network/README.md)!

Choose a preset from [CMakePresets.json](CMakePresets.json) based on where you want to run the code.
Each preset has its own directory under `build/`.

| Preset              | Pico SDK platform | When to use it                                                            |
| :------------------ | :---------------- | :------------------------------------------------------------------------ |
| `unit_test`         | `host`            | Build the unit tests for your computer. You do not need a board.          |
| `env5_rev2_debug`   | `rp2040`          | Debug firmware on enV5 revision 2 with `PRINT_DEBUG` output enabled.      |
| `env5_rev2_release` | `rp2040`          | Build optimized firmware for enV5 revision 2 with `PRINT_DEBUG` disabled. |

With devenv, run the build task for your preset.
The `-m before` option runs the corresponding configuration task first.

```bash
devenv tasks run -m before build:unit-test
devenv tasks run -m before build:debug-targets
devenv tasks run -m before build:release-targets
```

To configure without building, run `devenv tasks run prepare:unit-test`,
`devenv tasks run prepare:debug-targets` or `devenv tasks run prepare:release-targets`.

> [!WARNING]
> Loading all required external dependencies from the internet can take a while.
> See [external dependencies](#external-dependencies).

Alternatively, configure and build the same preset directly with CMake:

```bash
cmake --preset unit_test
cmake --build --preset unit_test

cmake --preset env5_rev2_debug
cmake --build --preset env5_rev2_debug

cmake --preset env5_rev2_release
cmake --build --preset env5_rev2_release
```

### Local test execution

To configure, build and run the unit tests in one command, use `-m all`.
This includes both `prepare:unit-test` before the build and `check:unit-test` after it.

```bash
devenv tasks run -m all build:unit-test
```

If you already built the `unit_test` preset, run the tests directly:

```bash
ctest --preset unit_test
```

> [!NOTE]
> You can find the unit-test executables under `build/unit_test/test/unit`.

### Elastic-node executables

You can find the hardware test executables for the elastic-node under
`build/env5_rev2_release/test/hardware` and
`build/env5_rev2_debug/test/hardware`.
You can then find the `*.uf2` files to flash the hardware inside their directories,
mirroring the source code structure.

### Flash the elastic-node

Run

```bash
# script provided by devenv
flash_node <path_to_uf2>
```

OR

1. Press and hold `MCU BOOT` on the elastic-node
2. Press `MCU RST` on the elastic-node
3. Release `MCU BOOT`
4. Copy the `*.uf2` File to the RPI-RP2 device
   - Via the USB device through your file manager
   - Via the command line by copying the file to the mounted RPI-RP2 volume,
     e.g. `cp <file>.uf2 /Volumes/RPI-RP2/` (macOS) or `cp <file>.uf2 /media/$USER/RPI-RP2/` (Linux)

### Get output from the elastic-node

To receive output from the elastic-node you have to connect the elastic-node to your local machine.
Connect the USB-C port of the elastic-node with a USB port of your local machine to do this.

After you connect the elastic-node to your computer, read the debug output from
the device with a serial port reader such as screen, minicom, or [putty](https://www.chiark.greenend.org.uk/~sgtatham/putty/latest.html).

> [!IMPORTANT]
> The serial port differs depending on the host machine!
> You can find the device path via `ls /dev/tty*` (Linux)
> or `ls /dev/tty.*` (macOS) from the terminal.

We recommend using minicom as it is the most versatile of the aforementioned tools.
You can receive the output of the device by executing

```bash
minicom -o -w -b 115200 -D /dev/ttyACM0
```

in your shell prompt with the following options:

- `-o`: disable modem initialisation
- `-w`: enable line wrap
- `-b 115200`: set the baud rate to 115200
- `-D /dev/ttyACM0`: define the serial port to read

> [!CAUTION]
> If you cannot receive any output from the elastic-node the problem is possibly caused
> by a bug in the source code.
> If the serial output is not initialized properly (see the [hardware tests](test/hardware)),
> the elastic-node is not able to send the output to your device!

## Add a library

To add a `Counter` library, create `src/counter/Counter.c` and its public header
`src/counter/include/eai/Counter.h`.
In `Counter.c`, include the header with `#include "eai/Counter.h"`.
Add `add_subdirectory(counter)` to [src/CMakeLists.txt](src/CMakeLists.txt).

In `src/counter/CMakeLists.txt`, define the three targets described in the [CMake guide](cmake/README.md):

```cmake
add_library(Counter__hdrs INTERFACE)
target_include_directories(Counter__hdrs INTERFACE include)

add_library(Counter__impl Counter.c)
target_link_libraries(Counter__impl PRIVATE Counter__hdrs Common__hdrs)

add_library(Counter INTERFACE)
target_link_libraries(Counter INTERFACE Counter__impl Counter__hdrs)
```

In this example, `Counter.c` uses `PRINT_DEBUG` from `eai/Common.h`, so it needs `Common__hdrs`.
The `PRIVATE` keyword keeps this dependency local to `Counter__impl`.
Link your executable to `Counter` with `target_link_libraries(MyApp PRIVATE Counter)`
to get both the public headers and the implementation.

To test the library on your computer, create `test/unit/UnitTestCounter.c` and add
`add_elastic_ai_unit_test(LIB_UNDER_TEST Counter)` to [test/unit/CMakeLists.txt](test/unit/CMakeLists.txt).
Then [run the unit tests](#local-test-execution).

If the implementation requires hardware, use `_BUILDING_FOR_HARDWARE` to build it only for the board
and define `Counter__impl` as an empty `INTERFACE` library on the host.
Host tests can then link a [dummy implementation](test/unit/dummies) through `MORE_LIBS`.

## External dependencies

> [!IMPORTANT]
> CMake will automatically download and initialize these dependencies!

This project uses the following external dependencies:

- [es-ude/elastic-ai.runtime.c](https://github.com/es-ude/elastic-ai.runtime.c)
- [raspberrypi/pico-sdk](https://github.com/raspberrypi/pico-sdk)
- [`raspberrypi/FreeRTOS-Kernel`](https://github.com/raspberrypi/FreeRTOS-Kernel)
- [ThrowTheSwitch/CException](https://github.com/ThrowTheSwitch/CException)
- [ThrowTheSwitch/Unity](https://github.com/ThrowTheSwitch/Unity)
- [boschsensortec/BMI323_SensorAPI](https://github.com/boschsensortec/BMI323_SensorAPI)

## Troubleshooting

- To generate a clean CMake Build without deleting and initializing the build directory again run
  `cmake --build --target clean --preset <preset_to_clean>`.
- If the device does not connect to the Wi-Fi or MQTT broker make sure that you set up the correct credentials! (`NetworkConfig.c`)
- [Debugging the FPGA](src/fpga/vivado-debugger.md)

## Glossary

|          Term |        Scope        | Description                                                                                        |
| ------------: | :-----------------: | :------------------------------------------------------------------------------------------------- |
|          enV5 |          –          | Hardware with the MCU, Flash, FPGA, ...                                                            |
|         Flash |          –          | Flash storage on the board                                                                         |
|           HAL |          –          | Hardware Abstraction Layer Libraries to bundle direct hardware dependencies (UART, SPI, GPIO, ...) |
| configuration |  FPGA, Middleware   | bin file used to configure the FPGA                                                                |
|      FreeRTOS |       Network       | Open Source Real Time operating system Used to emulate Threads                                     |
|   ESP32 / ESP |       Network       | Wi-Fi Module from espressif                                                                        |
|   AT Commands | Network, MQTT, HTTP | String based command set to control the ESP32 Wi-Fi module                                         |
|        Broker |    MQTT, Network    | MQTT User implementation used to publish and subscribe to topics                                   |
