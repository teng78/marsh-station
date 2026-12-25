`timescale 1ns/1ps
`include "mmio.vh"
// Authorization is a synthesis constant. The default build cannot assert writer.go.
module s2_mmio #(parameter AUTH=0, parameter ERASE_POLLS=2400, parameter PROG_POLLS=64)
(input clk,reset,store,input [3:0] strb,input [31:0] addr,din,
 output reg [31:0] dout,output cs,sck,mosi,input miso,output reg servicing);
 wire selected=addr[31:12]==`S2_BASE;
 wire write=selected && store;
 wire [11:0] off=addr[11:0];
 reg [7:0] tx[0:255];
 reg [8:0] count;
 reg arm,good,reject,locked;
 reg [7:0] reason,sr;
 reg [4:0] phase;
 reg [11:0] polls;
 reg [15:0] target;
 reg slot,erase;
 reg [8:0] pg;
 reg rgo,abort,send;
 reg [1:0] op;
 reg [2:0] kind;
 reg [15:0] rp;
 wire [7:0] data,idx;
 wire rbusy,rdone,rerr,blank,rcs,rsck,rmosi;
 wire [23:0] first;
 wire [31:0] crc;
 wire wdone,wcs,wsck,wmosi;
 reg [15:0] guard;
 localparam IDLE=0,DIRECT=1,SR=2,ID=3,CR=4,BANK=5,DYB=6,PPB=7,BLANK=8,
            WREN=9,WEL=10,ISSUE=11,WIP=12,CHECK=13;
 wire busy=phase!=IDLE || rbusy || rgo || abort || !wcs;
 wire [7:0] status_byte=first[23:16];
 wire [15:0] sector={target[15:8],8'd0};
 wire [7:0] bank=din[9] ? (din[8]?8'hfd:8'hfc) : (din[8]?8'hfb:8'hfa);
 wire [15:0] requested={bank,din[7:0]};
 reader io(clk,reset || abort,rgo,kind,rp,off[9:2],data,rbusy,rdone,rerr,crc,blank,first,rcs,rsck,rmosi,miso);
 write_wire wire0(clk,reset,send && AUTH!=0 && !locked,op,slot,pg,idx,tx[idx],wcs,wsck,wmosi,wdone);
 assign cs=rcs && wcs;
 assign sck=rsck || wsck;
 assign mosi=wcs?rmosi:wmosi;
 reg [31:0] gap,peak,elapsed;
 always @(posedge clk)begin
    if(reset)begin servicing<=0;gap<=0;peak<=0;elapsed<=0;end
    else begin
      if(servicing)begin
         gap<=gap+1;elapsed<=elapsed+1;
         if(gap>peak)peak<=gap;
      end
      if(write && strb==15 && off==`S2_SERVICE)begin
        gap<=0;
        if(din==1)begin servicing<=1;peak<=0;elapsed<=0;end
        if(!din)servicing<=0;
      end
    end
 end
 task readstart(input [2:0] cmd,input [15:0] p,input [4:0] to);
    begin rgo<=1;kind<=cmd;rp<=p;phase<=to;guard<=0;end
 endtask
 task fault(input [7:0] code);
    begin good<=0;locked<=1;reason<=code;arm<=0;phase<=IDLE;end
 endtask
 task complete_ok;
    begin phase<=IDLE;good<=1;end
 endtask
 task deny;
    begin reject<=1;arm<=0;count<=0;end
 endtask
 task writestart(input [1:0] code,input [4:0] to);
    begin op<=code;send<=1;phase<=to;guard<=0;end
 endtask
 always @(posedge clk)begin
   rgo<=0;send<=0;abort<=0;
   if(reset)begin
      arm<=0;count<=0;phase<=IDLE;guard<=0;polls<=0;
      good<=0;reject<=0;locked<=0;reason<=0;sr<=0;op<=0;
      kind<=0;rp<=0;slot<=0;pg<=0;erase<=0;target<=0;
   end else begin
      if(phase!=IDLE)guard<=guard+1;
      if(phase!=IDLE && &guard)begin abort<=1;fault(1);end
      else if(phase!=IDLE && rdone)begin
         if(kind==1)sr<=status_byte;
         if(rerr)fault(2);
         else case(phase)
           DIRECT:complete_ok();
           SR:if(status_byte!=0)fault(3);else readstart(0,0,ID);
           ID:if(first!=24'h012018)fault(4);else readstart(4,0,CR);
           CR:if(status_byte!=8'h02)fault(5);else readstart(5,0,BANK);
           BANK:if(status_byte!=0)fault(6);else readstart(6,sector,DYB);
           DYB:if(status_byte!=255)fault(7);else readstart(7,sector,PPB);
           PPB:if(status_byte!=255)fault(8);
               else if(erase)writestart(1,WREN);
               else readstart(3,target,BLANK);
           BLANK:if(!blank)fault(9);else writestart(1,WREN);
           WEL:if(status_byte!=8'h02)fault(10);else writestart(erase?2:3,ISSUE);
           WIP:begin
              if(|status_byte[7:2])fault(11);
              else if(status_byte[0])begin
                 if(polls>=(erase?ERASE_POLLS:PROG_POLLS)-1)fault(12);
                 else begin polls<=polls+1;readstart(1,0,WIP);end
              end else if(status_byte[1])fault(13);
              else if(erase)readstart(3,sector,CHECK);
              else complete_ok();
           end
           CHECK:if(!blank)fault(14);
                 else if(&rp[7:0])complete_ok();
                 else readstart(3,rp+1'b1,CHECK);
           default:fault(15);
         endcase
      end else if(wdone)begin
        if(phase==WREN)readstart(1,0,WEL);
        else if(phase==ISSUE)readstart(1,0,WIP);
        else fault(16);
      end
      if(write && off!=`S2_SERVICE && off!=`S2_TRACE)begin
         if(strb!=15)deny();
         else if(off==`S2_CONTROL && din==32'h80000000 && (phase==DIRECT || phase==IDLE))begin
            abort<=1;phase<=IDLE;arm<=0;good<=0;reject<=0;
         end else if(busy || locked)deny();
         else if(off==`S2_CONTROL && din[31:19]==0)begin
            arm<=0;good<=0;reject<=0;readstart(din[18:16],din[15:0],DIRECT);
         end else if(AUTH!=0 && off==`S2_ARM && din==32'h5332a65c)begin
            good<=0;arm<=1;count<=0;reject<=0;
         end else if(AUTH!=0 && arm && (off&12'hc03)==`S2_TX && count<256 &&
                     {1'b0,off[9:2]}==count && din[31:8]==0)begin
            tx[off[9:2]]<=din[7:0];count<=count+1;
         end else if(AUTH!=0 && arm && off==`S2_ACTION &&
                (((din&32'hfffffc00)==32'hac510000 && count==256) ||
                 ((din&32'hfffffcff)==32'hac520000 && count==0)))begin
            arm<=0;polls<=0;target<=requested;slot<=din[9];pg<=din[8:0];
            erase<=din[17];good<=0;readstart(1,0,SR);
         end else deny();
      end
   end
 end
 always @*begin
   dout=0;
   if(selected)begin
     if(off==`S2_STATUS)dout={8'b0,sr,reason,4'b0,locked,reject,good,busy};
     if(off==`S2_PEAK)dout=peak;
     if(off==`S2_ELAPSED)dout=elapsed;
     if(good && !busy)begin
       if(off==`S2_CRC)dout=crc;
       if((off&12'hc03)==`S2_DATA)dout={24'b0,data};
     end
   end
 end
endmodule
