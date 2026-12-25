`timescale 1ns/1ps
module pins(input ss,sck,mosi,output miso,output QSPI_CSN,inout [3:0] QSPI_DQ,output [2:0] feedback);
 assign QSPI_CSN=ss;
 IOBUF d0(.I(mosi),.O(feedback[0]),.T(ss),.IO(QSPI_DQ[0]));
 IOBUF d1(.I(1'b0),.O(miso),.T(1'b1),.IO(QSPI_DQ[1]));
 IOBUF d2(.I(1'b1),.O(feedback[1]),.T(1'b1),.IO(QSPI_DQ[2]));
 IOBUF d3(.I(1'b1),.O(feedback[2]),.T(1'b1),.IO(QSPI_DQ[3]));
 STARTUPE2 #(.PROG_USR("FALSE"),.SIM_CCLK_FREQ(0.0)) startup(
   .CFGCLK(),.CFGMCLK(),.EOS(),.PREQ(),.CLK(1'b0),.GSR(1'b0),.GTS(1'b0),
   .KEYCLEARB(1'b1),.PACK(1'b0),.USRCCLKO(sck),.USRCCLKTS(1'b0),
   .USRDONEO(1'b1),.USRDONETS(1'b1));
endmodule
