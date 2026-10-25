// Echo server for the elastic-node enV5 FPGA.
//
// Implements the FPGA side of the middleware (src/fpga/middleware) and of the stub
// (src/fpga/stub), so both can be tested on the hardware without a real accelerator.
//
// The MCU talks to the FPGA over SPI (mode 1: CPOL=0, CPHA=1, MSB first, CS active low):
//     byte 0       command: 0x40 = read, 0x80 = write
//     byte 1, 2    16 bit address, high byte first
//     byte 3...    data, the address increments after every byte
// SCK can run at 62 MHz, which is too fast to oversample with the 100 MHz clock.
// The SPI part therefore runs in the SCK domain: the MCU samples MISO on the falling
// edge, so MISO changes on the rising edge. MOSI is sampled on the falling edge.
//
// Middleware registers (middleware.c):
//     0x0003  LEDs, 4 bit, read/write
//     0x0004  user logic reset, 1 = held in reset (default), 0 = enabled, read/write
//     0x0005  multiboot address, 3 bytes, write only: accepted but ignored
// User logic registers start at address 0x0100 and only react while the user logic is
// enabled (while it is in reset, writes are ignored and reads return 0).
//
// The user logic is the echo server: the input bytes are stored and can be read back.
// Writing 1 to the computation enable register raises `busy` for BUSY_CYCLES clock
// cycles, then busy goes low until the enable register is written with 0 again.
//
// STUB_VERSION selects the address map of the stub:
//                      version 1 (stub include_v1)   version 2 (stub include_v2)
//     model id         2000, 1 byte (0x01)           0, 16 bytes "240823ECHOSERVER"
//     computation en.  100                           16
//     inputs/results   0 ...                         18 ...
module echo_server #(
    parameter STUB_VERSION = 2,
    parameter BUSY_CYCLES = 1000,   // 10 us at 100 MHz
    parameter ECHO_BYTES = 64       // size of the echo buffer
) (
    input  wire       clk,          // 100 MHz
    input  wire       spi_sck,
    input  wire       spi_cs,       // active low
    input  wire       spi_mosi,
    output wire       spi_miso,
    output wire [3:0] leds,
    output wire       busy          // FPGA_BUSY_PIN (GPIO 15 of the MCU)
);

    localparam [15:0] ADDR_LEDS = 16'd3;
    localparam [15:0] ADDR_USER_LOGIC_RESET = 16'd4;
    localparam [15:0] USER_LOGIC_OFFSET = 16'h0100;

    localparam [15:0] ADDR_ID = (STUB_VERSION == 1) ? 16'd2000 : 16'd0;
    localparam [15:0] ID_BYTES = (STUB_VERSION == 1) ? 16'd1 : 16'd16;
    localparam [15:0] ADDR_ENABLE = (STUB_VERSION == 1) ? 16'd100 : 16'd16;
    localparam [15:0] ADDR_INPUTS = (STUB_VERSION == 1) ? 16'd0 : 16'd18;

    // Model ID of version 2, the same as the echo skeleton in
    // test/hardware/AutomatedHWTests/TestFPGACommunication.c
    localparam [127:0] ID_V2 = "240823ECHOSERVER";

    // ---------------------------------------------------------------- SPI receive
    // Everything in this block changes on the falling edge of SCK, like the sampling.
    reg [2:0] bit_count = 0;
    reg [1:0] byte_count = 0;       // 0 command, 1 address high, 2 address low, 3 data
    reg [6:0] shift_in = 0;
    reg [7:0] command = 0;
    reg [15:0] address = 0;

    wire [7:0] rx_byte = {shift_in, spi_mosi};
    wire byte_done = (bit_count == 3'd7);
    wire write_byte = byte_done && (byte_count == 2'd3) && (command == 8'h80);

    // Counters are reset while CS is high, so every transfer starts at bit 0.
    always @(negedge spi_sck or posedge spi_cs) begin
        if (spi_cs) begin
            bit_count <= 0;
            byte_count <= 0;
        end else begin
            shift_in <= {shift_in[5:0], spi_mosi};
            bit_count <= bit_count + 3'd1;
            if (byte_done && byte_count != 2'd3)
                byte_count <= byte_count + 2'd1;
        end
    end

    always @(negedge spi_sck) begin
        if (!spi_cs && byte_done) begin
            case (byte_count)
                2'd0: command <= rx_byte;
                2'd1: address[15:8] <= rx_byte;
                2'd2: address[7:0] <= rx_byte;
                default: address <= address + 16'd1;
            endcase
        end
    end

    // ------------------------------------------------------------------ registers
    reg [3:0] leds_reg = 4'd0;
    reg user_logic_reset = 1'b1;
    reg compute_enable = 1'b0;
    reg [7:0] echo_buffer [0:ECHO_BYTES-1];

    wire [15:0] user_address = address - USER_LOGIC_OFFSET;
    wire user_logic_selected = (address >= USER_LOGIC_OFFSET) && !user_logic_reset;
    wire in_inputs = (user_address >= ADDR_INPUTS) && (user_address < ADDR_INPUTS + ECHO_BYTES);
    wire in_id = (user_address >= ADDR_ID) && (user_address < ADDR_ID + ID_BYTES);

    always @(negedge spi_sck) begin
        if (!spi_cs && write_byte) begin
            if (address == ADDR_LEDS) begin
                leds_reg <= rx_byte[3:0];
            end else if (address == ADDR_USER_LOGIC_RESET) begin
                user_logic_reset <= rx_byte[0];
                if (rx_byte[0])
                    compute_enable <= 1'b0;
            end else if (user_logic_selected) begin
                if (user_address == ADDR_ENABLE)
                    compute_enable <= rx_byte[0];
                else if (in_inputs)
                    echo_buffer[user_address - ADDR_INPUTS] <= rx_byte;
            end
        end
    end

    reg [7:0] read_data;
    always @* begin
        read_data = 8'h00;
        if (address == ADDR_LEDS)
            read_data = {4'b0000, leds_reg};
        else if (address == ADDR_USER_LOGIC_RESET)
            read_data = {7'b0000000, user_logic_reset};
        else if (user_logic_selected) begin
            if (in_id)
                read_data = (STUB_VERSION == 1) ? 8'h01 : ID_V2[(15 - (user_address - ADDR_ID)) * 8 +: 8];
            else if (in_inputs)
                read_data = echo_buffer[user_address - ADDR_INPUTS];
            else if (user_address == ADDR_ENABLE)
                read_data = {7'b0000000, compute_enable};
        end
    end

    // ----------------------------------------------------------------- SPI transmit
    // The address is complete after the 24th falling edge, the first data bit is put on
    // MISO with the following rising edge. The bit index is counted in this domain.
    reg [2:0] tx_bit = 0;
    reg [7:0] tx_byte = 0;
    reg miso_reg = 0;

    always @(posedge spi_sck or posedge spi_cs) begin
        if (spi_cs) begin
            tx_bit <= 0;
            miso_reg <= 1'b0;
        end else begin
            tx_bit <= tx_bit + 3'd1;
            if (tx_bit == 3'd0) begin
                tx_byte <= read_data;
                miso_reg <= read_data[7];
            end else begin
                miso_reg <= tx_byte[3'd7 - tx_bit];
            end
        end
    end

    assign spi_miso = miso_reg;
    assign leds = leds_reg;

    // ------------------------------------------------------------------------ busy
    // busy rises together with the enable register (SCK domain), so the MCU sees it
    // immediately. `done` is the "computation" in the clock domain.
    reg [1:0] enable_sync = 2'b00;
    reg [31:0] busy_count = 0;
    reg done = 1'b0;

    always @(posedge clk) begin
        enable_sync <= {enable_sync[0], compute_enable};
        if (!enable_sync[1]) begin
            busy_count <= 0;
            done <= 1'b0;
        end else if (!done) begin
            busy_count <= busy_count + 32'd1;
            if (busy_count >= BUSY_CYCLES)
                done <= 1'b1;
        end
    end

    assign busy = compute_enable && !done;

endmodule
