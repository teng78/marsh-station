`timescale 1ns/1ps
// Only WREN, sector erase and a complete page program. No raw opcode/address.
// The caller locks slot and page until done. All bits including data change
// at falling SCK, except the first bit presented with chip select.
module write_wire(input clk,reset,go,input [1:0] op,input slot,input [8:0] page,
 output [7:0] index,input [7:0] value,
 output reg cs=1,sck=0,mosi=0,done=0);
 localparam IDLE=0,RISE=1,FALL=2,ENDCS=3,HIGH=4;
 reg [2:0] phase;
 reg [3:0] div;
 reg [31:0] sh;
 reg [5:0] hdr;
 reg [10:0] bits;
 reg payload;
 wire [7:0] sector=slot?(page[8]?8'hfd:8'hfc):(page[8]?8'hfb:8'hfa);
 assign index=bits[10:3];
 always @(posedge clk)begin
   done<=0;
   if(reset)begin phase<=IDLE;cs<=1;sck<=0;mosi<=0;div<=0;bits<=0;end
   else if(div!=0)div<=div-1;
   else case(phase)
    IDLE:if(go && op!=0 && !(op==2 && page[7:0]!=0))begin
       bits<=0;payload<=op==3;cs<=0;div<=9;phase<=RISE;
       case(op)
        1:begin sh<=32'h06000000;mosi<=0;hdr<=8;end
        2:begin sh<={8'hd8,sector,16'h0};mosi<=1;hdr<=32;end
        3:begin sh<={8'h02,sector,page[7:0],8'b0};mosi<=0;hdr<=32;end
       endcase
    end
    RISE:begin sck<=1;div<=4;phase<=FALL;end
    FALL:begin
       sck<=0;div<=4;phase<=RISE;
       if(hdr>1)begin sh<={sh[30:0],1'b0};hdr<=hdr-1;mosi<=sh[30];end
       else if(payload)begin
          hdr<=0;mosi<=value[7-bits[2:0]];bits<=bits+1;
          if(&bits)payload<=0;
       end else begin div<=9;phase<=ENDCS;end
    end
    ENDCS:begin cs<=1;div<=9;phase<=HIGH;end
    HIGH:begin phase<=IDLE;done<=1;end
    default:begin cs<=1;sck<=0;phase<=IDLE;end
   endcase
 end
endmodule
