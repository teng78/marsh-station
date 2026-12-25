`timescale 1ns/1ps
// One open drain host. Device clocks the command and the low ACK bit.
// US is clocks per microsecond. The same filtered pair drives TX and RX.
module ps_host #(parameter US=50)(
 input clk,reset, input [1:0] straps, input fall,sd,sc,valid,bad,input [7:0] octet,
 input mouse_down,key_down,output inhibit,pull_data,mask_rx,stream,output reg [2:0] mode,output reg loss);
 localparam POWER=0,HOLD=1,START=2,SEND=3,BITACK=4,ACK=5,BAT=6,ID=7,ONLINE=8,QUIET=9,RETRY=10,REPORT=11;
 reg [3:0] state,n;
 reg [7:0] cmd;
 reg [26:0] timer;
 reg [1:0] tries;
 reg zero,mouse;
 assign inhibit=!reset && (state==HOLD || state==START);
 assign pull_data=!reset && (state==START || (state==SEND && zero));
 assign stream=state==ONLINE || state==REPORT;
 assign mask_rx=inhibit || state==SEND || state==BITACK;
 task automatic send(input [7:0] value);
 begin cmd<=value;timer<=0;state<=HOLD;end
 endtask
 task automatic disconnect;
 begin state<=QUIET;loss<=1;mode<=3;timer<=0;end
 endtask
 task automatic retry;
 begin
   if(tries==2 || mode!=0)disconnect();
   else begin state<=RETRY;timer<=0;tries<=tries+1'b1;end
 end
 endtask
 always @(posedge clk)begin
    loss<=0;
    if(reset)begin state<=POWER;mode<=0;timer<=0;tries<=0;mouse<=0;zero<=0;n<=0;cmd<=0;end
    else begin
       if(!(&timer))timer<=timer+1'b1;
       case(state)
        POWER:if(timer>=US*30000)begin
           timer<=0;
           case(straps)
            1:begin state<=ONLINE;mode<=1;end // passive Set 2 bridge
            2:begin mouse<=1;send(8'hf6);end
            3:begin state<=QUIET;mode<=3;end
            default:send(8'hff);
           endcase
        end
        RETRY:if(timer>=US*20000)send(cmd);
        HOLD:if(timer>=US*150)begin state<=START;timer<=0;end
        START:if(timer>=US*15)begin state<=SEND;timer<=0;n<=0;zero<=1;end
        SEND:if(fall)begin
            timer<=0;n<=n+1'b1;
            if(n<8)zero<=!cmd[n[2:0]];
            else if(n==8)zero<=^cmd;
            else begin state<=BITACK;zero<=0;end
        end else if(timer>=US*20000)retry();
        BITACK:if(fall)begin
            if(!sd)begin state<=ACK;timer<=0;end else retry();
        end else if(timer>=US*3000)retry();
        ACK:if(bad || timer>=US*40000)retry();
        else if(valid)begin
            timer<=0;
            if(cmd==8'hee && octet==8'hee)state<=ONLINE;
            else if(octet!=8'hfa)retry();
            else if(cmd==8'hff)state<=BAT;
            else if(cmd==8'hf6)send(8'hf4);
            else if(cmd==8'heb)begin state<=REPORT;n<=0;end
            else begin mode<=mouse?2:1;state<=ONLINE;end
        end
        BAT:if(bad || timer>=US*900000)retry();
        else if(valid)begin
            if(octet==8'haa)begin state<=ID;timer<=0;end else retry();
        end
        ID:if(bad)retry();
        else if(valid)begin
            if(octet==0)begin mouse<=1;send(8'hf6);end
            else disconnect(); // refuse extended IDs
        end else if(timer>=US*30000)begin mouse<=0;send(8'hf4);end
        ONLINE:begin
          if(bad || (mode==1 && valid && octet==8'haa))disconnect();
          else if(valid || fall || !(mouse_down || key_down))timer<=0;
          else if(timer>=US*300000 && mouse_down && mode==2 && sc && sd)send(8'heb);
          else if(timer>=US*1250000 && key_down && mode==1 && sc && sd)send(8'hee);
          else if(timer>=US*1500000)disconnect();
        end
        REPORT:if(bad || timer>=US*12000)disconnect();
          else if(valid)begin timer<=0;n<=n+1'b1;if(n==2)state<=ONLINE;end
        default:state<=QUIET;
       endcase
    end
 end
endmodule

// Saturating relative counts. A simultaneous read and packet retains the new
// delta in the next epoch. A held button at an owner boundary needs a break.
module mouse_acc #(parameter GAP=500000)(
 input clk,reset,enable,flush,take,valid,bad,input [7:0] octet,
 output reg [31:0] movement,output reg [6:0] buttons,output down);
 reg [7:0] header,lo;
 reg [1:0] part;
 reg [19:0] age;
 reg [2:0] held,ban,press;
 reg fault;
 reg signed [15:0] ax,ay;
 assign down=|held;
 wire signed [8:0] dx={header[4],lo},dy={header[5],octet};
 function automatic signed [15:0] sat(input signed [15:0] a,input signed [8:0] b);
    reg signed [16:0] t;
    begin t=a+b;sat=t>32767?16'h7fff:t< -32768?16'h8000:t[15:0];end
 endfunction
 wire expired=part!=0 && age>=GAP;
 wire broken=bad || expired || (valid && part==0 && !octet[3]);
 always @(posedge clk)begin
    if(reset || !enable)begin
       held<=0;ban<=0;press<=0;part<=0;age<=0;ax<=0;ay<=0;movement<=0;buttons<=0;fault<=0;
    end else begin
       if(take)begin
          movement<={ay,ax};buttons<={fault,held & ~ban,press};fault<=0;press<=0;ax<=0;ay<=0;
       end
       if(part!=0)age<=age+1'b1;
       if(valid)begin
          age<=0;
          case(part)
            0:begin header<=octet;part<=1;end
            1:begin lo<=octet;part<=2;end
            default:begin
              part<=0;
              held<=header[2:0];ban<=ban & header[2:0];
              press<=(take?3'b0:press)|(header[2:0] & ~held & ~ban);
              ax<=sat(take?16'sd0:ax,dx);ay<=sat(take?16'sd0:ay,dy);
            end
          endcase
       end
       if(broken || (valid && part==2 && |header[7:6]))begin
          part<=0;held<=0;ban<=7;fault<=1;press<=0;ax<=0;ay<=0;buttons<=0;movement<=0;
       end
       if(flush)begin
          ban<=held | ban | (part!=0?header[2:0]:(valid?octet[2:0]:3'b0));
          press<=0;ax<=0;ay<=0;buttons<=0;movement<=0;fault<=0;
       end
    end
 end
endmodule
