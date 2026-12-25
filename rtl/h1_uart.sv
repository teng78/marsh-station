`timescale 1ns/1ps
// Fixed little endian records at 81.25 MHz / 81, 8N1. Snapshot once
// before transmission. Checksum is XOR of the twelve previous words.
module h1_uart #(parameter GAP=8125000, DIV=81)(
    input wire clk, resetn, input wire [351:0] payload, output reg tx
);
    reg [31:0] delay_count;
    reg [7:0] div_count;
    reg [415:0] data;
    reg [5:0] remaining;
    reg [3:0] bitno;
    reg [31:0] checksum;
    localparam [31:0] MAGIC=32'h31443148; // H1D1
    integer i;
    always @* begin
        checksum=MAGIC;
        for(i=0;i<11;i=i+1) checksum=checksum ^ payload[32*i+:32];
    end
    always @(posedge clk) begin
        if (!resetn) begin
            delay_count<=0; div_count<=0; bitno<=0; remaining<=0; tx<=1;
        end else if (remaining==0) begin
            tx<=1;
            if (delay_count==GAP-1) begin
                delay_count<=0; remaining<=52;
                data<={checksum,payload,MAGIC};
            end else delay_count<=delay_count+1;
        end else if (div_count==0) begin
            div_count<=DIV-1;
            if (bitno==0) tx<=0;
            else if (bitno<=8) begin tx<=data[0]; data<={1'b0,data[415:1]}; end
            else begin tx<=1; remaining<=remaining-1; end
            bitno<=bitno==9 ? 0 : bitno+1;
        end else div_count<=div_count-1;
    end
endmodule
