`timescale 1ns/1ps
// Bench-only ID and accelerometer link characterisation. No storage pins.
module motion_top(input sys_clk_i,BTNC,BTNU,BTND,BTNR,SW2,ACL_MISO,
 output ACL_MOSI,ACL_SCLK,ACL_CSN,output reg uart_tx=1);
 (* ASYNC_REG="TRUE" *) reg [3:0] init=15;
 always @(posedge sys_clk_i)init<={init[2:0],BTNC};
 wire [31:0] report,actions;
 wire [7:0] up_count;
 reg [3:0] probe=0;
 reg [15:0] div=0;
 board_controls #(.MS(100000),.HALF(50)) motion(sys_clk_i,init[3],SW2,BTNU,BTND,BTNR,ACL_MISO,1'b1,1'b0,div==0,
   ACL_CSN,ACL_SCLK,ACL_MOSI,actions,probe,report,up_count);
 reg [63:0] shift;
 reg [5:0] baud;
 reg [3:0] bit_n;
 reg [3:0] bytes;
 wire [7:0] tag={4'hc,probe};
 wire [7:0] check=tag^report[7:0]^report[15:8]^report[23:16]^report[31:24];
 always @(posedge sys_clk_i)begin
    if(init[3])begin div<=0;probe<=0;bytes<=0;uart_tx<=1;end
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
