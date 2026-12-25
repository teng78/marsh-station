`timescale 1ns/1ps
module test_tb;
 bit clk,store;
 reg reset=1;
 reg [2:0] master;
 reg [11:0] off;
 reg [31:0] data;
 wire [31:0] q,music,addr,bytes_read;
 wire [15:0] under;
 wire [9:0] lo,hi;
 wire [63:0] trace;
 wire pwm,sd,req;
 always #10 clk=~clk;
 sample_player #(.CLOCK_HZ(120000)) sound(clk,reset,store,4'hf,off,data,q,pwm,sd,trace,music,
     req,addr,1'b0,1'b0,1'b0,128'b0,under,bytes_read,lo,hi,master);
 reg [7:0] reference[0:9479];
 integer level,sample_idx,p,want,checks=0,neg=0,pos=0;
 initial begin
    $readmemh("rtl/r1pcm.hex",reference);
    repeat(8)@(negedge clk);reset=0;
    for(level=0;level<=4;level=level+1)begin
        master=level;
        off=8;data=3;store=1;@(negedge clk);store=0;@(negedge clk);
        off=4;data=1;store=1;@(negedge clk);store=0;
        for(sample_idx=0;sample_idx<1080;sample_idx=sample_idx+1)begin
           repeat(5)@(negedge clk);
           p=reference[sample_idx];p=(p-128)>>>1;
           want=128+((p*level)>>>2);
           if(sound.duty!==want[7:0] || sd!==(level!=0) || sound.pos!=sample_idx || !sound.busy ||
             req || under || sound.err || (pwm!==1'bz && pwm!==1'b0))
             $fatal(1,"master=%0d sample=%0d expected=%0d actual=%0d",level,sample_idx,want,sound.duty);
           checks=checks+1;
           if(want<128)neg=neg+1;
           if(want>128)pos=pos+1;
           repeat(5)@(negedge clk);
        end
        repeat(2)@(negedge clk);
        if(sound.busy || sd || sound.duty!=128)$fatal(1,"stop");
    end
    if(checks!=5400 || !pos || !neg)$fatal(1,"coverage");
    $display("PASS 5 master levels, 5400 PCM duty and audio-enable checks, negative=%0d positive=%0d",neg,pos);
    $finish;
 end
endmodule
