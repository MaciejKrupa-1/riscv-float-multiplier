/* verilator lint_off COMBDLY */
/* verilator lint_off UNUSED */
/* verilator lint_off MULTIDRIVEN */
/* verilator lint_off BLKSEQ */ 
/* verilator lint_off CASEINCOMPLETE */

// Moduł realizujący 64-bitowe mnożenie liczb zmiennoprzecinkowych
// Format liczby: bity 63..47 = eksponenta (17 bitów, U2), bit 46 = znak, bity 45..0 = mantysa
module gpioemu(
    n_reset,
    saddress,
    srd,
    swr,
    sdata_in,
    sdata_out,
    gpio_in,
    gpio_latch,
    gpio_out,
    clk,
    gpio_in_s_insp
);

input clk;
input n_reset;
input [15:0] saddress;
input srd;
input swr;
input [31:0] sdata_in;

output reg [31:0] sdata_out;

input [31:0] gpio_in;
input gpio_latch;

output reg [31:0] gpio_in_s_insp;
output reg [31:0] gpio_out;

reg [31:0] gpio_out_s;
reg [31:0] gpio_in_s;

// Rejestry argumentów i wyników
reg[31:0] arg1High; // adres 0x1B8 — starsze 32 bity argumentu 1
reg[31:0] arg1Low;  // adres 0x1B0 — młodsze 32 bity argumentu 1
reg[31:0] arg2High; // adres 0x1C8 — starsze 32 bity argumentu 2
reg[31:0] arg2Low;  // adres 0x1C0 — młodsze 32 bity argumentu 2
reg[31:0] control;  // adres 0x1E8 — rejestr sterujący (1 = wykonaj obliczenie)
reg[31:0] status_reg; // adres 0x1D0 — rejestr statusu (0 = IDLE, 1 = READY)
reg[31:0] resultHigh; // adres 0x1E0 — starsze 32 bity wyniku
reg[31:0] resultLow;  // adres 0x1D8 — młodsze 32 bity wyniku
reg[1:0] state;       // stan automatu

wire [63:0] arg1 = {arg1High, arg1Low}; // składanie wektorów
wire [63:0] arg2 = {arg2High, arg2Low}; // składanie wektorów

wire signed [16:0] eksponentaArg1 = arg1[63:47];
wire signed [16:0] eksponentaArg2 = arg2[63:47];

wire znakArg1 = arg1[46];
wire znakArg2 = arg2[46];

wire [45:0] mantysaArg1 = arg1[45:0];
wire [45:0] mantysaArg2 = arg2[45:0];

reg znak;
reg signed [16:0] eksponenta;
reg [45:0] mantysa;


// Stany automatu
localparam IDLE       = 2'd0; // oczekiwanie na obliczenie
localparam CHECK_ZERO = 2'd1; // sprawdzenie czy mantysa == 0
localparam CALC       = 2'd2; // wykonanie mnożenia
localparam DONE       = 2'd3; // zapis wyniku

// Reset asynchroniczny
always @(negedge n_reset) begin
    gpio_in_s  <= 0;
    gpio_out_s <= 0;
    arg1Low    <= 0;
    arg1High   <= 0;
    arg2Low    <= 0;
    arg2High   <= 0;
    control    <= 0;
    status_reg <= 0;
    resultLow  <= 0;
    resultHigh <= 0;
    sdata_out  <= 0;
    state <= 0; //IDLE
end

// Obsługa zapisu do rejestrów
always @(posedge swr) begin
    case (saddress)
        16'h01B0: arg1Low  <= sdata_in;
        16'h01B8: arg1High <= sdata_in;
        16'h01C0: arg2Low  <= sdata_in;
        16'h01C8: arg2High <= sdata_in;
        16'h01E8: control  <= sdata_in;
        default: ;
    endcase
end

// Obsługa odczytu z rejestrów
always @(posedge srd) begin
    case (saddress)
        16'h01B0: sdata_out <= arg1Low;
        16'h01B8: sdata_out <= arg1High;
        16'h01C0: sdata_out <= arg2Low;
        16'h01C8: sdata_out <= arg2High;
        16'h01D0: sdata_out <= status_reg;
        16'h01D8: sdata_out <= resultLow;
        16'h01E0: sdata_out <= resultHigh;
        16'h01E8: sdata_out <= control;
        default:  sdata_out <= 32'h00000000;
    endcase
end

// Automat stanów — logika mnożenia
always @(posedge clk) begin
    case (state)
        2'd0: begin  // IDLE
            if(control == 32'd1) begin
            status_reg <= 32'd0;
            state <= CHECK_ZERO;
            end
        end
        2'd1: begin // CHECK_ZERO 
            if (mantysaArg1 == 46'd0 || mantysaArg2 == 46'd0)
               begin
                eksponenta <= 17'd0;
                mantysa <= 46'd0;
                znak <= znakArg1 ^ znakArg2;
                state <= DONE;
                end
            else
                state <= CALC;
        end
        2'd2: begin // CALC 
            eksponenta <= eksponentaArg1 + eksponentaArg2;
            znak <= znakArg1 ^ znakArg2;
            mantysa <= mantysaArg1 * mantysaArg2;
            state <= DONE;
        end
        2'd3: begin // DONE
            resultHigh <= {eksponenta, znak, mantysa[45:32]};
            resultLow  <= mantysa[31:0];
            status_reg <= 32'd1;
            control <= 32'd0;
            state <= IDLE;
        end 
    endcase
end

// Przepisanie gpio_out_s na gpio_out
always @(*) begin
    gpio_out <= gpio_out_s;
end

// Zatrzaskiwanie wejść GPIO
always @(posedge gpio_latch) begin
    gpio_in_s <= gpio_in;
    gpio_in_s_insp <= gpio_in_s;
end


endmodule

