`timescale 1ns/1ps
// Passive observer of the existing VGA read ports. No backpressure to the SoC.
// NXV1 text, raw preview and full-width F10 apertures retain RLE.
// NXV3 carries a frame manifest, reusable key reference, a 544-bit dirty
// map and selected 16-byte draw/surface records. CRC covers all but magic.
// No host writes are required to enter native preview or recover lost data.
module mirror_stream(input clk,reset,ce,graph_sample,input [9:0] h,v,input [1:0] owner,
 input [7:0] status,input [4:0] dim,input [7:0] pixel,ch,input cell_sample,
 input [4:0] origin,input [11:0] cursor,input blink,input [15:0] leds,
 input [31:0] pc,input [15:0] switches,input [7:0] attributes,input [15:0] worst,input [31:0] boot_ticks,input [95:0] perf,input [7:0] part,output tx,input [31:0] ui_word);
 localparam IDLE=0,GRAB=1,HEADER=2,FETCH=3,CHECK=4,COUNT=5,VALUE=6,STOP=7,HI=8,LO=9,META=10,MAP=11,NEXT=12,RECORD=13,DRAIN=14;
 reg [3:0] state;
 reg [1:0] page;
 reg [4:0] first_row;
 reg [14:0] wr,rd;
 wire [14:0] last=page[1]?15'd2399:15'd19199;
 wire pick=page[1]?cell_sample:(graph_sample);
 // A full-width diagnostic band can include the very first active
 // pixel. Commit it on the header-latch edge, before GRAB owns the port.
 wire first_pixel=state==IDLE && ce && h==0 && v==0 && !owner[1] && status[5] && graph_sample;
 wire [4:0] relative_row=cursor[11:7]-origin;
 reg [7:0] seq;
 // Text uses a cursor. On graphics frames this word cycles between
 // worst DMA latency (pixel ticks), boot elapsed halves and a second latency sample.
 wire [15:0] meta=owner[1]?{blink,3'b0,relative_row,cursor[6:0]}:
      seq[1:0]==1 ? boot_ticks[15:0] : seq[1:0]==2 ? boot_ticks[31:16] : worst;
 wire [31:0] info=part!=0 && part<=50 && !owner[1]?{24'hfe8200,part}:owner[1] || seq[1:0]==3?pc:seq[1:0]==0?perf[31:0]:seq[1:0]==1?perf[63:32]:perf[95:64];
 reg [159:0] header;
 reg [4:0] pos;
 reg [7:0] run,value;
 reg final_run;
 reg [15:0] crc;
 reg [7:0] datum;
 wire [7:0] q;
 wire ready;
 // There are two physically disjoint planes of 2176 words. Every frame
 // compares to the last *key*, never another delta. The 24-line aperture
 // needs 19200 bytes, so the five BRAMs are shared with legacy capture.
 reg extended,have_key,key_plane,is_key;
 reg [1:0] key_page;
 reg [7:0] held_part,key_seq;
 reg [15:0] key_crc;
 reg [11:0] words;
 reg [31:0] camera,env,descriptor,stamp;
 reg [159:0] manifest;
 reg [543:0] dirty;
 reg [8:0] key_count,list_count;
 reg key_grid;
 reg [6:0] map_byte;
 reg [2:0] drain;
 wire first_ui=state==IDLE && ce && !h && !v && !owner[1] && !part && status[7:5]==1 && status[3];
 wire more_ui=state==GRAB && extended && ce && h<800 && !h[2:0];
 wire [11:0] idx=first_ui?0:words;
 wire [11:0] addr=idx[11:10]!=0?idx-12'd4:idx;
 wire write_ui=first_ui || (more_ui && (idx<1024 || idx>=1028));
 // Pack the residual 128 words of either plane into BRAM number 4.
 function [12:0] plane_addr;
   input plane;
   input [11:0] ai;
   begin
      plane_addr=ai[11]?{5'b10000,plane,ai[6:0]}:{1'b0,plane,ai[10:0]};
   end
 endfunction
 wire valid=state==META || state==MAP || state==RECORD || state==HEADER || state==COUNT || state==VALUE || state==STOP || state==HI || state==LO;
 mirror_uart_tx sender(clk,reset,valid,datum,ready,tx);
 always @* case(state)
   HEADER:datum=header[7:0];
   META:datum=manifest[7:0];
   MAP:datum=dirty[7:0];
   RECORD:datum=q;
   COUNT:datum=run;
   VALUE:datum=value;
   HI:datum=crc[15:8];
   LO:datum=crc[7:0];
   default:datum=0;
 endcase
 function [15:0] step;
  input [15:0] c;
  input [7:0] d;
  integer i;
  reg [15:0] x;
  begin
   x=c^{d,8'b0};
   for(i=0;i<8;i=i+1) x=(x<<1)^(x[15]?16'h1021:16'h0000);
   step=x;
  end
 endfunction
 (* DONT_TOUCH="TRUE" *) reg we=0;
 reg [14:0] waddr;
 reg [7:0] data;
 reg [31:0] bankq[0:4];
 reg [2:0] bank;
 wire [31:0] read_word=bankq[bank];
 assign q=read_word[rd[1:0]*8+:8];
 reg capture;
 reg [31:0] captured;
 reg [11:0] cur;
 wire [12:0] put_word=capture?plane_addr(!key_plane,cur):waddr[14:2];
 wire [12:0] lookup=capture?plane_addr(key_plane,cur):
                         extended?plane_addr(!key_plane,rd[13:2]):rd[14:2];
 wire [31:0] put_data=capture?captured:{4{data}};
 wire [3:0] enables=capture?4'hf:we?(4'd1<<waddr[1:0]):4'b0;
 genvar b,j;
 generate for(b=0;b<5;b=b+1)begin: capture_bank
   (* ram_style="block" *) reg [31:0] snap[0:1023];
   for(j=0;j<4;j=j+1)begin: lanes
     always @(posedge clk)if(put_word[12:10]==b && enables[j])
       snap[put_word[9:0]][j*8+:8]<=put_data[j*8+:8];
   end
   always @(posedge clk)bankq[b]<=snap[lookup[9:0]];
 end endgenerate

 // Four words make one record. Compare only meaningful bits: the repeated
 // command count/epoch lives in the manifest and otherwise dirties every op.
 reg compare,unequal;
 reg [11:0] index;
 reg [31:0] fresh;
 wire [9:0] block_no=index[11:2];
 wire grid=block_no>=256;
 wire live_record=grid?descriptor[0]:block_no<list_count;
 wire old_record=grid?key_grid:block_no<key_count;
 wire change=!grid && index[1:0]==0?read_word[11:0]!=fresh[11:0]:read_word!=fresh;
 wire changed=live_record && (is_key || !old_record || unequal || change);
 always @(posedge clk) begin
    capture<=!reset && write_ui;
    captured<=ui_word;cur<=addr;
    compare<=capture && !reset;index<=cur;fresh<=captured;
    we<=!reset && ((state==GRAB && !extended && ce && pick) || (first_pixel && !first_ui));
    data<=page[1] && !first_pixel?ch:pixel;
    waddr<=first_pixel?0:wr;
    bank<=lookup[12:10];
    if(compare)unequal<=change || (index[1:0]!=0 && unequal);
 end
 always @(posedge clk) begin
   if(reset) begin
     state<=IDLE;seq<=0;rd<=0;wr<=0;words<=0;extended<=0;have_key<=0;key_plane<=0;key_count<=0;key_grid<=0;
     is_key<=0;key_seq<=0;key_crc<=0;key_page<=0;list_count<=0;
   end else case(state)
    IDLE:if(ce && h==0 && v==0 && (owner[1] || status[5]))begin
       page<=owner;first_row<=origin;
       extended<=first_ui;words<=1;held_part<=part;list_count<=ui_word[31:23];
       // A text/raw capture reuses the banks, invalidating the seed.
       if(!first_ui)have_key<=0;
       is_key<=!have_key || seq[2:0]==0 || key_page!=owner;
       header<={{8'h48,attributes},switches,info,status,seq,leds,meta,
               3'b0,dim,6'b0,owner,first_ui?32'h3356584e:32'h3156584e};
       wr<=first_pixel?1:0;rd<=0;pos<=0;crc<=16'hffff;run<=0;
       state<=GRAB;
    end
    GRAB:begin
       if(owner!=page || (page[1] ? first_row!=origin : !status[5] || held_part!=part) || v>=600)state<=IDLE;
       else if(extended)begin
          if(compare && &index[1:0])dirty<={changed,dirty[543:1]};
          if(more_ui)begin
             words<=words+1'b1;
             case(idx)
               1024:camera<=ui_word;
               1025:env<=ui_word;
               1026:descriptor<=ui_word;
               1027:stamp<=ui_word;
               2179:begin drain<=0;state<=DRAIN;end
             endcase
          end
       end else if(ce && pick)begin
          if(wr==last)state<=HEADER;
          else wr<=wr+1'b1;
       end
    end
    DRAIN:begin
       // Complete the pipelined comparison of the very last surface word.
       if(compare && &index[1:0])dirty<={changed,dirty[543:1]};
       drain<=drain+1'b1;
       if(drain==4)begin
          manifest<={is_key?16'd0:key_crc,7'b0,is_key,is_key?seq:key_seq,stamp,descriptor,env,camera};
          state<=HEADER;
       end
    end
    HEADER:if(ready) begin
       if(pos>=4)crc<=step(crc,datum);
       pos<=pos+1'b1;header<=header>>8;
       if(pos==19)begin pos<=0;state<=extended?META:FETCH;end
    end
    FETCH:state<=CHECK;
    CHECK:begin
       if(run==0 || (q==value && run!=255))begin
         run<=run+1'b1;value<=q;
         if(rd==last)begin final_run<=1;state<=COUNT;end
         else begin rd<=rd+1'b1;state<=FETCH;end
       end else begin final_run<=0;state<=COUNT;end
    end
    COUNT:if(ready)begin crc<=step(crc,datum);state<=VALUE;end
    VALUE:if(ready)begin crc<=step(crc,datum);run<=0;state<=final_run?STOP:FETCH;end
    STOP:if(ready)begin crc<=step(crc,datum);state<=HI;end
    META:if(ready)begin
       crc<=step(crc,datum);manifest<=manifest>>8;pos<=pos+1'b1;
       if(pos==19)begin map_byte<=0;state<=MAP;end
    end
    MAP:if(ready)begin
       crc<=step(crc,datum);dirty<={dirty[7:0],dirty[543:8]};map_byte<=map_byte+1'b1;
       if(map_byte==67)state<=NEXT;
    end
    NEXT:begin
       // One cycle here ensures the synchronous BRAM has been read,
       // including after arbitrarily long runs of omitted records.
       if(rd==8704)state<=HI;
       else if(dirty[0])state<=RECORD;
       else begin dirty<=dirty>>1;rd<=rd+15'd16;end
    end
    RECORD:if(ready)begin
       crc<=step(crc,datum);rd<=rd+1'b1;
       if(&rd[3:0])begin dirty<=dirty>>1;state<=NEXT;end
    end
    HI:if(ready)state<=LO;
    LO:if(ready)begin
       seq<=seq+1'b1;state<=IDLE;
       if(extended && is_key)begin
          have_key<=1;key_seq<=seq;key_crc<=crc;key_plane<=!key_plane;
          key_count<=list_count;key_grid<=descriptor[0];key_page<=page;
       end
    end
    default:state<=IDLE;
   endcase
 end
endmodule

module mirror_uart_tx(input clk,reset,valid,input [7:0] data,output ready,tx);
 reg [9:0] shift;
 reg [3:0] left;
 reg [4:0] ticks;
 assign ready=left==0;
 assign tx=shift[0];
 always @(posedge clk)begin
    if(reset) begin shift<=10'h3ff;left<=0;ticks<=0;end
    else if(ready)begin
       if(valid)begin shift<={1'b1,data,1'b0};left<=10;ticks<=19;end
    end else if(ticks==0)begin
       ticks<=19;shift<={1'b1,shift[9:1]};left<=left-1'b1;
    end else ticks<=ticks-1'b1;
 end
endmodule
