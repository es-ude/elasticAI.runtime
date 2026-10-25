// Testbench for echo_server: acts like the RP2040 (SPI mode 1, 62 MHz) and runs the
// accesses of the middleware and the stub. Run with ./simulate.sh.
`timescale 1ns / 1ps

module echo_server_tb;
    parameter STUB_VERSION = 2;

    reg clk = 0, sck = 0, cs = 1, mosi = 0;
    wire miso, busy;
    wire [3:0] leds;
    integer errors = 0;

    echo_server #(.STUB_VERSION(STUB_VERSION), .BUSY_CYCLES(50)) dut (
        .clk(clk), .spi_sck(sck), .spi_cs(cs), .spi_mosi(mosi),
        .spi_miso(miso), .leds(leds), .busy(busy));

    always #5 clk = ~clk;

    localparam HALF = 8;    // 62.5 MHz

    // one byte: MOSI changes with the rising edge, MISO is sampled at the falling edge
    task xfer(input [7:0] out, output [7:0] in);
        integer i;
        begin
            for (i = 7; i >= 0; i = i - 1) begin
                #HALF sck = 1; mosi = out[i];
                #HALF sck = 0; in[i] = miso;
            end
        end
    endtask

    task write(input [15:0] addr, input [7:0] b0, input [7:0] b1, input integer n);
        reg [7:0] d;
        begin
            #20 cs = 0; #10;
            xfer(8'h80, d); xfer(addr[15:8], d); xfer(addr[7:0], d);
            xfer(b0, d);
            if (n > 1) xfer(b1, d);
            #10 cs = 1;
        end
    endtask

    task read(input [15:0] addr, input integer n, output [7:0] r0, output [7:0] r1);
        reg [7:0] d;
        begin
            #20 cs = 0; #10;
            xfer(8'h40, d); xfer(addr[15:8], d); xfer(addr[7:0], d);
            xfer(8'h00, r0);
            if (n > 1) xfer(8'h00, r1);
            #10 cs = 1;
        end
    endtask

    task check(input [255:0] what, input [7:0] got, input [7:0] want);
        if (got !== want) begin
            errors = errors + 1;
            $display("FAIL %0s: got 0x%02x, want 0x%02x", what, got, want);
        end else
            $display("ok   %0s: 0x%02x", what, got);
    endtask

    localparam [15:0] UL = 16'h0100;
    localparam [15:0] ID = (STUB_VERSION == 1) ? UL + 2000 : UL;
    localparam [15:0] EN = (STUB_VERSION == 1) ? UL + 100 : UL + 16;
    localparam [15:0] IN = (STUB_VERSION == 1) ? UL : UL + 18;
    reg [7:0] a, b;
    integer k;

    initial begin
        #100;
        // middleware: leds
        write(16'h0003, 8'h09, 0, 1);
        check("leds pin", leds, 4'h9);
        read(16'h0003, 1, a, b);
        check("leds read", a, 8'h09);

        // user logic is in reset: reads return 0, writes are ignored
        write(IN, 8'hAA, 0, 1);
        read(IN, 1, a, b);
        check("in reset", a, 8'h00);

        // modelGetId
        write(16'h0004, 8'h00, 0, 1);
        read(ID, 1, a, b);
        check("id[0]", a, (STUB_VERSION == 1) ? 8'h01 : "2");
        if (STUB_VERSION == 2) begin
            read(ID + 14, 2, a, b);
            check("id[14]", a, "E");
            check("id[15]", b, "R");
        end

        // modelPredict: write inputs, compute, read results
        write(IN, 8'h12, 8'h34, 2);
        write(EN, 8'h01, 0, 1);
        if (busy !== 1'b1) begin errors = errors + 1; $display("FAIL busy not high"); end
        k = 0;
        while (busy === 1'b1 && k < 100000) begin #10; k = k + 1; end
        if (k < 40 || k >= 100000) begin errors = errors + 1; $display("FAIL busy time %0d", k); end
        else $display("ok   busy low after %0d clk", k);
        write(EN, 8'h00, 0, 1);
        read(IN, 2, a, b);
        check("echo[0]", a, 8'h12);
        check("echo[1]", b, 8'h34);
        read(IN + 1, 1, a, b);
        check("echo[1] alone", a, 8'h34);

        // run a second computation
        write(EN, 8'h01, 0, 1);
        k = 0;
        while (busy === 1'b1 && k < 100000) begin #10; k = k + 1; end
        write(EN, 8'h00, 0, 1);
        #200;
        if (busy !== 1'b0) begin errors = errors + 1; $display("FAIL busy stuck"); end

        // disable: the buffer is hidden but keeps its content
        write(16'h0004, 8'h01, 0, 1);
        read(IN, 1, a, b);
        check("disabled", a, 8'h00);
        write(16'h0004, 8'h00, 0, 1);
        read(IN, 1, a, b);
        check("kept", a, 8'h12);

        if (errors == 0) $display("ALL TESTS PASSED"); else $display("%0d ERRORS", errors);
        $finish;
    end
endmodule
