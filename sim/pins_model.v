`timescale 1ns/1ps
// CCLK observation pad in simulation. Same OE logic as pins.v.
module pins(input ss,sck,mosi,output miso,output QSPI_CSN,inout [3:0] QSPI_DQ,output [2:0] feedback);
 assign QSPI_CSN=ss;
 assign QSPI_DQ[0]=ss?1'bz:mosi;
 assign QSPI_DQ[3:1]=3'bzzz;
 assign feedback={QSPI_DQ[3:2],QSPI_DQ[0]};
 assign miso=QSPI_DQ[1];
endmodule
