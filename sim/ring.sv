`timescale 1ns/1ps
`include "image.vh"
module test_tb;
 bit clk,stb,ack,ret;
 reg reset=1;
 always #10 clk=~clk;
 reg [11:0] off;
 reg [31:0] data;
 wire [31:0] status;
 wire req,take,active,busy,page;
 wire [7:0] dma;
 wire [4:0] dim;
 wire [180:0] cmd;
 reg [130:0] reply;
 gfx_device g(clk,reset,1'b0,1'b0,15'd0,dma,busy,dim,page,stb,4'hf,off,data,status,
     active,req,ack,cmd,ret,take,reply);
 task automatic store(input integer p,input integer q);
   begin @(negedge clk);stb=1;off=p;data=q;@(negedge clk);stb=0;off=0;#1;end
 endtask
 reg [31:0] flat[0:(`IMAGE_SIZE/4)-1];
 integer n,k,r,i,j,p,bursts,ticks,wd,x,y,f;
 initial begin
    $readmemh("boot/image.hex",flat);
    $readmemh("rtl/sprites.hex",g.sprites);
    repeat(8)@(negedge clk);reset=0;store(44,'h41525431);
    f=$fopen("pixels.txt","w");
    for(p=0;p<6;p=p+1)begin
      x=p==0?0:p==1?1023:p==2?512:p==3?128:p==4?256:768;
      y=p==1?118:p==2?458:288;
      store(4,(y<<16)+x);store(16,9);bursts=0;ticks=0;
      while(active)begin
        if(req)begin
          if(cmd[180:176]!==15 || cmd[175:144]<'h80a08000 || cmd[175:144]>='h80a50000 || |cmd[151:144])$fatal(1,"bounds");
          r=(cmd[175:144]-'h80a08000+`PREFIX)/4;
          repeat(bursts%7)@(negedge clk);
          ack=1;@(negedge clk);ack=0;bursts=bursts+1;
          for(n=0;n<16;n=n+1)begin
            repeat(n%3)@(negedge clk);
            if(!take)$fatal(1,"back pressure");
            ret=1;reply={n==15,2'b0,flat[r+3],flat[r+2],flat[r+1],flat[r]};
            @(negedge clk);ret=0;r=r+4;
          end
        end
        @(negedge clk);
      end
      if(bursts!=240 || status[2] || !status[1])$fatal(1,"finish");
      $fwrite(f,"%d %d ",x,y);
      for(i=0;i<19200;i=i+1)$fwrite(f,"%02x",g.canvas[i]);
      $fwrite(f,"\n");
      $display("POSE %d %d, DDR bursts %d",x,y,bursts);
    end
    for(k=0;k<6;k=k+1)begin
       wd=k==1?10:k==2?18:16;
       x=k==0?-5:k==1?155:k*21;y=k==2?-6:k==3?110:57;
       store(4,((y&65535)<<16)+(x&65535));store(8,(wd<<16)+wd);
       store(12,(k<<24)|'hff0000|((k&1)<<8)|((2048+wd/2)/wd));store(16,10);
       wait(!g.busy);@(negedge clk);
       if(status[2])$fatal(1,"bird");
    end
    $fwrite(f,"0 0 ");
    for(i=0;i<19200;i=i+1)$fwrite(f,"%02x",g.canvas[i]);
    $fwrite(f,"\n0 0 ");
    for(k=0;k<3;k=k+1)begin
       wd=k==0?18:k==1?16:10;
       x=65+k*7;y=32+k*2;
       store(4,(y<<16)+x);store(8,(wd<<16)+wd);
       store(12,((k==0?2:k==1?4:1)<<24)|'hff0000|((k&1)<<8)|((2048+wd/2)/wd));
       store(16,10);wait(!g.busy);@(negedge clk);
    end
    for(i=0;i<19200;i=i+1)$fwrite(f,"%02x",g.canvas[i]);
    $fclose(f);
    store(4,0);store(16,9);if(!status[2] || req)$fatal(1,"bad pitch");
    $display("PASS R1 6 views / 1440 legal DDR bursts / six clipped sprites. Compare pixels.txt separately");$finish;
 end
 initial #12000000 $fatal(1,"watchdog");
endmodule
