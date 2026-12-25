`timescale 1ns/1ps
// Separate, volatile sensor test. No external memory, QSPI or keyboard pins.
module diagnose9(input sys_clk_i, ACL_MISO, output ACL_MOSI, ACL_SCLK, ACL_CSN,output reg uart_tx=1);
 reg [7:0] init=255;
 always @(posedge sys_clk_i)init<={init[6:0],1'b0};
 wire reset=init[7];
 localparam ID=0,STBY=1,FILT=2,POWER=3,CFG=4,STAT=5,XYZ=6,SOFT=7;
 reg [2:0] state;
 reg [24:0] delay;
 reg start,waiting,issued;
 reg [7:0] stale,status;
 reg [23:0] identity,cmd;
 reg [15:0] cfg,samples,before_reset;
 reg [47:0] raw;
 reg [6:0] count;
 wire [47:0] rx;
 wire done;
 acl_spi #(.HALF(50)) spi(sys_clk_i,reset,ACL_MISO,start,count,cmd,ACL_CSN,ACL_SCLK,ACL_MOSI,done,rx);
 always @* begin
   count=24;
   case(state)
     ID:begin cmd=24'h0b0000;count=40;end
     STBY:cmd=24'h0a2d00;
     FILT:cmd=24'h0a2c14;
     POWER:cmd=24'h0a2d12;
     CFG:begin cmd=24'h0b2c00;count=32;end
     STAT:cmd=24'h0b0b00;
     XYZ:begin cmd=24'h0b0e00;count=64;end
     SOFT:cmd=24'h0a1f52;
   endcase
 end
 always @(posedge sys_clk_i)begin
   start<=0;
   if(reset)begin
      state<=ID;delay<=2000000;waiting<=0;issued<=0;stale<=0;samples<=0;
      status<=0;identity<=0;cfg<=0;raw<=0;before_reset<=0;
   end else if(waiting)begin
     if(done)begin
       delay<=500;waiting<=0;
       case(state)
         ID:begin
           identity<=rx[23:0];
           if(rx[23:0]==24'had1df2)state<=STBY;
           else delay<=5000000;
         end
         STBY:state<=FILT;
         FILT:state<=POWER;
         POWER:state<=CFG;
         CFG:begin cfg<=rx[15:0];state<=STAT;delay<=100000;end
         STAT:begin
            status<=rx[7:0];
            if(rx[0])state<=XYZ;
            else if(!issued && stale==239 && identity==24'had1df2 && cfg==16'h1412)begin
                before_reset<={stale,rx[7:0]};state<=SOFT;
            end else begin
                if(stale!=255)stale<=stale+1'b1;
                delay<=100000;
            end
         end
         SOFT:begin issued<=1;delay<=500000;state<=ID;stale<=0;end
         XYZ:begin
            samples<=samples+1'b1;raw<=rx;stale<=0;state<=STAT;delay<=100000;
         end
       endcase
     end
   end else if(delay!=0)delay<=delay-1'b1;
   else begin start<=1;waiting<=1;end
 end
 reg [3:0] probe=0;
 reg [15:0] div=0;
 reg [31:0] report;
 always @(posedge sys_clk_i)case(probe)
    0:report<={8'ha5,identity};
    1:report<={cfg,status,4'd0,issued,state};
    2:report<={raw[23:16],raw[31:24],raw[39:32],raw[47:40]};
    3:report<={samples,raw[7:0],raw[15:8]};
    4:report<={before_reset,8'd0,stale};
    default:report<=0;
 endcase
 reg [63:0] shift;
 reg [5:0] baud;
 reg [3:0] bit_n;
 reg [3:0] bytes;
 wire [7:0] tag={4'hc,probe};
 wire [7:0] check=tag^report[7:0]^report[15:8]^report[23:16]^report[31:24];
 always @(posedge sys_clk_i)begin
    if(reset)begin div<=0;probe<=0;bytes<=0;uart_tx<=1;end
    else if(div==49999)begin
      div<=0;probe<=probe==9?0:probe+1'b1;
      shift<={check,report,tag,16'h3552};baud<=0;bit_n<=0;bytes<=8;
    end else begin
      div<=div+1'b1;
      if(bytes!=0)begin
        if(baud!=0)baud<=baud-1'b1;
        else begin
          baud<=49;bit_n<=bit_n+1'b1;
          if(bit_n==0)uart_tx<=0;
          else if(bit_n==9)begin uart_tx<=1;bytes<=bytes-1'b1;bit_n<=0;end
          else begin uart_tx<=shift[0];shift<=shift>>1;end
        end
      end
    end
 end
endmodule
