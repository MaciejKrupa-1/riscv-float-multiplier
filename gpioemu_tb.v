`timescale 1ns/1ps
module gpioemu_tb;
    reg         n_reset;
    reg [15:0]  saddress;
    reg         srd;
    reg         swr;
    reg [31:0]  sdata_in;
    wire [31:0] sdata_out;
    reg [31:0]  gpio_in;
    reg         gpio_latch;
    wire [31:0] gpio_out;
    reg         clk;
    wire [31:0] gpio_in_s_insp;

    gpioemu dut (
        .n_reset(n_reset),
        .saddress(saddress),
        .srd(srd),
        .swr(swr),
        .sdata_in(sdata_in),
        .sdata_out(sdata_out),
        .gpio_in(gpio_in),
        .gpio_latch(gpio_latch),
        .gpio_out(gpio_out),
        .clk(clk),
        .gpio_in_s_insp(gpio_in_s_insp)
    );

    initial clk = 0;
    always #1 clk = ~clk;

    task write_reg;
        input [15:0] addr;
        input [31:0] data;
        begin
            saddress = addr;
            sdata_in = data;
            swr = 1; #2; swr = 0; #2;
        end
    endtask

    task read_reg;
        input [15:0] addr;
        begin
            saddress = addr;
            srd = 1; #2; srd = 0; #2;
        end
    endtask

    task run_test;
        input [63:0] arg1;
        input [63:0] arg2;
        input [63:0] expected;
        input [31:0] test_num;
        reg [31:0] rh, rl;
        begin
            write_reg(16'h01B8, arg1[63:32]);
            write_reg(16'h01B0, arg1[31:0]);
            write_reg(16'h01C8, arg2[63:32]);
            write_reg(16'h01C0, arg2[31:0]);
            write_reg(16'h01E8, 32'h00000001);
            #20;
            read_reg(16'h01E0); #2; rh = sdata_out;
            read_reg(16'h01D8); #2; rl = sdata_out;
            $display("Test %0d: wynik=%h_%h (oczekiwane=%h_%h) %s",
                test_num, rh, rl,
                expected[63:32], expected[31:0],
                ({rh,rl} == expected) ? "PASS" : "FAIL");
        end
    endtask

    initial begin
        $dumpfile("gpioemu.vcd");
        $dumpvars(0, gpioemu_tb);
        n_reset=0; saddress=0; srd=0; swr=0; sdata_in=0; gpio_in=0; gpio_latch=0;
        #10; n_reset=1; #10;

        run_test(64'hFFFF80000000000A, 64'hFFFF80000000000A, 64'hFFFF000000000064, 1);
    run_test(64'hFFFF800000000014, 64'hFFFF80000000001E, 64'hFFFF000000000258, 2);
    run_test(64'hFFFF80000000000F, 64'hFFFF800000000014, 64'hFFFF00000000012C, 3);
    run_test(64'hFFFF00000000013A, 64'hFFFF800000000014, 64'hFFFE800000001888, 4);
    run_test(64'hFFFF800000000032, 64'hFFFFC00000000032, 64'hFFFF4000000009C4, 5);
    run_test(64'h000200000000000A, 64'h000100000000000A, 64'h0003000000000064, 6);
    run_test(64'hFFFD00000000013A, 64'hFFFF000000007141, 64'hFFFC0000008AE9BA, 7);
    run_test(64'h0004000000000063, 64'h000380000000000B, 64'h0007800000000441, 8);
    run_test(64'h000200000000007B, 64'h00008000000001C8, 64'h000280000000DB18, 9);
    run_test(64'h0004000000000309, 64'hFFFC80000000014D, 64'h000080000003F2B5, 10);
    run_test(64'hFFFD00000000000A, 64'h000200000000000A, 64'hFFFF000000000064, 11);
    run_test(64'hFFFA00000000013A, 64'hFFFF000000007141, 64'hFFF90000008AE9BA, 12);
    run_test(64'hFFFE000000000037, 64'hFFFE000000000016, 64'hFFFC0000000004BA, 13);
    run_test(64'hFFFC00000000007B, 64'hFFFD8000000001C8, 64'hFFF980000000DB18, 14);
    run_test(64'hFFFB000000000063, 64'hFFFB80000000000B, 64'hFFF6800000000441, 15);
    run_test(64'h000480000000000A, 64'hFFFA80000000000A, 64'hFFFF000000000064, 16);
    run_test(64'h000180000000013A, 64'hFFFD80000000010F, 64'hFFFF000000014C66, 17);
    run_test(64'h000100000000000F, 64'hFFFF00000000001E, 64'h00000000000001C2, 18);
    run_test(64'h0003000000000058, 64'hFFFD80000000000B, 64'h00008000000003C8, 19);
    run_test(64'hFFFE800000000019, 64'h0001000000000028, 64'hFFFF8000000003E8, 20);
    run_test(64'hFFFFC0000000000A, 64'hFFFF80000000000A, 64'hFFFF400000000064, 21);
    run_test(64'hFFFFC00000000014, 64'hFFFFC0000000001E, 64'hFFFF000000000258, 22);
    run_test(64'h000140000000013A, 64'hFFFF000000007141, 64'h00004000008AE9BA, 23);
    run_test(64'h000140000000000F, 64'h0000C00000000019, 64'h0001800000000177, 24);
    run_test(64'hFFFD400000000063, 64'hFFFE00000000000B, 64'hFFFB400000000441, 25);
    run_test(64'hFFFF80000000000A, 64'hFFFF800000000000, 64'h0000000000000000, 26);
    run_test(64'hFFFF800000000000, 64'hFFFF80000000000A, 64'h0000000000000000, 27);
    run_test(64'h0004000000000063, 64'h0004000000000063, 64'h0008000000002649, 28);
    run_test(64'hFFFB00000000000A, 64'hFFFB00000000000A, 64'hFFF6000000000064, 29);
    run_test(64'hFFFF80000012D687, 64'hFFFB0000000F1206, 64'hFFFA811BE56F852A, 30);

        #20;
        $finish;
    end
endmodule

