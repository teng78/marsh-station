`timescale 1ns/1ps
// USB UART at 2 Mbaud, 50 MHz. D5 op key ~op ~key. Key bit 7 is Set 2 E0.
// The wire protocol exposes no memory, programming or reset operations.
module remote_keys #(parameter TIMEOUT=33554431)(input clk,reset,rx,
 output [7:0] scan,output strobe,output packet,output [7:0] op,key,output expired);
 (* ASYNC_REG="TRUE",SHREG_EXTRACT="NO" *) reg [1:0] rx_sync=3;
 always @(posedge clk) rx_sync<={rx_sync[0],rx};
 reg [3:0] bit_no;
 reg [4:0] ticks;
 reg [7:0] byte_in;
 reg byte_valid;
 always @(posedge clk)begin
    byte_valid<=0;
    if(reset)bit_no<=0;
    else if(bit_no==0)begin
       if(!rx_sync[1])begin bit_no<=1;ticks<=12;end
    end else if(ticks!=0)ticks<=ticks-1'b1;
    else begin
       ticks<=24;
       if(bit_no==1)bit_no<=rx_sync[1]?0:2;
       else if(bit_no==10)begin byte_valid<=rx_sync[1];bit_no<=0;end
       else begin byte_in<={rx_sync[1],byte_in[7:1]};bit_no<=bit_no+1'b1;end
    end
 end

 reg [31:0] prev;
 reg [24:0] age;
 reg [255:0] target,held;
 assign op=prev[23:16];assign key=prev[15:8];assign expired=age==TIMEOUT;
 assign packet=byte_valid && prev[31:24]==8'hd5 && op==~prev[7:0] && key==~byte_in &&
             op>=8'h31 && op<=8'h38;
 always @(posedge clk)begin
    if(reset)begin prev<=0;age<=0;target<=0;end
    else begin
       if(byte_valid)prev<={prev[23:0],byte_in};
       if(packet)begin
          prev<=0; age<=0;
          if(op==8'h34 || op==8'h35 || op==8'h37)target<=0;
          else if(op==8'h31 || op==8'h32)target[key]<=op==8'h31;
       end else if(age==TIMEOUT)begin target<=0;end
       else age<=age+1'b1;
    end
 end

 // Scan through all keys in 5.12 us when idle. Serialize complete prefixes,
 // including a break for every remaining held key on focus or link loss.
 reg [7:0] idx;
 reg [23:0] bytes;
 reg [1:0] left;
 reg [2:0] gap;
 wire [7:0] base={1'b0,idx[6:0]};
 assign scan=bytes[7:0];
 assign strobe=left!=0 && gap==0;
 always @(posedge clk)begin
   if(reset)begin held<=0;idx<=0;left<=0;gap<=0;bytes<=0;end
   else if(gap!=0)gap<=gap-1'b1;
   else if(left!=0)begin bytes<=bytes>>8;left<=left-1'b1;gap<=7;end
   else begin
      idx<=idx+1'b1;
      if(held[idx]!=target[idx])begin
         held[idx]<=target[idx];
         case({idx[7],target[idx]})
           2'b00:begin bytes<={8'b0,base,8'hf0};left<=2;end
           2'b01:begin bytes<={16'b0,base};left<=1;end
           2'b10:begin bytes<={base,16'hf0e0};left<=3;end
           2'b11:begin bytes<={8'b0,base,8'he0};left<=2;end
         endcase
      end
   end
 end
endmodule
