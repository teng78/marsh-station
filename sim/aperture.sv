`timescale 1ns/1ps
module test_tb;
 bit clk,reset,sample;
 reg [9:0] h,v;
 reg [7:0] part;
 wire tx;
 reg [7:0] pixel;
 integer i,k,count,first;
 always #1 clk=~clk;
 mirror_stream dut(clk,reset,1'b1,sample,h,v,2'd1,8'h28,5'd16,pixel,8'd0,1'b0,5'd0,12'd0,1'b0,
      16'h1220,32'h81230000,16'd0,8'hc1,16'd92,32'd0,96'd0,part,tx,32'd0);
 always @(posedge clk)begin
    if(dut.we)begin
       if(count!=dut.waddr || dut.data!==((count*13+part)&255))
          $fatal(1,"part %d pixel %d addr %d data %d",part,count,dut.waddr,dut.data);
       count++;
    end
 end
 initial begin
   reset=1;sample=0;
   repeat(6)@(negedge clk);
   for(k=1;k<=50;k++)begin
      reset=1;sample=0;repeat(4)@(negedge clk);reset=0;
      count=0;part=k;first=24*((k-1)%25);
      if(first)begin h=0;v=0;@(negedge clk);end
      for(i=0;i<19200;i++)begin
         h=i%800;v=first+i/800;pixel=i*13+part;sample=1;
         @(negedge clk);
      end
      sample=0;
      if(dut.state!=2 || dut.header[127:96]!=={24'hfe8200,part})$fatal(1,"header %d",k);
      @(negedge clk);
      if(count!=19200)$fatal(1,"short band %d",count);
   end
   $display("PASS R2 aperture, 50 bands x 19200 bytes, includes upper-left and lower-right in both planes");$finish;
 end
 initial #2500000 $fatal(1,"timeout");
endmodule
