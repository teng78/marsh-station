`timescale 1ns/1ps
// Mode 0, MSB first. No arbitrary command register. 50 MHz clock, 5 MHz SPI.
// A single 256 byte page per command. ID and SR use the same fixed receive buffer.
module boot_reader(input clk,reset,go,input [2:0] kind,input [15:0] page,
 input [5:0] index,output [31:0] dout,output reg busy=0,done=0,error=0,
 output reg [31:0] crc, output reg blank, output reg [23:0] jedec,
 output reg cs=1,sck=0,mosi=0, input miso);
 reg [7:0] data[0:255];
 assign dout={data[{index,2'd3}],data[{index,2'd2}],data[{index,2'd1}],data[{index,2'd0}]};
 reg [3:0] div;
 reg [5:0] hdr;
 reg [39:0] tx;
 reg [10:0] n;
 reg [7:0] rx;
 reg [3:0] state=0;
 reg [3:0] warm;
 reg sampled;
 localparam INIT=0,READY=1,LEAD=2,HIGH=3,LOW=4,TRAIL=5,GAP=6;
 wire [7:0] octet={rx[6:0],sampled};
 always @(posedge clk) begin
    sampled<=miso;
    done<=0;
    if(reset)begin
       state<=INIT;cs<=1;sck<=0;mosi<=0;busy<=1;div<=0;warm<=0;error<=0;jedec<=0;
    end else begin
       if(div!=0)div<=div-1;
       case(state)
       INIT: if(div==0)begin
          div<=4;sck<=~sck;
          if(warm==15)begin state<=READY;busy<=0;end
          warm<=warm+1;
       end
       READY: if(go)begin
          crc<=32'hffffffff;blank<=1;rx<=0;n<=0;
          begin
            busy<=1;error<=0;state<=LEAD;div<=9;
            case(kind)
             0:begin tx<={8'h9f,32'b0};hdr<=8;end
             1:begin tx<={8'h05,32'b0};hdr<=8;end
             2:begin tx<={8'h5a,page,16'b0};hdr<=40;end
             3:begin tx<={8'h03,page,16'b0};hdr<=32;end
             4:begin tx<={8'h35,32'b0};hdr<=8;end
             5:begin tx<={8'h16,32'b0};hdr<=8;end
             6:begin tx<={8'he0,8'b0,page[15:8],16'b0};hdr<=40;end
             7:begin tx<={8'he2,8'b0,page[15:8],16'b0};hdr<=40;end
            endcase
          end
       end
       LEAD: if(div==0)begin cs<=0;mosi<=tx[39];div<=9;state<=HIGH;end
       HIGH: if(div==0)begin
          sck<=1;state<=LOW;div<=4;
          if(!hdr)begin
             rx<=octet;
             crc<={crc[30:0],1'b0}^((crc[31]^sampled)?32'h04c11db7:0);
             if(!sampled)blank<=0;
             if(n[2:0]==7)data[n[10:3]]<=octet;
             if(n<24)jedec<={jedec[22:0],sampled};
          end
       end
       LOW: if(div==0)begin
          sck<=0;div<=4;state<=HIGH;tx<={tx[38:0],1'b0};mosi<=tx[38];
          if(hdr)hdr<=hdr-1;
          else if(&n)begin state<=TRAIL;div<=9;end
          else n<=n+1;
       end
       TRAIL: if(div==0)begin cs<=1;state<=GAP;div<=9;end
       GAP: if(div==0)begin busy<=0;done<=1;state<=READY;end
       default:begin cs<=1;sck<=0;state<=INIT;warm<=0;error<=1;end
       endcase
    end
 end
endmodule
