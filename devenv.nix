{
  pkgs,
  lib,
  config,
  inputs,
  ...
}: let
  unstablePkgs = import inputs.nixpkgs-unstable {system = pkgs.stdenv.system;};

  # openXC7 toolchain (yosys + nextpnr-xilinx + Project X-Ray) for the Spartan-7
  system = pkgs.stdenv.hostPlatform.system;
  oxc = inputs.openxc7.packages.${system};
  oxpkgs = inputs.openxc7.inputs.nixpkgs.legacyPackages.${system};
  # nextpnr-xilinx needs OpenMP from LLVM on macOS
  nextpnr = oxc.nextpnr.overrideAttrs (old: {
    buildInputs =
      (old.buildInputs or [])
      ++ oxpkgs.lib.optionals oxpkgs.stdenv.hostPlatform.isDarwin [oxpkgs.llvmPackages.openmp];
  });
  chipdb = oxc.nextpnr-xilinx-chipdb.spartan7.override {inherit nextpnr;};
  # Python modules that fasm2frames and the .bit to .bin conversion need
  openxc7Python = pkgs.python312.withPackages (ps:
    with ps; [
      textx
      pyyaml
      simplejson
      intervaltree
      arpeggio
      setuptools
      future
      sortedcontainers
      cython
      packaging
      more-itertools
      jaraco-functools
    ]);
  fasm2frames = pkgs.writeShellScriptBin "openxc7-fasm2frames" ''
    export PYTHONPATH="${oxc.prjxray}/usr/share/python3:${oxc.fasm}/lib/python3.12/site-packages"
    exec ${openxc7Python}/bin/python3 ${oxc.prjxray}/bin/fasm2frames "$@"
  '';
