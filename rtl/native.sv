`timescale 1ns/1ps
// A single master with ordered completions. Writes are pipelined. Drain
// outstanding B responses before handing the reply channel to a reader.
module field_dma(input clk,reset,input wr,input [180:0] wcmd,output wack,
 input art,input [31:0] art_addr,output art_ack,art_valid,
 input music,input [31:0] music_addr,output music_ack,music_valid,
 output reg req,input ack,output reg [180:0] cmd,input ret,output take,input [130:0] reply,
 output idle,output reg fault,output reg [31:0] writes);
 reg [5:0] pending;
 reg [1:0] state;
 reg [3:0] left;
 reg song;
 reg [31:0] src;
 wire select_read=state==0 && (music || art) && !(req && !ack);
 assign music_ack=select_read && music;
 assign art_ack=select_read && !music;
 assign art_valid=ret && state==3 && !song;
 assign music_valid=ret && state==3 && song;
 assign take=1;
 assign wack=state==0 && !select_read && (!req || ack);
 assign idle=state==0 && !req && pending==0;
 wire inc=req && ack && state==0,dec=ret && state!=3;
 always @(posedge clk)begin
   if(reset)begin
     req<=0;pending<=0;state<=0;fault<=0;writes<=0;cmd<=0;song<=0;
   end else begin
     if(inc!=dec)pending<=inc?pending+1'b1:pending-1'b1;
     if(dec)begin
       if(pending==0 || reply[130:128]!=4)fault<=1;
       writes<=writes+1'b1;
     end
     case(state)
       0:if(select_read)begin
            src<=music?music_addr:art_addr;left<=music?15:7;
            song<=music;state<=1;req<=0;
         end else if(wack)begin req<=wr;if(wr)cmd<=wcmd;end
       1:if(!pending)begin
            req<=1;cmd<={1'b0,left,src,144'd0};state<=2;
         end
       2:if(ack)begin state<=3;req<=0;end
       3:if(ret)begin
            if(reply[129:128]!=0 || reply[130]!=(left==0))fault<=1;
            if(!left)state<=0;else left<=left-1'b1;
         end
     endcase
   end
 end
endmodule

module native_gpu(input clk,reset,frame,presented,store,input [3:0] mask,input [11:0] off,input [31:0] data,
 output reg [31:0] q,output send,input sent,output [5:0] ticket,
 input music,input [31:0] music_addr,output music_ack,music_valid,
 output req,input ack,output [180:0] cmd,input ret,output take,input [130:0] reply,
 output fault,output [31:0] writes,output reg [31:0] flips,output reg [23:0] peak);
 reg front,busy,err,done;
 reg [31:0] frames,xy,wh,ink,camera,env;
 reg [23:0] cycles;
 reg [8:0] entries,sel;
 // Lists are owned by the CPU only while !busy.
 (* ram_style="distributed" *) reg [107:0] list[0:255];
 wire push=store && mask==15 && off==12'h038 && !busy && !entries[8];
 always @(posedge clk)if(push)list[entries[7:0]]<={data[11:0],ink,wh,xy};
 wire [31:0] orig,span,pattern;
 wire [9:0] rate;
 wire [1:0] kind;
 assign {rate,kind,pattern,span,orig}=list[sel[7:0]];
 wire [9:0] width=span[9:0],height=span[25:16];
 wire [11:0] pigment={span[31:26],span[15:10]};
 localparam IDLE=0,INIT=1,SCAN=2,PREP=3,FETCH=4,RECV=5,DRAW=6,WAITROW=7,DRAIN=8,TICKET=9,PRESENT=10,RESERVED=11;
 reg [3:0] state;
 reg [9:0] row,scan_x;
 reg [10:0] pos_x;
 reg [9:0] remain,du;
 reg [19:0] tx,ty;
 reg [31:0] detail;
 reg [1:0] shape;
 reg [11:0] pen;
 reg [2:0] beat;
 reg [23:0] last_cost;
 reg [31:0] texture_hits,texture_misses;
 // Immutable atlas. A 128-byte line fetch brings the adjacent sprite
 // row as well. Include frame bits in the index to separate animations.
 reg [31:0] tex_valid;
 (* ram_style="distributed" *) reg [11:0] tex_tag[0:31];
 wire [11:0] tex_key={detail[5:0],ty[14:9]};
 wire [4:0] slot=tex_key[10:6]^tex_key[4:0]^{3'b0,tex_key[11],tex_key[5]};
 (* ram_style="distributed" *) reg [127:0] ta[0:63],tb[0:63],tc[0:63],td[0:63];
 wire [5:0] cache_r={slot,ty[8]},cache_w={slot,beat[2]};
 wire cached_row=tex_valid[slot] && tex_tag[slot]==tex_key;
 wire [10:0] dy={1'b0,row}-orig[26:16];
 wire [10:0] draw_x=orig[10:0];
 wire [31:0] art_addr={13'h1014,detail[5:0],ty[14:9],7'b0}; // 80A00000 + frame*8192 + row*64
 wire art_ack,art_valid,pipe_idle;
 (* ram_style="distributed" *) reg [12:0] even_line[0:1023],odd_line[0:1023];
 reg scan_busy;
 reg [9:0] out_y;
 wire [12:0] sample=out_y[0]?odd_line[scan_x]:even_line[scan_x];
 wire [11:0] shaded;
 wire live;
 reg [127:0] packer;
 reg [2:0] oct;
 reg [31:0] target;
 wire send_word=live && oct==7;
 wire wack;
 wire advance=!send_word || wack;
 // NXV2. One entry per 32 pixels in the otherwise unused upper nibbles.
 // The list is immutable during rendering. Read the entry at the start
 // of each 8-pixel group, well before oct==7, including DMA stalls.
 wire [7:0] record_id=target[13:6];
 reg [127:0] record_q;
 wire [107:0] record_d=list[record_id];
 always @(posedge clk)begin
   if(record_id<entries)
     record_q<={record_d[95:32],5'd0,record_d[26:16],4'd0,
                 env[30] && env[27:16]==12'h112,record_d[10:0],
                 entries,flips[10:0],record_d[107:96]};
   else record_q<=0;
 end
 // NXV3 description lives in the unused top nibble of each DDR pixel.
 // Capture a pair twice per 8 pixels; stalls never change the selected word.
 reg has_surface;
 wire wet;
 reg [5:0] cap_row,cap_col;
 wire [15:0] pair_q;
 reg [31:0] lights,extra;
 wire [15:0] block_no=target[19:4];
 wire grid_area=has_surface && block_no>=1028 && block_no<2180;
 always @(posedge clk)begin
   if(reset || state==INIT)begin cap_row<=0;cap_col<=0;end
   else if(grid_area && advance && send_word)begin
      if(cap_col==46)begin cap_row<=cap_row+1'b1;cap_col<=0;end
      else cap_col<=cap_col+2;
   end
   if(oct==1)lights[15:0]<=pair_q;
   if(oct==2)lights[31:16]<=pair_q;
   case(block_no)
     1024:extra<=camera;
     1025:extra<=env;
     1026:extra<={entries,flips[10:0],10'd0,wet && has_surface,has_surface};
     1027:extra<=32'h3856524e;
     default:extra<=grid_area?lights:0;
   endcase
   if(reset || (store && !busy && mask==15 && off==28 && data==32'h52455354) ||
      (state==PRESENT && presented))has_surface<=0;
   else if(push && data[1:0]==2 && ink[5:0]==47)has_surface<=1;
 end
 wire [31:0] aux=target[19:14]==0 ? record_q[target[5:4]*32+:32] : extra;
 wire [127:0] rgbword={4'b0,shaded,packer[127:16]};
 wire [127:0] tagged_word;
 for(genvar g=0;g<8;g=g+1)begin: embed
    assign tagged_word[16*g+:16]={aux[4*g+:4],rgbword[16*g+:12]};
 end
 wire [180:0] payload={1'b1,4'b0,target,16'hffff,tagged_word};
 field_dma dma(clk,reset,send_word,payload,wack,state==FETCH,art_addr,art_ack,art_valid,
      music,music_addr,music_ack,music_valid,req,ack,cmd,ret,take,reply,pipe_idle,fault,writes);
 wetland landscape(clk,reset,advance,scan_busy,scan_x,out_y,sample[12:0],camera,env,live,shaded);
 // Each sprite row is one ordered four-beat burst. Explicit shift
 // register avoids inferring an unsupported asymmetric LUT RAM.
 (* shreg_extract="no" *) reg [511:0] texels;
 reg [11:0] pal[0:255];
 reg [4:0] glyphs[0:1023];
 initial begin $readmemh("rtl/palette.hex",pal);$readmemh("rtl/field_font.hex",glyphs);end
 wire [5:0] u=tx[13:8];
 wire [5:0] ux=detail[6]?~u:u;
 wire [7:0] raw=texels[ux*8+:8];
 wire [2:0] tint=detail[9:7];
 wire indexed_surface=detail[5:0]==47;
 wire [11:0] field_color,star_color;
 wire write_plane=store && mask==15 && !busy;
 fine_shade shade(clk,reset,write_plane && off==72,write_plane && off==76,data,
     tx[14:0],ty[14:0],pos_x[9:0],row,detail[8:0],field_color,star_color,
     cap_row,{cap_col[5:1],oct==1},pair_q,wet);
 reg [11:0] plumage;
 always @*begin
   plumage=pal[raw];
   case(tint)
     1:if(raw==11)plumage=12'hbe4;
     2:if(raw==7)plumage=ty[10]?12'habd:12'h789;
       else if(raw==6 || raw==159)plumage=12'h345;else if(raw==11)plumage=12'he94;
     3:if(raw==7)plumage=12'h4ff;else if(raw==6)plumage=12'h36a;else if(raw==11)plumage=12'hf65;
     4:if(raw==7)plumage=(u+ty[13:8]+env[4:0])%32<4?12'hfff:12'hff5;
       else if(raw==6 || raw==159)plumage=12'hfa2;else if(raw==11)plumage=12'hfd6;
     5:if(raw!=0)plumage=12'hfff;
     6:plumage=12'h124;
   endcase
 end
 wire [1:0] digit=u>=18?3:u>=12?2:u>=6?1:0;
 wire [2:0] column=u-digit*6;
 wire [6:0] code=detail[digit*8+:7];
 wire [4:0] bits=glyphs[{code,ty[10:8]}];
 wire [2:0] px=tx[10:8],py=ty[10:8];
 wire [3:0] ax=px>3?px-3:3-px,ay=py>3?py-3:3-py;
 wire [3:0] opacity=detail[7:4];
 wire [2:0] bayer={pos_x[0]^row[0],row[0],pos_x[1]^row[1]};
 reg mark;
 always @*begin
   case(detail[2:0])
     0:mark=ax+ay<=3 || !ax || !ay;
     1:mark=ax+ay<5;
     2:mark=ax<=1 && ay<=3;
     3:mark=ay<=1 && ax<=3;
     4:mark=px+py>=5 && px+py<=7;
     5:mark=px==py || px+1==py || px==py+1;
     6:mark=ax+ay==3;
     default:mark=px<=py;
   endcase
 end
 wire opaque=shape==0 || (shape==1 && column<5 && bits[4-column]) ||
       (shape==2 && (indexed_surface || raw!=255)) || (shape==3 && mark && bayer<opacity);
 // Retire every shape in order, with five equal stages. Prevent scanout
 // until the last write into this row has reached its store.
 reg [4:0] in_flight;
 reg [26:0] pixels[0:4];
 wire [1:0] special=shape==2 && indexed_surface?1:shape==3 && detail[8]?2:0;
 wire [1:0] mode5=pixels[4][26:25];
 wire opaque5=pixels[4][24];
 integer j;
 // Registered pixel retirement removes the colour mux from the RAM enable.
 reg [9:0] put_x;
 reg put,put_bank;
 reg [11:0] value;
 wire clear=state==INIT || (scan_busy && advance);
 wire clear0=clear && (state==INIT || !out_y[0]);
 wire clear1=clear && (state==INIT || out_y[0]);
 wire [9:0] a0=clear0?scan_x:put_x,a1=clear1?scan_x:put_x;
 always @(posedge clk)begin
    if(state==PREP && cached_row)texels<={td[cache_r],tc[cache_r],tb[cache_r],ta[cache_r]};
    if(art_valid)begin
      case(beat[1:0])
        0:ta[cache_w]<=reply[127:0];
        1:tb[cache_w]<=reply[127:0];
        2:tc[cache_w]<=reply[127:0];
        3:td[cache_w]<=reply[127:0];
      endcase
      if(beat[2]==ty[8])texels<={reply[127:0],texels[511:128]};
      if(beat==7)tex_tag[slot]<=tex_key;
    end
    in_flight<=reset?0:{in_flight[3:0],state==DRAW && pos_x<800};
    pixels[0]<={special,opaque,row[0],pos_x[9:0],1'b0,shape==2?plumage:pen};
    for(j=1;j<5;j=j+1)pixels[j]<=pixels[j-1];
    put<=!reset && in_flight[4] && (mode5==2?star_color!=0:opaque5);
    put_x<=pixels[4][22:13];put_bank<=pixels[4][23];
    value<=mode5==2?star_color:mode5==1?field_color:pixels[4][11:0];
    if(clear0 || (put && !put_bank))even_line[a0]<=clear0?13'b0:{1'b1,value};
    if(clear1 || (put && put_bank))odd_line[a1]<=clear1?13'b0:{1'b1,value};
 end
 assign ticket={!front,5'd16};
 assign send=state==TICKET;
 always @*begin
   case(off)
     0:q={24'd0,!front,frame,|flips,front,busy,err|fault,done,busy};
     20:q=frames;
     24:q=flips;
     60:q={8'd0,peak};
     172:q={8'd0,last_cost};
     176:q=texture_hits;
     180:q=texture_misses;
     default:q=0;
   endcase
 end
 always @(posedge clk)begin
   if(reset)begin
      state<=IDLE;front<=0;busy<=0;entries<=0;err<=0;done<=0;frames<=0;flips<=0;peak<=0;cycles<=0;last_cost<=0;texture_hits<=0;texture_misses<=0;tex_valid<=0;
      scan_busy<=0;scan_x<=0;out_y<=0;oct<=0;camera<=0;env<=0;row<=0;sel<=0;target<=0;
   end else begin
      if(frame)frames<=frames+1'b1;
      if(store)begin
         if(mask!=15 || busy)err<=1;
         else if(off==72 || off==76)begin end
         else case(off)
           4:xy<=data;
           8:wh<=data;
           12:ink<=data;
           16:if(data==4 && !err)begin
              busy<=1;done<=0;state<=INIT;scan_x<=0;row<=0;sel<=0;cycles<=0;oct<=0;
              target<=front?32'h80800000:32'h80900000;
           end else err<=1;
           28:if(data==32'h52455354)begin entries<=0;err<=0;end
           48:camera<=data;
           52:env<=data;
           56:if(entries[8] || wh[9:0]==0 || wh[25:16]==0 ||
             (data[1:0]==2 && ink[5:0]>47))err<=1;
             else entries<=entries+1'b1;
           default:err<=1;
         endcase
      end
      if(advance && scan_busy)begin
         if(scan_x==799)begin scan_x<=0;scan_busy<=0;end
         else scan_x<=scan_x+1'b1;
      end
      if(live && advance)begin
          packer<={4'b0,shaded,packer[127:16]};oct<=oct+1'b1;
          if(oct==7)target<=target+16;
      end
      if(busy)cycles<=cycles+1'b1;
      case(state)
        INIT:if(scan_x==799)begin scan_x<=0;state<=SCAN;end else scan_x<=scan_x+1'b1;
        SCAN:if(sel==entries)state<=WAITROW;
          else begin
            sel<=sel+1'b1;
            if(dy<height)begin
              pos_x<=draw_x;remain<=width;shape<=kind;tx<=0;ty<=dy*rate;
              pen<=pigment;detail<=pattern;du<=rate;state<=kind==2?PREP:DRAW;
            end
          end
        PREP:if(ty[19:8]>=128 || (indexed_surface && ty[19:8]>=48))begin err<=1;state<=SCAN;end
             else if(indexed_surface)state<=DRAW;
             else if(cached_row)begin state<=DRAW;texture_hits<=texture_hits+1;end
             else begin tex_valid[slot]<=0;state<=FETCH;texture_misses<=texture_misses+1;end
        FETCH:if(art_ack)begin state<=RECV;beat<=0;end
        RECV:if(art_valid)begin beat<=beat+1'b1;if(beat==7)begin tex_valid[slot]<=1;state<=DRAW;end end
        DRAW:begin
            tx<=tx+du;pos_x<=pos_x+1'b1;remain<=remain-1'b1;
            if(remain==1)state<=SCAN;
        end
        WAITROW:if(!scan_busy && !put && !in_flight)begin
            scan_busy<=1;out_y<=row;row<=row+1'b1;sel<=0;
            state<=row==599?DRAIN:SCAN;
        end
        DRAIN:if(!scan_busy && !live && pipe_idle && target[19:0]==960000)begin
            last_cost<=cycles;
            if(cycles>peak)peak<=cycles;
            state<=TICKET;
        end
        TICKET:if(sent)state<=PRESENT;
        PRESENT:if(presented)begin
            front<=!front;done<=1;busy<=0;entries<=0;state<=IDLE;flips<=flips+1'b1;
        end
      endcase
   end
 end
endmodule
