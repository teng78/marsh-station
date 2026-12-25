`timescale 1ns/1ps
module test_tb;
 bit clk,reset,win,loss,cancel,pause_cmd,resume_cmd;
 always #1 clk=~clk;
 wire playing,ew,done,step,request,muted;
 wire [7:0] pcm,loops;
 wire [18:0] pos;
 wire [31:0] source,bytes_read;
 wire [9:0] low,high;
 wire [15:0] under;
 reg [127:0] rom[0:10159];
 reg [7:0] target[0:324947];
 integer delay,count,base,checks,reads,holds;
 bit busy;
 wire grant=request && !busy;
 wire dv=busy && !delay;
 wire [127:0] beat=rom[base+count];
 end_track #(.CLOCK_HZ(72000)) dut(clk,reset,win,loss,cancel,1'b0,playing,ew,done,pos,loops,pcm,step,
    pause_cmd,resume_cmd,request,source,grant,dv,count==15,beat,under,bytes_read,low,high,muted);
 always @(posedge clk)begin
    if(reset)begin busy<=0;delay<=0;count<=0;checks<=0;reads<=0;end
    else begin
      if(grant)begin
         if(source[7:0]!=0 || source<32'h80a80000 || source>=32'h80aa7b00)$fatal(1,"bad DMA");
         if(ew!=(source<32'h80aa4800))$fatal(1,"track range");
         base<=(source-32'h80a80000)>>4;
         busy<=1;count<=0;delay<=200+(reads*73)%300;reads<=reads+1;
      end
      if(delay)delay<=delay-1;
      if(dv)begin
         if(count==15)busy<=0;else count<=count+1;
      end
      if(step)begin
         if(pcm!==target[pos+(ew?0:298848)])$fatal(1,"sample pos %d got %h want %h",pos,pcm,target[pos+(ew?0:298848)]);
         checks<=checks+1;
      end
      if(under)$fatal(1,"starved");
    end
 end
 initial begin
    $readmemh("boot/dma.hex",rom);$readmemh("boot/expect.hex",target);
    reset=1;repeat(3)@(negedge clk);reset=0;
    win=1;@(negedge clk);win=0;
    wait(dv);@(negedge clk);cancel=1;@(negedge clk);cancel=0;
    if(playing || pcm!==128 || dut.tag0 || dut.tag1)$fatal(1,"cancel");
    win=1;@(negedge clk);win=0;
    wait(pos==2034);@(negedge clk);pause_cmd=1;@(negedge clk);pause_cmd=0;holds=pos;
    repeat(5000)@(negedge clk);if(pos!=holds || !muted)$fatal(1,"pause");
    resume_cmd=1;@(negedge clk);resume_cmd=0;
    wait(loops==1 && pos==585);
    $display("WIN checks %d fifo low=%d high=%d bytes=%d under=%d loop=%d",checks,low,high,bytes_read,under,loops);
    if(checks!=299433 || low<190 || high!=512)$fatal(1,"stream");
    @(negedge clk);loss=1;@(negedge clk);loss=0;
    wait(done);repeat(200)@(negedge clk);
    if(playing || pcm!==128 || checks!=325533)$fatal(1,"one shot");
    $display("LOSS checks %d low=%d high=%d bytes=%d under=%d",checks,low,high,bytes_read,under);
    $display("PASS R2 PCM bit comparison, stop while response outstanding, pause, restart, loop and fade");$finish;
 end
 initial #9800000 $fatal(1,"timeout");
endmodule