in {
  imports = [./nix/options.nix];

  # `devenv --profile ci ...` skips the FPGA toolchain,
  # `devenv --profile lint ...` additionally skips the firmware toolchain
  profiles.ci.module = {
    fpga.enable = false;
    # compiler cache, persisted between CI runs
    env = {
      CMAKE_C_COMPILER_LAUNCHER = "ccache";
      CMAKE_CXX_COMPILER_LAUNCHER = "ccache";
      CMAKE_ASM_COMPILER_LAUNCHER = "ccache";
    };
  };
  profiles.lint.module = {
    fpga.enable = false;
    firmware.enable = false;
  };

  packages = let
    u = unstablePkgs;
  in
    [
      pkgs.git
      pkgs.findutils
      pkgs.cocogitto
      pkgs.clang-tools
      pkgs.vale
      pkgs.lychee
      pkgs.markdownlint-cli
    ]
    ++ lib.optionals config.firmware.enable [
      pkgs.ccache
      pkgs.gcc
      pkgs.cmake
      pkgs.ninja
      pkgs.graphviz
      u.gcc-arm-embedded-13
      u.picotool
      pkgs.minicom
      pkgs.mosquitto
    ]
    # open source FPGA toolchain, see examples/bitfiles/openxc7/README.md
    ++ lib.optionals config.fpga.enable [
      pkgs.yosys
      pkgs.openfpgaloader
      nextpnr
      oxc.prjxray
      fasm2frames
    ];

  env = lib.mkIf config.fpga.enable {
    NEXTPNR_XILINX_DIR = "${nextpnr}";
    PRJXRAY_DB_DIR = "${nextpnr}/share/nextpnr/external/prjxray-db";
    CHIPDB_DIR = "${chipdb}";
    OPENXC7_PYTHON = "${openxc7Python}/bin/python3";
  };

  languages.c.enable = config.firmware.enable;
  languages.python = {
    enable = config.firmware.enable;
    package = pkgs.python312;
    venv.enable = true;
    venv.quiet = true;
    uv = {
      enable = true;
      package = unstablePkgs.uv;
      sync.enable = true;
      sync.allExtras = true;
    };
  };

  processes.mosquitto_broker = {
    exec = "mosquitto -p 1883";
  };

  scripts = {
    publish = {
      exec = ''mosquitto_pub -t "$1" -m "$2"'';
      package = pkgs.bash;
      description = "publish message";
    };
    publish_retain = {
      exec = ''mosquitto_pub -t "$1" -m "$2" -r'';
      package = pkgs.bash;
      description = "publish retained message";
    };
    subscribe = {
      exec = ''mosquitto_sub -t "$1"'';
      package = pkgs.bash;
      description = "subscribe to topic";
    };
    start_mqtt_broker = {
      exec = "devenv processes up";
      package = pkgs.bash;
      description = "start mosquitto broker";
    };
    stop_mqtt_broker = {
      exec = "devenv processes down";
      package = pkgs.bash;
      description = "stop mosquitto broker";
    };
    setup_cmake = {
      exec = ''
        set -e
        cmake --preset unit_test
        cmake --preset env5_rev2_debug
        cmake --preset env5_rev2_release
      '';
      package = pkgs.bash;
      description = "setup cmake";
    };
    clean_cmake = {
      exec = ''
        set -e
        cmake --build --target clean --preset unit_test
        cmake --build --target clean --preset env5_rev2_debug
        cmake --build --target clean --preset env5_rev2_release
      '';
      package = pkgs.bash;
      description = "clean cmake";
    };
    build_unit_tests = {
      exec = ''
        if [ -n "$1" ]; then
          cmake --build --preset unit_test --target "$1"
        else
          cmake --build --preset unit_test
        fi
      '';
      package = pkgs.bash;
      description = "build unit-tests";
    };
    build_pico_release = {
      exec = ''
        if [ -n "$1" ]; then
          cmake --build --preset env5_rev2_release --target "$1"
        else
          cmake --build --preset env5_rev2_release
        fi
      '';
      package = pkgs.bash;
      description = "build pico target of type RELEASE";
    };
    build_pico_debug = {
      exec = ''
        if [ -n "$1" ]; then
          cmake --build --preset env5_rev2_debug --target "$1"
        else
          cmake --build --preset env5_rev2_debug
        fi
      '';
      package = pkgs.bash;
      description = "build pico target of type DEBUG";
    };
    flash_node = {
      exec = ''
        VERBOSE=0
        FILE=""
        for arg in "$@"; do
          if [ "$arg" = "-v" ]; then
            VERBOSE=1
          else
            FILE="$arg"
          fi
        done
        set -- "$FILE"

        if [ -e "$1" ]; then
          if [ -r "$1" ]; then
            if [[ "$1" == *.uf2 ]]; then
              if [ "$VERBOSE" = 1 ]; then
                ( exec picotool load -v -x -f "$1" >&1 )
              else
                ( exec picotool load -v -x -f "$1" >/dev/null 2>&1 )
              fi
            else
              echo "Not a valid file type (UF2)!"
              exit 1
            fi
          else
            echo "Can't read file!"
            exit 1
          fi
        else
          echo "You must provide an existing file to load!"
          exit 1
        fi
      '';
      package = pkgs.bash;
      description = "flash given UF2 file to pico (pass -v to show picotool output)";
    };
    format_files = {
      exec = ''
        INCLUDE_REGEX="^.*\.((((c|C)(c|pp|xx|\+\+)?$)|((h|H)h?(pp|xx|\+\+)?$))|(ino|pde|proto|cu))$"
        # xargs exits non-zero if any clang-format call fails
        find ./src ./test -name .git -prune -o -regextype posix-egrep -regex "$INCLUDE_REGEX" -print0 \
          | xargs -0 clang-format -i -Werror --style=file --fallback-style="llvm"
      '';
      package = pkgs.bash;
      description = "apply clang-format to src,test directory";
    };
    run_test = {
      exec = ''
        # usage: run_test <test> [-v] [-p <serial port>]
        # port priority: -p flag > $SERIAL_PORT > auto-detect (linux: ttyACM*, macos: cu.usbmodem*)
        TEST=""
        DEBUG=""
        PORT="$SERIAL_PORT"
        while [ $# -gt 0 ]; do
          case "$1" in
            -p|--port) PORT="$2"; shift 2 ;;
            -v|--verbose) DEBUG=1; shift ;;
            *)
              if [ -z "$TEST" ]; then TEST="$1"; else DEBUG=1; fi
              shift ;;
          esac
        done

        if [ -z "$TEST" ]; then
          echo "usage: run_test <test> [-v] [-p <serial port>]"
          exit 1
        fi

        detect_port() {
          if [ "$(uname -s)" = "Darwin" ]; then
            ls /dev/cu.usbmodem* 2>/dev/null | head -n 1
          else
            ls /dev/ttyACM* 2>/dev/null | head -n 1
          fi
        }

        TIMEOUT="''${TEST_TIMEOUT:-60}"

        FLASH_ARGS=()
        if [ -n "$DEBUG" ]; then FLASH_ARGS=(-v); fi
        if ! flash_node "''${FLASH_ARGS[@]}" "build/env5_rev2_release/test/hardware/AutomatedHWTests/$TEST.uf2"; then
          echo "Flashing failed (run 'flash_node -v <file>' for picotool output)"
          echo "ERROR" > /tmp/test_result_$TEST
          exit 1
        fi
        echo "Running Test: $TEST"

        # the device re-enumerates after flashing: give the old port time to vanish,
        # then poll (up to 10s) and open the new port as soon as it appears
        WANT_PORT="$PORT"
        sleep 1
        for i in $(seq 1 20); do
          if [ -z "$WANT_PORT" ]; then
            PORT=$(detect_port)
          fi
          if [ -n "$PORT" ] && [ -e "$PORT" ]; then
            break
          fi
          sleep 0.5
        done
        if [ -z "$PORT" ] || [ ! -e "$PORT" ]; then
          echo "Serial port not found (use -p <port> or set SERIAL_PORT)"
          echo "ERROR" > /tmp/test_result_$TEST
          exit 1
        fi

        # best-effort raw mode (BSD stty on macos uses -f, GNU stty uses -F)
        if [ "$(uname -s)" = "Darwin" ]; then
          stty -f "$PORT" 115200 raw -echo 2>/dev/null || true
        else
          stty -F "$PORT" 115200 raw -echo 2>/dev/null || true
        fi

        # tests end with rom_reset_usb_boot: wait until the serial port is gone and
        # the board shows up in BOOTSEL (max 10s each), so the next flash starts clean
        settle_board() {
          exec 3<&-
          for i in $(seq 1 40); do
            if [ ! -e "$PORT" ]; then break; fi
            sleep 0.25
          done
          for i in $(seq 1 40); do
            if picotool info >/dev/null 2>&1; then return 0; fi
            sleep 0.25
          done
          echo "Board did not reach BOOTSEL after test"
        }

        exec 3< "$PORT"
        START=$SECONDS
        while [ $((SECONDS - START)) -lt "$TIMEOUT" ]; do
          rc=0
          read -r -t 1 line <&3 || rc=$?
          if [ "$rc" -eq 1 ]; then
            echo "Serial port closed"
            echo "ERROR" > /tmp/test_result_$TEST
            settle_board
            exit 1
          elif [ "$rc" -gt 1 ]; then
            continue # read timed out, check the deadline and retry
          fi
          line=''${line%$'\r'}
          if [[ -n "$DEBUG" ]]; then
            echo "$line"
          fi
          if [[ "$line" == "OK" ]]; then
            echo "OK" > /tmp/test_result_$TEST
            echo -e "  \e[32mOK\e[0m"
            settle_board
            exit 0
          elif [[ "$line" == "FAIL" ]]; then
            echo "FAIL" > /tmp/test_result_$TEST
            echo -e "  \e[31mFAIL\e[0m"
            settle_board
            exit 0
          fi
        done
        echo "Timeout after $TIMEOUT s"
        echo "TIMEOUT" > /tmp/test_result_$TEST
        exit 1
      '';
      package = pkgs.bash;
      description = "run one test: run_test <test> [-v] [-p port] (port also via SERIAL_PORT)";
    };
    run_tests = {
      exec = ''
        # usage: run_tests [-p <serial port>]  (or set SERIAL_PORT)
        PORT_ARGS=()
        if [ "$1" = "-p" ] || [ "$1" = "--port" ]; then
          PORT_ARGS=(-p "$2")
        elif [ -n "$SERIAL_PORT" ]; then
          PORT_ARGS=(-p "$SERIAL_PORT")
        fi

        TESTS="TestFreeRTOSTask TestFreeRTOSQueue TestFreeRTOSTaskDualCore TestFilesystem TestFlash TestFPGACommunication TestAdxl345b TestBmi323 TestPac193x"
        test_results=""

        for test in $TESTS; do
          echo "Running test" $test
          rm -f "/tmp/test_result_$test"
          output=$(run_test "$test" "''${PORT_ARGS[@]}" 2>&1)
          reason=$(echo "$output" | tail -n 1)
          result_file="/tmp/test_result_$test"
          if [[ -f "$result_file" ]]; then
            result=$(cat "$result_file")

            if [[ "$result" == "OK" ]]; then
              test_results+="  \e[32mOK\e[0m    | $test"$'\n'
            elif [[ "$result" == "FAIL" ]]; then
              test_results+="  \e[31mFAIL\e[0m  | $test"$'\n'
            else
              test_results+="$result | $test ($reason)"$'\n'
            fi

            rm "$result_file"
          else
            test_results+="  ERROR | $test ($reason)"$'\n'
          fi
        done

        echo "----------------"
        echo -e "Result:\n$test_results"
      '';
      package = pkgs.bash;
      description = "run all hardware tests and print their result";
    };
    format_docs = {
      exec = ''
        git ls-files -z '*.md' | xargs -0 ${pkgs.markdownlint-cli}/bin/markdownlint --fix
      '';
      package = pkgs.bash;
      description = "apply markdownlint to all markdown files";
    };
  };

  tasks = let
    configure = preset: "cmake --preset ${preset}";
  in {
    # one configure/build chain per preset so CI can run them as independent jobs
    "prepare:unit-test" = {
      exec = configure "unit_test";
      before = ["build:unit-test"];
    };
    "prepare:debug-targets" = {
      exec = configure "env5_rev2_debug";
      before = ["build:debug-targets"];
    };
    "prepare:release-targets" = {
      exec = configure "env5_rev2_release";
      before = ["build:release-targets"];
    };
    "build:unit-test" = {
      exec = "build_unit_tests";
      before = ["check:unit-test"];
    };
    "build:debug-targets" = {
      exec = "build_pico_debug";
      before = ["check:build-pico-debug"];
    };
    "build:release-targets" = {
      exec = "build_pico_release";
      before = ["check:build-pico-release"];
    };
    "check:unit-test" = {
      exec = "ctest --preset unit_test";
    };
    "check:build-pico-debug" = {
      exec = "true";
    };
    "check:build-pico-release" = {
      exec = "true";
    };
    "check:commit-lint" = {
      exec = ''
        ${pkgs.cocogitto}/bin/cog check --from-latest-tag --ignore-merge-commits
      '';
    };
    "check:code-lint" = {
      exec = ''
        INCLUDE_REGEX="^.*\.((((c|C)(c|pp|xx|\+\+)?$)|((h|H)h?(pp|xx|\+\+)?$))|(ino|pde|proto|cu))$"
        # xargs exits non-zero if any clang-format call fails
        find ./src ./test -name .git -prune -o -regextype posix-egrep -regex "$INCLUDE_REGEX" -print0 \
          | xargs -0 clang-format --dry-run -Werror --style=file --fallback-style="llvm"
      '';
    };
    "check:doc-links" = {
      exec = ''
        ${pkgs.lychee}/bin/lychee --config lychee.toml '**/*.md'
      '';
      before = ["check:doc-lint"];
    };
    "check:doc-lint" = {
      exec = ''
        git ls-files -z '*.md' | xargs -0 ${pkgs.markdownlint-cli}/bin/markdownlint
      '';
      before = ["check:doc-style"];
    };
    "check:doc-style" = {
      exec = ''
        # the styles are git-ignored, download them on first use
        [ -d .vale/RedHat ] || ${pkgs.vale}/bin/vale sync
        git ls-files -z '*.md' | xargs -0 ${pkgs.vale}/bin/vale
      '';
    };
    "fix:doc-lint" = {
      exec = ''
        format_docs
      '';
    };
  };

  enterShell = ''
    echo
    echo "Welcome back"
    echo
  '';
}
