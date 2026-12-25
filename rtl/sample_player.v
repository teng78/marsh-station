`timescale 1ns/1ps
`include "audio_map.vh"
// Full-word MMIO. A command is accepted once on the CPU STORE edge.
// The ROM output is registered. Address the *next* byte on a sample boundary.
module sample_player #(parameter CLOCK_HZ=50000000)(
 input clk,reset,store,input [3:0] strb,input [11:0] off,input [31:0] data,
 output reg [31:0] q,output AUD_PWM,AUD_SD,output [63:0] trace,output [31:0] concert,
 output request,output [31:0] source,input grant,dv,rlast,input [127:0] beat,
 output [15:0] underruns,output [31:0] bytes_read,output [9:0] low_mark,high_mark,input [2:0] master_volume);
 (* rom_style="distributed" *) reg [7:0] samples[0:1335];
 initial $readmemh("boot/immediate.hex",samples);
 reg [7:0] pcm;
 reg [25:0] phase;
 reg [13:0] pos;
 reg [8:0] in_tick;
 reg [4:0] remaining;
 reg [1:0] volume;
 reg cue,busy,loading,paused,done,err;
 reg [31:0] fires,loads;
 wire ep,ew,ed,es;
 wire [7:0] music,loops;
 wire [18:0] epos;
 assign concert={ep,ew,ed,2'b0,loops,epos};
 wire [5:0] status={loading && busy,volume==0,err,done,paused,busy};
 assign trace={fires[15:0],loads[15:0],3'b0,remaining,2'b0,pos,2'b0,status};
 always @* case(off)
    `A_END_STATE:q=concert;
    `A_STATUS:q={26'b0,status};
    `A_VOLUME:q=volume;
    `A_POSITION:q=pos;
    `A_FIRES:q=fires;
    `A_LOADS:q=loads;
    `A_REMAIN:q=remaining;
    default:q=0;
 endcase
 wire full=store && strb==15;
 wire command=full && off==`A_CMD;
 wire start=command && (data==`A_FIRE || data==`A_LOAD || (data==`A_CUE && !busy && !ep));
 wire victory=command && data==`A_WIN;
 wire loss=command && data==`A_LOSS;
 wire quiet=command && data==`A_STOP;
 wire stop=quiet || victory || loss;
 wire muted,track_req;
 wire [31:0] track_addr;
 wire [15:0] track_under;
 reg [15:0] reload_under;
 assign underruns=track_under|reload_under;
 end_track #(.CLOCK_HZ(CLOCK_HZ)) track(clk,reset,victory,loss,start || quiet,command && data==`A_ACK,ep,ew,ed,epos,loops,music,es,
        command && data==`A_PAUSE,command && data==`A_RESUME,track_req,track_addr,grant && track_req,dv,rlast,beat,track_under,bytes_read,low_mark,high_mark,muted);
 wire halt=command && data==`A_PAUSE;
 wire [26:0] sum=phase+`A_RATE;
 wire step=busy && !paused && !halt && !stop && !start && sum>=CLOCK_HZ;
 wire last=pos==(cue?`A_CUE_LEN:loading?`A_LOAD_LEN:`A_SHOT_LEN)-1;
 wire [14:0] base=loading?`A_SHOT_LEN:0;
 wire [14:0] index=start?(data==`A_LOAD?`A_SHOT_LEN:0):
                    base+pos+((step && !last)?1'b1:1'b0);
 // Shots and the first 21.33 ms of reload are available immediately.
 // Two tagged banks stream the remaining PCM from sealed DDR. A track
 // switch invalidates both; the DMA drains stale grants before accepting
 // a new one. No sample-clock or chunk-duration changes.
 (* ram_style="distributed" *) reg [127:0] reload_bank[0:31];
 reg [5:0] next_page;
 reg [3:0] word_no;
 reg filling;
 reg [1:0] loaded;
 wire [13:0] next_pos=pos+((step && !last)?1'b1:1'b0);
 wire [12:0] pcm_off=next_pos-256;
 wire from_ram=loading && busy && !start && next_pos>=256;
 wire reload_req=loading && busy && !start && !stop && !reset && !filling &&
                 next_page<32 && !loaded[next_page[0]];
 assign source=track_req?track_addr:32'h80ab0000+{next_page,8'b0};
 assign request=track_req || reload_req;
 wire [127:0] packed_pcm=reload_bank[pcm_off[8:4]];
 always @(posedge clk)begin
    if(from_ram)pcm<=loaded[pcm_off[8]]?packed_pcm[pcm_off[3:0]*8+:8]:8'd128;
    else pcm<=samples[index];
    if(reset)reload_under<=0;
    if(reset || start || stop || !busy)begin
       next_page<=0;word_no<=0;filling<=0;loaded<=0;
    end else if(loading)begin
       if(grant && reload_req && !track_req)begin word_no<=0;filling<=1;end
       if(dv && filling)begin
          reload_bank[{next_page[0],word_no}]<=beat;
          word_no<=word_no+1;
          if(rlast)begin
             loaded[next_page[0]]<=1;filling<=0;next_page<=next_page+1;
          end
       end
       if(step && !last && &pos[7:0] && pos>=256)loaded[~pos[8]]<=0;
       if(step && from_ram && !loaded[pcm_off[8]])reload_under<=reload_under+1;
    end
 end
 always @(posedge clk)begin
    if(reset)begin
       cue<=0;pos<=0;phase<=0;busy<=0;loading<=0;done<=0;paused<=0;err<=0;
       fires<=0;loads<=0;volume<=1;remaining<=0;in_tick<=0;
    end else begin
       if(store)begin
         if(!full)err<=1;
         else if(off==`A_VOLUME && data<=3)volume<=data[1:0];
         else if(!command)err<=1;
         else case(data)
            `A_PAUSE:if(busy)paused<=1;
            `A_RESUME:paused<=0;
            `A_ACK:begin err<=0;done<=0;end
            9,10,`A_STOP,`A_FIRE,`A_LOAD,`A_WIN,`A_LOSS,`A_CUE:;
            default:err<=1;
         endcase
       end
       if(start || stop)begin
          cue<=data==`A_CUE;busy<=start;paused<=0;done<=0;loading<=data==`A_LOAD;
          pos<=0;phase<=0;in_tick<=0;
          remaining<=data==`A_LOAD?`A_TICKS:0;
          if(data==`A_FIRE)fires<=fires+1'b1;
          if(data==`A_LOAD)loads<=loads+1'b1;
       end else if(busy && !paused && !halt)begin
          phase<=step?sum-CLOCK_HZ:sum;
          if(step)begin
             if(loading)begin
                if(in_tick==`A_CHUNK-1)begin in_tick<=0;remaining<=remaining-1'b1;end
                else in_tick<=in_tick+1'b1;
             end
             pos<=pos+1'b1;
             if(last)begin busy<=0;done<=1;phase<=0;end
          end
       end
    end
 end
 // The shot tail survives an overlapping reload or win/loss cue.
 (* rom_style="distributed" *) reg [7:0] tail_rom[0:1079];
 initial $readmemh("rtl/tail.hex",tail_rom);
 reg [7:0] tail_q;
 reg [10:0] tail_pos;
 reg [25:0] tail_phase;
 reg shot;
 wire tail_step=tail_phase+`A_RATE>=CLOCK_HZ;
 always @(posedge clk)begin
    tail_q<=tail_rom[tail_pos];
    if(reset || quiet || halt)begin shot<=0;tail_pos<=0;tail_phase<=0;end
    else if(command && data==`A_FIRE)begin shot<=1;tail_pos<=0;tail_phase<=0;end
    else if(shot)begin
       tail_phase<=tail_phase+`A_RATE-(tail_step?CLOCK_HZ:0);
       if(tail_step)begin
          if(tail_pos==1079)shot<=0;
          else tail_pos<=tail_pos+1'b1;
       end
    end
 end
 // One brief pitched reinforcement per confirmed hit, higher for armour.
 reg [20:0] ping;
 reg metal;
 always @(posedge clk)begin
    if(reset || quiet || halt)ping<=0;
    else if(command && (data==9 || data==10))begin ping<=1750000;metal<=data==10;end
    else if(ping!=0)ping<=ping-1'b1;
 end
 wire play=((ep && !muted) || shot || (busy && !paused)) && volume!=0 && master_volume!=0;
 // Low-priority descending envelope, 187.5 Hz. No player queue.
 wire [5:0] ramp=pos[5:0]+6'd16;
 wire [4:0] tri_amp=ramp[5]?~ramp[4:0]:ramp[4:0];
 wire signed [8:0] tri_center=$signed({2'b0,tri_amp,2'b0})-9'sd64;
 wire signed [8:0] tri_value=tri_center >>> pos[9:8];
 wire [7:0] primary=ep?music:cue?8'd128+tri_value[7:0]:pcm;
 wire [8:0] mix={1'b0,primary}+{1'b0,tail_q};
 wire [7:0] wave_out=shot && (ep || loading || cue)?mix[8:1]:primary;
 wire signed [8:0] value=$signed({1'b0,wave_out})-9'sd128;
 wire signed [8:0] chime=ping==0?0:(metal?ping[14]:ping[15])?9'sd28:-9'sd28;
 wire signed [8:0] local_gain=(value+chime) >>> (4-volume);
 // 0/25/50/75/100 percent master. Keep the original sample at level 4.
 wire signed [10:0] ampli={{2{local_gain[8]}},local_gain};
 wire signed [10:0] gain=master_volume==4 ? ampli : master_volume==3 ? ((ampli+(ampli<<<1))>>>2) :
                        master_volume==2 ? (ampli>>>1) : (ampli>>>2);
 wire [7:0] duty=play?8'd128+gain[7:0]:8'd128;
 wire released;
 pwm output_stage(clk,reset,play,duty,AUD_PWM,AUD_SD,released);
endmodule
