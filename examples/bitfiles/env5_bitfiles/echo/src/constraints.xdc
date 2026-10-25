# Constraints for the echo server on the elastic-node enV5 revision 2,
# reduced to what nextpnr-xilinx understands (pins and I/O standards).
# The clock frequency is passed to nextpnr with freq_mhz by build.sh.
#
# Source: elasticai.hardware, v5/revision_2/main_board/en_v5_rev2.sch
# - GCLK_100 is the 100 MHz oscillator X3 (H11, MRCC pin).
# - FPGA_LED0..3 are active high LEDs.
# - SPI2FPGA_* connect to GPIO 16..19 of the MCU (see src/hal/qxspi/include/eai/hal/Qxi.h).
# - GPIO2FPGA_2 connects to GPIO 15 of the MCU, which the middleware uses as busy pin.
# - Bank 14 is supplied with 3.0 V, which is inside the LVCMOS33 range.

set_property PACKAGE_PIN H11 [get_ports clk]

set_property PACKAGE_PIN N11 [get_ports spi_sck]
set_property PACKAGE_PIN P12 [get_ports spi_cs]
set_property PACKAGE_PIN P11 [get_ports spi_mosi]
set_property PACKAGE_PIN M12 [get_ports spi_miso]

set_property PACKAGE_PIN L12 [get_ports busy]

set_property PACKAGE_PIN H12 [get_ports {leds[0]}]
set_property PACKAGE_PIN J12 [get_ports {leds[1]}]
set_property PACKAGE_PIN K12 [get_ports {leds[2]}]
set_property PACKAGE_PIN J11 [get_ports {leds[3]}]

set_property IOSTANDARD LVCMOS33 [get_ports clk]
set_property IOSTANDARD LVCMOS33 [get_ports spi_sck]
set_property IOSTANDARD LVCMOS33 [get_ports spi_cs]
set_property IOSTANDARD LVCMOS33 [get_ports spi_mosi]
set_property IOSTANDARD LVCMOS33 [get_ports spi_miso]
set_property IOSTANDARD LVCMOS33 [get_ports busy]
set_property IOSTANDARD LVCMOS33 [get_ports {leds[0]}]
set_property IOSTANDARD LVCMOS33 [get_ports {leds[1]}]
set_property IOSTANDARD LVCMOS33 [get_ports {leds[2]}]
set_property IOSTANDARD LVCMOS33 [get_ports {leds[3]}]
