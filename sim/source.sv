`timescale 1ns/1ps
`include "image.vh"
module test_tb;
 bit clk,wr;
 reg rstn=0;
 always #10 clk=~clk;
 reg [31:0] addr=0,data=0;
 wire [31:0] q,elapsed;
 wire [15:0] reads;
 wire sealed;
 boot_port m(clk,rstn,wr,addr,data,32'd0,4'hf,q,sealed,reads,elapsed,32'd0);
 reg [31:0] flat[0:(`IMAGE_SIZE/4)-1];
 integer i,j;
 task automatic page(input integer n);
    begin
      @(negedge clk);wr=1;addr='h802000;data=n;@(negedge clk);wr=0;repeat(2)@(negedge clk);
      wait(!m.busy);
      for(j=0;j<64 && n*64+j<(`PREFIX+385024)/4;j=j+1)begin
        addr='h802100+4*j;#1;
        if(q!==flat[n*64+j])$fatal(1,"SPI page %d word %d %h expected %h",n,j,q,flat[n*64+j]);
      end
    end
 endtask
 initial begin
    $readmemh("boot/image.hex",flat);
    repeat(10)@(negedge clk);rstn=1;repeat(240)@(negedge clk);
    page(0);page(`PREFIX/256);page(`IMAGE_SIZE/256-1);
    for(i=0;i<15;i=i+1)page(`PREFIX/256+72*i);
    page(255);page(256);page(`MUSIC_OFFSET/256);page((`MUSIC_OFFSET+16384*9)/256);
    for(i=0;i<12;i=i+1)page(`MUSIC_OFFSET/256+53*i);
    if(m.bad || m.rejected || reads!=34)$fatal(1,"read error");
    $display("PASS R9 34 SPI pages including dictionary boundary and last partial page");$finish;
 end
 initial #15000000 $fatal(1,"timeout");
endmodule
