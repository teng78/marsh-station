`timescale 1ns/1ps
module test_tb;
 bit sys,clk,pix,resetn;
 bit rx=1;
 tri1 psck,psdt;
 wire [3:0] dq;
 bit [1:0] straps=3;
 always #10 sys=~sys;
 always #6.154 clk=~clk;
 always #12.5 pix=~pix;
 h13_system dut(.clk(clk),.sys(sys),.pix(pix),.resetn(resetn),.px_ok(1'b1),.calibrated(1'b0),
    .SW2(1'b0),.BTNU(1'b0),.BTND(1'b0),.BTNR(1'b0),.ACL_MISO(1'b0),.PS2_CLK(psck),.PS2_DATA(psdt),.UART_TXD_IN(rx),.HID_SW(straps),.QSPI_DQ(dq));
 task idle(input integer n);repeat(n)@(negedge sys);endtask
 task uart(input [7:0] b);
   begin rx=0;idle(25);for(integer j=0;j<8;j=j+1)begin rx=b[j];idle(25);end rx=1;idle(25);end
 endtask
 task packet(input [7:0] op,input [7:0] code);
   begin uart('hd5);uart(op);uart(code);uart(~op);uart(~code);idle(500);end
 endtask
 task boot(input [1:0] sw);
   begin straps=sw;resetn=0;idle(20);resetn=1;idle(30);dut.host0.timer=1500000;idle(15);end
 endtask
 integer scans=0;
 always @(posedge sys)if(dut.raw_valid)scans=scans+1;
 initial begin
    boot(3);if(dut.hid!=3)$fatal(1,"test strap");
    packet(54,9);packet(54,2);packet(54,0);
    if(dut.mouse_down || scans)$fatal(1,"unselected device");
    packet(49,41);if(scans!=1 || dut.hid!=4)$fatal(1,"key select %d",scans);
    packet(50,41);if(scans!=3)$fatal(1,"key break");
    packet(54,9);packet(54,2);packet(54,0);if(dut.mouse_down)$fatal(1,"cross mouse");
    packet(53,0);packet(49,41);packet(50,41);if(scans!=3 || dut.hid!=5)$fatal(1,"cross keyboard");
    packet(54,9);packet(54,2);packet(54,0);
    if(!dut.mouse_down || dut.pointer.ax!=2)$fatal(1,"motion");
    packet(52,0);if(dut.mouse_down || dut.pointer.ax)$fatal(1,"focus loss");
    boot(1);packet(53,0);packet(49,41);packet(54,9);
    if(dut.hid!=1 || scans!=3 || dut.mouse_down)$fatal(1,"physical override");
    force dut.sealed=1;packet(55,167);
    if(dut.hid!=1 || dut.usb_boot)$fatal(1,"sealed test switch");
    release dut.sealed;
    boot(1);packet(55,167);dut.host0.timer=1500000;idle(15);
    if(!dut.usb_boot || dut.physical!=3)$fatal(1,"test strap at boot");
    packet(55,0);packet(56,31);
    if(dut.aperture!=31 || dut.hid!=4)$fatal(1,"diagnostic aperture");
    packet(56,0);boot(1);
    if(dut.aperture!=0 || dut.usb_boot || dut.hid!=1)$fatal(1,"reset diagnostic");
    $display("PASS R2 UART bit-level exclusivity, make/break, mouse hold, focus loss, keyboard strap");$finish;
 end
 initial #3000000 $fatal(1,"watchdog");
endmodule
