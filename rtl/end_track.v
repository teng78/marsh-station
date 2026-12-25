`timescale 1ns/1ps
`include "audio_map.vh"
// DDR IMA stream. Two tagged 256-byte buffers. Stale completions are drained by the shared DMA.
module end_track #(parameter CLOCK_HZ=50000000)(
 input clk,reset,start_win,start_loss,cancel,ack,
 output reg playing,win,done,output reg [18:0] pos,output reg [7:0] loops,
 output [7:0] pcm,output step,
 input pause_cmd,resume_cmd,output request,output [31:0] source,input grant,dv,last,input [127:0] beat,
 output reg [15:0] underruns,output reg [31:0] bytes_read,output reg [9:0] low_mark,high_mark,output muted);
 reg pending,primed,paused;
 reg [25:0] phase;
 wire [26:0] sum=phase+`A_END_RATE;
 wire [18:0] length=win?`A_WIN_LEN:`A_LOSS_LEN;
 assign step=playing && primed && !paused && !pause_cmd && sum>=CLOCK_HZ && !cancel && !start_win && !start_loss;
 reg [18:0] ahead;
 reg [127:0] fifo[0:31];
 reg [10:0] tag0,tag1;
 reg [3:0] lane;
 reg [9:0] loading;
 reg bank;
 wire [9:0] block=ahead[18:9];
 wire [9:0] following=(block==((length-1)>>9))?0:block+1'b1;
 wire here=(bank?tag1:tag0)=={1'b1,block};
 wire near_ok=(bank?tag0:tag1)=={1'b1,following};
 wire [9:0] next_block=here?following:block;
 wire [9:0] level=here?(near_ok?10'd512:10'd256)-{2'b0,ahead[8:1]}:0;
 wire stop=reset || cancel || start_win || start_loss;
 assign request=playing && !stop && !pending && !(here && near_ok);
 assign source=(win?32'h80a80000:32'h80aa4800)+{next_block,8'b0};
 assign muted=!primed || paused || !playing;
 reg write_bank;
 reg [127:0] packet;
 reg [7:0] octet;
 wire [3:0] nibble=ahead[0]?octet[7:4]:octet[3:0];
 always @(posedge clk)begin
    packet<=fifo[{bank,ahead[8:5]}];octet<=packet[ahead[4:1]*8+:8];
    if(pending && dv)fifo[{write_bank,lane}]<=beat;
    if(stop)begin
       pending<=0;primed<=0;tag0<=0;tag1<=0;bank<=0;paused<=0;lane<=0;
       if(reset || start_win || start_loss)begin
         underruns<=0;bytes_read<=0;low_mark<=1023;high_mark<=0;
       end
    end else if(playing)begin
       if(pause_cmd)paused<=1;else if(resume_cmd)paused<=0;
       if(request && grant)begin
          pending<=1;lane<=0;loading<=next_block;write_bank<=bank^here;
          if(bank^here)tag1<=0;else tag0<=0;
       end
       if(dv && pending)begin
          lane<=lane+1'b1;bytes_read<=bytes_read+16;
          if(last)begin
             if(write_bank)tag1<={1'b1,loading};else tag0<={1'b1,loading};
             pending<=0;
          end
       end
       if(here && near_ok)primed<=1;
       if(primed)begin
          if(level<low_mark)low_mark<=level;
          if(level>high_mark)high_mark<=level;
       end
       if(step)begin
          if(!here)underruns<=underruns+1'b1;
          if(pos==length-1 && win)bank<=!bank;
          else if(ahead<length && &ahead[8:0])bank<=!bank;
       end
    end
 end
 (* rom_style="distributed" *) reg [15:0] scale[0:88];
 initial $readmemh("rtl/step.hex",scale);
 reg [6:0] idx;
 reg signed [15:0] pred;
 // Precompute while holding the current sample for 8333 or 8334 cycles.
 reg [3:0] code;
 reg [15:0] unit;
 always @(posedge clk)begin code<=nibble;unit<=scale[idx];end
 wire signed [17:0] diff={5'b0,unit[15:3]}+
     (code[2]?{2'b0,unit}:18'd0)+(code[1]?{3'b0,unit[15:1]}:18'd0)+(code[0]?{4'b0,unit[15:2]}:18'd0);
 wire signed [17:0] extended={{2{pred[15]}},pred};
 wire signed [17:0] candidate=code[3]?extended-diff:extended+diff;
 wire [7:0] raised=idx+{5'd0,code[1:0],1'b0}+8'd2;
 wire [18:0] tail=length-pos;
 wire [7:0] envelope=pos<256?pos[7:0]:tail<256?tail[7:0]:255;
 wire signed [24:0] scaled=$signed(pred)*$signed({1'b0,envelope});
 assign pcm=(muted || pos==length-1)?8'd128:{~scaled[23],scaled[22:16]};
 always @(posedge clk)begin
    if(reset || cancel)begin
        playing<=0;win<=0;done<=0;pos<=0;loops<=0;phase<=0;idx<=0;pred<=0;ahead<=0;
    end else if(start_win || start_loss)begin
        playing<=1;win<=start_win;done<=0;pos<=0;loops<=0;phase<=0;idx<=0;pred<=0;
        // Both streams begin at predictor zero, code 0 and index 0.
        ahead<=1;
    end else begin
       if(ack)done<=0;
       if(playing && primed && !paused && !pause_cmd)begin
          phase<=step?sum-CLOCK_HZ:sum;
          if(step)begin
             if(pos==length-1)begin
               pred<=0;idx<=0;
               if(win)begin pos<=0;loops<=loops+1'b1;ahead<=1;end
               else begin playing<=0;done<=1;pos<=length;phase<=0;end
             end else begin
               pos<=pos+1'b1;ahead<=ahead+1'b1;
               pred<=candidate>32767?16'h7fff:candidate< -32768?16'h8000:candidate[15:0];
               idx<=code[2]?(raised>88?7'd88:raised[6:0]):(idx==0?0:idx-1'b1);
             end
          end
       end
    end
 end
endmodule
