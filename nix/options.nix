{lib, ...}: {
  options = {
    fpga.enable = lib.mkOption {
      type = lib.types.bool;
      default = true;
      description = "Include the openXC7 FPGA toolchain. CI disables it via the `ci` profile because it takes ~10 min to build.";
    };
    firmware.enable = lib.mkOption {
      type = lib.types.bool;
      default = true;
      description = "Include the compilers and tools to build the firmware. The `lint` profile disables it.";
    };
  };
}
