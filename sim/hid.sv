`timescale 1ns/1ps
module test_tb;
 reg clk=0,reset=1,c=0,d=0,take=0,flush=0;
 reg [1:0] straps=0;
 always #10 clk=~clk;
 tri1 ck,dt;
 wire pc,pd,mask,fall,sd,sc,st,loss,valid,bad,down;
 wire [2:0] mode;
 wire [7:0] b;
 assign ck=pc?1'b0:1'bz;assign dt=pd?1'b0:1'bz;
 assign ck=c?1'b0:1'bz;assign dt=d?1'b0:1'bz;
 keyboard_rx r(clk,reset,ck,dt,b,valid,bad,mask,fall,sd,sc);
 ps_host #(.US(1)) h(clk,reset,straps,fall,sd,sc,valid,bad,b,down,1'b0,pc,pd,mask,st,mode,loss);
 wire [31:0] mv;
 wire [6:0] keys;
 mouse_acc #(.GAP(6000)) m(clk,reset,mode==2,flush,take,valid && st,bad,b,mv,keys,down);
 wire [7:0] ascii;
 wire kval,kerr;
 keyboard_ascii k(clk,reset,b,valid && mode==1 && st,bad,ascii,kval,kerr);
 integer count=0;
 always @(posedge clk)begin
    if(kval)begin if(mode!=1 || ascii!="a")$fatal(1,"leak"); count=count+1;end
    if(ck===1'bx || dt===1'bx)$fatal(1,"drive conflict");
 end
 task pause_n(input integer n);repeat(n)@(negedge clk);endtask
 task pulse;begin c=1;pause_n(30);c=0;pause_n(30);end endtask
 task dev(input [7:0] value);
    reg [10:0] bits;
    begin bits={1'b1,~^value,value,1'b0};
    for(integer i=0;i<11;i=i+1)begin d=!bits[i];pulse();end d=0;pause_n(40);end
 endtask
 task host(input [7:0] value);
    reg [9:0] bits;
    begin wait(pc);wait(!pc);pause_n(30);
    if(dt!==0)$fatal(1,"no start");
    pulse();
    for(integer i=0;i<10;i=i+1)begin bits[i]=dt;if(i<9)pulse();end
    if(bits!=={1'b1,~^value,value})$fatal(1,"TX %h vs %h",bits,value);
    d=1;pulse();d=0;pause_n(60);dev(8'hfa);
    $display("wire ACK %h",value);end
 endtask
 task init;begin reset=1;pause_n(10);reset=0;host(255);dev(170);end endtask
 task pkt(input [7:0] a,x,y);begin dev(a);dev(x);dev(y);end endtask
 task snap;begin take=1;pause_n(1);take=0;pause_n(1);end endtask
 initial begin
   init();dev(0);host('hf6);host('hf4);
   if(mode!=2)$fatal(1,"mouse");
   pkt('h29,127,0);snap();
   if(mv!==32'hff00007f || keys!==9)$fatal(1,"sign %h %h",mv,keys);
   flush=1;pause_n(1);flush=0;pkt('h19,255,12);snap();
   if(mv!==32'h000cffff || keys!==0)$fatal(1,"rearm");
   pkt(8,0,0);pkt(9,0,0);snap();if(keys!=9)$fatal(1,"edge");
   pkt('h49,4,5);snap();if(!keys[6] || down || mv)$fatal(1,"overflow");
   dev(0);snap();if(!keys[6])$fatal(1,"sync");
   dev(8);pause_n(6200);snap();if(!keys[6])$fatal(1,"timeout");
   for(integer j=0;j<132;j=j+1)begin pkt('h28,255,0);pause_n(5900);end
   snap();if(mv!==32'h80007fff)$fatal(1,"sat %h",mv);
   pkt(9,0,0);host('heb);pkt(9,0,0);snap();if(!down)$fatal(1,"poll");
   pause_n(330000);if(mode!=3 || down || pc || pd)$fatal(1,"disconnect");
   init();host('hf4);dev('h1c);dev('hf0);dev('h1c);
   if(mode!=1 || count!=1)$fatal(1,"keyboard");
   reset=1;pause_n(12);reset=0;pause_n(150000);
   if(mode!=3 || pc || pd)$fatal(1,"unplugged");
   $display("PASS R1-B open drain sign -256 saturation 125Hz BAT ACK EB disconnect quiet reset Set2");$finish;
 end
 initial begin #90000000;$fatal(1,"watchdog state %d",h.state);end
endmodule
