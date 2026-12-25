`timescale 1ns/1ps
module tb_writer;
 reg clk=0,reset=1,go=0,slot=0;
 reg [1:0] op;
 reg [8:0] page;
 always #10 clk=!clk;
 wire [7:0] idx;
 wire cs,sck,mosi,done,so;
 write_wire d(clk,reset,go,op,slot,page,idx,idx^8'h93,cs,sck,mosi,done);
 nor_model m(cs,sck,mosi,so);
 task automatic issue(input [1:0] action,input [9:0] where);
   begin
    @(negedge clk);go=1;op=action;{slot,page}=where;
    @(negedge clk);go=0;wait(done);@(negedge clk);
   end
 endtask
 integer i;
 initial begin
    repeat(6)@(negedge clk);if(!cs || sck)$fatal(1,"reset");
    reset=0;m.allowed=1;
    issue(1,0);issue(2,256);m.sr=0;
    issue(1,0);issue(3,1023);m.sr=0;
    for(i=0;i<256;i++)if(m.mem['h3ff00+i]!=(i^'h93))$fatal(1,"data %d",i);
    issue(1,0);issue(3,0);
    if(m.programs!=2 || m.enables!=3 || m.touched!=11)$fatal(1,"targets");
    $display("PASS writer mode 0, WREN, 64 KiB erase, first/last page, all 256 bytes");$finish;
 end
 initial begin #3000000;$fatal(1,"timeout");end
endmodule
