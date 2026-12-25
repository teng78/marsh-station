`timescale 1ns/1ps
module test_tb;
 bit clk,store;
 reg reset=1;
 reg [31:0] data;
 wire [31:0] q,music;
 wire [63:0] trace;
 wire pwm,sd,request;
 wire [31:0] addr;
 wire [15:0] underruns;
 reg [7:0] refpcm[0:9527];
 reg [127:0] beat;
 integer transfer=0,base,i,accepted=0,compares=0;
 wire grant=request && !transfer;
 initial $readmemh("rtl/r1pcm.hex",refpcm,0,9479);
 always @*for(integer k=0;k<16;k=k+1)beat[8*k+:8]=refpcm[base+16*(16-transfer)+k];
 always @(posedge clk)begin
    if(grant && addr>=32'h80ab0000)begin
       if(addr!=32'h80ab0000+256*accepted)$fatal(1,"PCM address");
       base<=1336+256*accepted;transfer<=16;accepted<=accepted+1;
    end
    if(transfer)transfer<=transfer-1;
    if(sound.step && sound.loading)begin
       if(sound.pcm!==refpcm[1080+sound.pos])$fatal(1,"reload mismatch %0d",sound.pos);
       compares<=compares+1;
    end
 end
 always #10 clk=~clk;
 sample_player #(.CLOCK_HZ(120000)) sound(clk,reset,store,4'hf,12'd4,data,q,pwm,sd,trace,music,request,addr,grant,transfer!=0,transfer==1,beat,underruns,,,,3'd4);
 task automatic issue(input integer x);begin data=x;store=1;@(negedge clk);store=0;end endtask
 initial begin
   repeat(4)@(negedge clk);reset=0;
   for(integer i=0;i<30;i=i+1)begin
     issue(1);repeat(10799)@(negedge clk);
     if(!sound.shot || !sound.busy || sound.fires!=i+1)$fatal(1,"shot length");
     repeat(1200)@(negedge clk);
     if(sound.shot || sound.busy || sound.pos!=1080 || sound.err)$fatal(1,"cadence");
     $display("t=%0dms event=%0d samples=%0d",i*100,sound.fires,sound.pos);
   end
   issue(2);repeat(4000)@(negedge clk);
   if(sound.remaining!=20)$fatal(1,"reload");
   issue(3);repeat(8000)@(negedge clk);if(sound.remaining!=20)$fatal(1,"pause");
   issue(4);repeat(80000)@(negedge clk);
   if(compares!=8400 || accepted!=32 || underruns || sound.remaining || sound.busy || sound.loads!=1)$fatal(1,"duration");
   issue(1);issue(6);repeat(4000)@(negedge clk);if(!sound.shot || !music[31])$fatal(1,"tail");
   issue(0);repeat(5)@(negedge clk);if(sound.play || music[31])$fatal(1,"exit");
   $display("PASS R1 30 complete shots, 21 chunks, 8400 identical samples/32 DMA bursts, pause, mix, stop");$finish;
 end
endmodule
