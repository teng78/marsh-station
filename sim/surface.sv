`timescale 1ns/1ps
// Drive the production display list and an accelerated soundtrack at once.
// Test-only RAM services 128-bit beats with deliberate write backpressure.
module test_tb;
 bit clk,reset,store,presented,musical;
 bit [11:0] off;
 bit [31:0] data;
 always #1 clk=~clk;
 wire [31:0] q,maddr,writes,flips;
 wire send,music,mack,mvalid,req,take,fault;
 wire [5:0] ticket;
 wire [23:0] peak;
 wire [180:0] cmd;
 reg [130:0] reply;
 reg [127:0] picture[0:59999],t[0:24063],pcmrom[0:10159];
 reg [63:0] display_list[0:4095];
 integer play_clocks=0;
 integer op_count,i,off16,remaining,timer,packets;
 bit reading,song;
 wire ack=!remaining && timer==0;
 wire ret=remaining && timer==0;
 wire playing,ew,done,step,muted;
 wire [7:0] pcm,loops;
 wire [18:0] pos;
 wire [31:0] bytes_read;
 wire [9:0] low,high;
 wire [15:0] under;
 wire [31:0] ptr=cmd[175:144];
 reg [31:0] lfsr;
 end_track #(.CLOCK_HZ(120000)) track(clk,reset,musical,1'b0,1'b0,1'b0,playing,ew,done,pos,loops,pcm,step,
    1'b0,1'b0,music,maddr,mack,mvalid,reply[130],reply[127:0],under,bytes_read,low,high,muted);
 native_gpu dut(clk,reset,1'b0,presented,store,4'hf,off,data,q,send,1'b1,ticket,music,maddr,mack,mvalid,
       req,ack,cmd,ret,take,reply,fault,writes,flips,peak);
 always @*reply={remaining==1,2'b00,!reading?128'b0:song?pcmrom[off16]:t[off16]};
 always @(posedge clk)begin
    if(!muted && !reset)play_clocks<=play_clocks+1;
    if(reset)begin remaining<=0;timer<=0;lfsr<=391;packets<=0;end else begin
       lfsr<={lfsr[30:0],lfsr[31]^lfsr[21]^lfsr[1]^lfsr[0]};
       if(under || fault || dut.err)$fatal(1,"link fault");
       if(timer)timer<=timer-1;
       if(ret && take)begin remaining<=remaining-1;off16<=off16+1;end
       if(req && ack)begin
          remaining<=1+cmd[179:176];
          if((ptr&15) || ptr[11:0]+16*(1+cmd[179:176])>4096)$fatal(1,"burst");
          timer<=cmd[180]?(2+lfsr[2:0]):(13+lfsr[5:0]);
          reading<=!cmd[180];song<=ptr>=32'h80a80000;
          if(cmd[180])begin
             if(ptr!==32'h80900000+writes*16 || cmd[143:128]!==16'hffff || (cmd[127:0]&{8{16'h0fff}})!==picture[writes])
               $fatal(1,"pixel mismatch beat=%d got=%h want=%h",writes,cmd[127:0],picture[writes]);
          end else if(ptr>=32'h80a80000)off16<=(ptr-32'h80a80000)>>4;
          else begin off16<=(ptr-32'h80a00000)>>4;packets<=packets+1;end
       end
    end
 end
 initial begin
    $readmemh("boot/dma.hex",pcmrom);
    $readmemh("boot/heat.hex",picture);
    $readmemh("boot/art.hex",t);
    $readmemh("boot/heat_ops.hex",display_list);
    reset=1;repeat(5)@(negedge clk);reset=0;musical=1;@(negedge clk);musical=0;
    op_count=display_list[0];
    for(i=1;i<=op_count;i++)begin
       {off,data}=display_list[i][43:0];store=1;@(negedge clk);store=0;@(negedge clk);
    end
    wait(send);repeat(10)@(negedge clk);
    $display("active clocks=%d samples=%d fifo=%d/%d writes=%d",play_clocks,pos,low,high,writes);
    if(!playing || pos!=play_clocks/20 || !pos || packets || !bytes_read || low<200 || high!=512 ||
      flips || writes!=60000 || peak>=1650000 || ticket!==48)$fatal(1,"incomplete");
    presented=1;@(negedge clk);if(flips!=1 || dut.busy)$fatal(1,"presentation");
    $display("PASS R5 C bilinear heat, no texture reads, concurrent 480000 px, peak=%d cycles, atlas bursts=%d audio bytes=%d samples=%d low/high=%d/%d starved=%d",peak,packets,bytes_read,pos,low,high,under);
    $finish;
 end
 initial #4600000 $fatal(1,"timeout");
endmodule
