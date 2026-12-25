`timescale 1ns/1ps
module test_tb;
 bit pix,rstn,ticket_valid,accept,valid;
 always #5 pix=~pix;
 reg [130:0] reply;
 wire [3:0] r,g,b;
 wire [180:0] cmd;
 wire [95:0] stats;
 wire tx,pop,req,take,report,hs,vs;
 scanout video(pix,rstn,ticket_valid,6'h30,pop,req,accept,cmd,valid,take,reply,
      report,stats,1'b1,1'b0,50'd0,1'b0,208'd0,tx,r,g,b,hs,vs);
 task automatic start;
    begin
      valid=0;accept=0;rstn=0;ticket_valid=0;repeat(5)@(negedge pix);
      rstn=1;ticket_valid=1;repeat(4)@(negedge pix);
      if(video.front || pop)$fatal(1,"early flip");
      video.h=0;video.v=600;@(negedge pix);ticket_valid=0;
      if(!video.front || !video.active || video.error)$fatal(1,"bad vblank");
      video.v=627;video.h=0;
      wait(req);@(negedge pix);
      repeat(4)begin
        if(!req || cmd[179:176]!=15 || cmd[175:144]!=32'h80900000)$fatal(1,"unstable request");
        @(negedge pix);
      end
    end
 endtask
 integer addr,pkt,n,i,j,t,checks;
 reg [11:0] expected;
 function automatic [11:0] pattern(input integer px);
    pattern=((px*13)^(px>>3))&4095;
 endfunction
 initial begin
   start();
   wait(video.under!=0);@(negedge pix);
   if(!video.error)$fatal(1,"missing underrun");
   start();accept=1;@(negedge pix);accept=0;
   valid=1;reply={1'b1,2'b10,128'd0};@(negedge pix);
   if(!video.error)$fatal(1,"RRESP");
   start();accept=1;@(negedge pix);accept=0;
   valid=1;reply={1'b1,2'b00,128'd0};@(negedge pix);
   if(!video.error)$fatal(1,"early last");
   start();addr=0;pkt=0;checks=0;
   fork
     begin
       while(addr<960000)begin
         wait(req);@(negedge pix);
         if(cmd[180] || cmd[175:144]!==32'h80900000+addr || cmd[147:144]!=0)$fatal(1,"misaddress");
         n=cmd[179:176]+1;
         if(cmd[155:144]+n*16>4096)$fatal(1,"4k");
         accept=1;@(negedge pix);accept=0;pkt++;
         repeat(9)@(negedge pix);
         for(i=0;i<n;i++)begin
             reply[130:128]={i==n-1,2'b0};
             for(j=0;j<8;j++)reply[16*j+:16]={4'b0,pattern(addr/2+j)};
             valid=1;if(!take)$fatal(1,"no sink");@(negedge pix);
             valid=0;addr+=16;
             if(i%4==1)@(negedge pix);
         end
       end
     end
     begin
       wait(video.v==0);
       while(video.v<600)begin
         @(negedge pix);
         if(video.h>=2 && video.h<802)begin
            expected=pattern(video.v*800+video.h-2);
            if({r,g,b}!==expected)$fatal(1,"RGB at %d %d got %h expected %h",video.h-2,video.v,{r,g,b},expected);
            checks++;
         end
       end
     end
   join
   if(checks!=480000 || video.error || video.under || addr!=960000)$fatal(1,"check");
   $display("PASS R2 native VGA matched %d pixels reads=%d peak=%d. VBlank, 4k, isolated RRESP / RLAST / underrun",checks,pkt,video.worst);$finish;
 end
 initial #9000000 $fatal(1,"timeout");
endmodule
