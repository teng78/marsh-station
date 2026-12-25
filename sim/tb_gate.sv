`timescale 1ns/1ps
module tb_gate;
 reg clk=0,reset=1,store=0;
 always #10 clk=!clk;
 reg [31:0] addr=0,din=0;
 reg [3:0] mask=15;
 wire [31:0] dout,ro;
 wire cs,sck,mosi,so,spare,rcs,rsck,rmo;
 s2_mmio #(.AUTH(1),.PROG_POLLS(4)) d(clk,reset,store,mask,addr,din,dout,cs,sck,mosi,so,spare);
 s2_mmio r(clk,reset,store,mask,addr,din,ro,rcs,rsck,rmo,1'b1,);
 nor_model m(cs,sck,mosi,so);
 always @(negedge rcs) $fatal(1,"read-only build accepted writer access");
 task automatic wr(input [11:0] a,input [31:0] v);
   begin @(negedge clk);addr='h700000+a;din=v;store=1;@(negedge clk);store=0;addr='h700004;#1;end
 endtask
 task automatic restart;
    begin reset=1;repeat(10)@(negedge clk);reset=0;repeat(100)@(negedge clk);
    if(!cs || sck)$fatal(1,"reset");end
 endtask
 task automatic arm;
    begin wr(16,32'h5332a65c);end
 endtask
 task automatic pp;
    integer i;begin arm();for(i=0;i<256;i++)wr('h800+4*i,i^8'h56);wr(20,32'hac5103ff);end
 endtask
 task automatic expect_rc(input integer v);
    begin wait(!d.busy);@(negedge clk);
      if(d.reason!=v || d.good!=(v==0) || d.locked!=(v!=0))$fatal(1,"expected %d got %h",v,dout);
      if(v)begin wr(16,32'h5332a65c);if(d.arm)$fatal(1,"fault lockout");end
    end
 endtask
 integer j,initial_count;
 initial begin
    restart();
    wr(20,32'hac520000);if(!dout[2])$fatal(1,"unarmed");
    arm();wr(20,32'hac510000);if(!dout[2])$fatal(1,"short page");
    arm();wr('h808,1);if(!dout[2])$fatal(1,"wrong index");
    arm();wr(20,32'hac520001);if(!dout[2])$fatal(1,"sector");
    arm();wr(20,32'hac520400);if(!dout[2])$fatal(1,"slot 2");
    arm();wr(20,32'hac510400);if(!dout[2])$fatal(1,"page");
    arm();mask=1;wr(20,32'hac520000);mask=15;if(!dout[2])$fatal(1,"partial store");
    for(j=0;j<1024;j++)begin
       arm();wr(20,32'hac530000+j);if(!dout[2])$fatal(1,"reserved");
    end
    m.sr=4;pp();expect_rc(3);m.sr=0;restart();
    m.id=24'hc00000;pp();expect_rc(4);m.id=24'h012018;restart();
    m.cr=0;pp();expect_rc(5);m.cr=2;restart();
    m.bank=128;pp();expect_rc(6);m.bank=0;restart();
    m.dyb=0;pp();expect_rc(7);m.dyb=255;restart();
    m.ppb=0;pp();expect_rc(8);m.ppb=255;restart();
    m.mem['h3ff87]=0;pp();expect_rc(9);m.mem['h3ff87]=255;restart();
    if(m.enables)$fatal(1,"early WREN");
    m.allowed=1;m.no_wel=1;pp();expect_rc(10);m.no_wel=0;restart();
    m.error_bits='h40;pp();expect_rc(11);m.error_bits=0;m.sr=0;restart();
    m.stuck=1;arm();wr(20,32'hac520300);
    // Erase uses a distinct longer bound. Truncate this injection only.
    wait(d.phase==12);force d.polls=2399;expect_rc(12);release d.polls;
    m.stuck=0;m.sr=0;m.busy_reads=0;restart();
    m.bad_erase=1;arm();wr(20,32'hac520300);expect_rc(14);m.bad_erase=0;restart();
    m.error_bits='h20;arm();wr(20,32'hac520300);expect_rc(11);m.error_bits=0;m.sr=0;restart();
    arm();wr(20,32'hac520300);expect_rc(0);
    pp();expect_rc(0);
    for(j=0;j<256;j++)if(m.mem['h3ff00+j]!=(j^'h56))$fatal(1,"TX buffer");
    if(m.touched!=8)$fatal(1,"out of scope");
    pp();expect_rc(9);restart();
    initial_count=m.enables;pp();wait(!cs);wr(20,32'hac520000);if(!d.reject)$fatal(1,"busy accepted");
    @(negedge clk);reset=1;repeat(5)@(negedge clk);
    if(!cs || sck || m.enables!=initial_count)$fatal(1,"abort");
    $display("PASS gate locked build, exact op, page, sector, auth, protection, WEL, P_ERR, E_ERR, WIP timeout, full blank scan, reset");
    $finish;
 end
 initial begin repeat(12000000)@(negedge clk);$fatal(1,"timeout");end
endmodule
