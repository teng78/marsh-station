`timescale 1ns/1ps
// Read-only DDR texture master. Two 256-byte bursts per source row.
// Four-bit low nibble first. All indices are local to the sealed ASSETS range.
module ring_reader(input clk,reset,start,input [9:0] yaw,cy,
 output active,req,input ack,output [180:0] cmd,input ret,output take,input [130:0] reply,
 output reg wr,output reg [14:0] dest,output [7:0] color,output done,output failed);
 localparam IDLE=0,REQ=1,READ=2,DRAW=3,DRAIN=4,FAIL=5;
 reg [2:0] state;
 reg [7:0] x;
 reg [6:0] y;
 reg [4:0] beat;
 reg [14:0] index;
 (* rom_style="distributed" *) reg [11:0] du[0:159],dv[0:119];
 (* rom_style="distributed" *) reg [7:0] pal[0:15];
 (* ram_style="distributed" *) reg [127:0] stripe[0:31];
 initial begin
    $readmemh("rtl/pano_u.hex",du);$readmemh("rtl/pano_v.hex",dv);$readmemh("rtl/pano_pal.hex",pal);
 end
 wire [9:0] v=cy+dv[y][9:0];
 wire [9:0] u=yaw+du[x][9:0];
 wire [31:0] src=32'h80a08000+{13'b0,v,beat[4],8'b0};
 assign cmd={5'd15,src,144'b0};
 assign active=state!=IDLE;
 assign req=state==REQ;
 assign take=state==READ;
 assign done=state==DRAIN;
 assign failed=state==FAIL;
 reg [127:0] pixels;
 reg [4:0] lane;
 assign color=pal[pixels[{lane,2'b0}+:4]];
 always @(posedge clk)begin
    wr<=state==DRAW;
    pixels<=stripe[u[9:5]];lane<=u[4:0];dest<=index;
    if(reset)begin state<=IDLE;wr<=0;x<=0;y<=0;beat<=0;index<=0;end
    else case(state)
      IDLE:if(start)begin state<=REQ;x<=0;y<=0;beat<=0;index<=0;end
      REQ:if(ack)state<=READ;
      READ:if(ret)begin
         stripe[beat]<=reply[127:0];beat<=beat+1'b1;
         if(reply[130:128]!={&beat[3:0],2'b0})state<=FAIL;
         else if(beat==31)state<=DRAW;
         else if(beat==15)state<=REQ;
      end
      DRAW:begin
         index<=index+1'b1;
         if(x!=159)x<=x+1'b1;
         else begin
            x<=0;
            if(y==119)state<=DRAIN;
            else begin state<=REQ;y<=y+1'b1;end
         end
      end
      default:state<=IDLE;
    endcase
 end
endmodule
