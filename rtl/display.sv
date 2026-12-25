`timescale 1ns/1ps
module scanout #(parameter HIGH=1)(
 input wire pix,rstn,input wire ticket_valid,input wire [5:0] ticket,output wire ticket_pop,
 output wire req,input wire accept,output wire [180:0] cmd,
 input wire valid,output wire take,input wire [130:0] reply,
 output wire report,output wire [95:0] stats,input wire report_ok,
 input wire text_valid,input wire [49:0] text_data,input wire panel_valid,input wire [207:0] panel,output wire uart_tx,
 output wire [3:0] VGA_R,VGA_G,VGA_B,output reg VGA_HS,VGA_VS);
 localparam W=HIGH?800:640,H=HIGH?600:480,HT=HIGH?1056:800,VT=HIGH?628:525,
   HS=HIGH?840:656,HE=HIGH?968:752,VS=HIGH?601:490,VE=HIGH?605:492,SCALE=HIGH?5:4;
 reg [10:0] h;
 reg [9:0] v;
 reg [2:0] cx,cy;
 reg [7:0] x;
 reg [6:0] y;
 reg active,front;
 reg [4:0] dim;
 reg [15:0] under,worst;
 reg [31:0] signature;
 reg [15:0] frames;
 reg error;
 wire blank=(h==0 && v==H);
 wire visible=h<W && v<H;
 assign report=blank;
 assign ticket_pop=blank && report_ok && ticket_valid && !error;
 assign stats={frames,signature,worst,under,12'b0,error,active,front,ticket_pop};

 // The pixel domain requests one row ahead. A tag switches ownership
 // only after the final RLAST beat. No writes into the active bank.
 (* ram_style="distributed" *) reg [127:0] lines[0:255];
 reg [10:0] tag[0:1];
 reg [9:0] want;
 reg [6:0] beat,issued;
 reg [3:0] left;
 reg pending,receiving;
 reg [15:0] duration;
 reg [31:0] ptr;
 // Partial first/last groups, no request ever touches two 256 byte blocks.
 wire [6:0] remain=100-issued;
 wire [4:0] room=16-{1'b0,ptr[7:4]};
 wire [4:0] count=(remain<room)?remain[4:0]:room;
 wire [3:0] len=count-1'b1;
 assign req=pending;
 assign cmd={1'b0,len,ptr,144'b0};
 assign take=receiving;
 wire available=tag[v[0]]=={1'b1,v};
 wire first=h==0 && v<H;
 wire prefetch=v==VT-1 && h==0;
 wire [127:0] group=lines[{v[0],h[9:3]}];
 wire [11:0] sample=group[h[2:0]*16+:12];
 wire [7:0] preview={sample[11:9],sample[7:5],sample[3:2]};
 reg [11:0] color;
 reg [11:0] rgb;
 reg hs0,vs0;
 wire [8:0] red=color[11:8]*dim,green=color[7:4]*dim,blue=color[3:0]*dim;
 // Only pixel-clock logic touches scanout text. Ordered FIFO entries carry
 // complete byte strobes, position updates and page transitions.
 reg [1:0] owner,next_owner; reg changed;
 reg [4:0] top,pending_top;
 reg [11:0] pending_cursor;
 reg [11:0] src;
 reg [13:0] quiet;
 reg copying,dirty,staged,shown_bank;
 // Copy only a quiet whole terminal into the hidden bank. Any incoming
 // write cancels this copy. The visible bank changes at blank only.
 (* ram_style="block" *) reg [7:0] visible_cells[0:8191];
 reg [7:0] ch;
 wire [7:0] next_col=(h+1-80)>>3;
 reg [11:0] cursor;
 reg [207:0] details;
 reg published;
 reg [25:0] blink;
 reg blink_frame;
 wire [12:0] taddr=text_data[48:36];
 wire [3:0] mask=text_data[35:32];
 wire [7:0] cell_x=(h-80)>>3;
 wire [4:0] cell_y=(v-60)>>4;
 wire [4:0] row=cell_y+top;
 wire [11:0] cell_addr={row,cell_x[6:0]};
 wire [3:0] gy=(v-60);
 wire [2:0] gx=h[2:0];
 wire inside_text=h>=80 && h<720 && v>=60 && v<540;
 wire [7:0] lane_char[0:3];
 genvar k;
 generate for(k=0;k<4;k=k+1)begin: text_banks
    (* ram_style="distributed" *) reg [7:0] cells[0:1023];
    assign lane_char[k]=cells[src[11:2]];
    always @(posedge pix)
       if(rstn && text_valid && !text_data[49] && !taddr[12] && mask[k])
          cells[taddr[11:2]]<=text_data[k*8+:8];
 end endgenerate
 wire [7:0] pending_char=lane_char[src[1:0]];
 always @(posedge pix)begin
    if(copying)visible_cells[{~shown_bank,src}]<=pending_char>=32 && pending_char<=126?pending_char:8'h00;
    ch<=visible_cells[{shown_bank,row,next_col[6:0]}];
 end
 always @(posedge pix)begin
   if(!rstn)begin
      dirty<=0;copying<=0;staged<=0;src<=0;quiet<=0;shown_bank<=0;
   end else if(text_valid)begin
      dirty<=1;staged<=0;copying<=0;quiet<=0;src<=0;
   end else if(copying)begin
      src<=src+1'b1;
      if(&src)begin copying<=0;staged<=1;end
   end else if(dirty)begin
      if(&quiet)begin copying<=1;dirty<=0;end
      else quiet<=quiet+1'b1;
   end else if(blank && staged && next_owner[1])begin
      shown_bank<=~shown_bank;staged<=0;
   end
 end
 (* rom_style="block" *) reg [7:0] glyphs[0:4095];
 initial $readmemh("rtl/display_font.hex",glyphs);
 reg [7:0] glyph;
 reg [2:0] bitpos;
 reg text_in,bar;
 reg [11:0] text_rgb;
 always @(posedge pix)begin
    glyph<=glyphs[{1'b1,ch[6:0],gy}];bitpos<=gx;
    text_in<=inside_text && gx!=7 && gy!=15;
    bar<=cursor==cell_addr && gy>=13 && blink_frame;
    text_rgb<=text_in && (glyph[7-bitpos] || bar) ? 12'hbfc:0;
    if(!rstn)begin
       top<=0;cursor<=4095;pending_top<=0;pending_cursor<=4095;owner<=0;next_owner<=0;changed<=0;details<=0;published<=0;blink<=0;blink_frame<=0;
    end else begin
       blink<=blink+1'b1;
       if(blank)blink_frame<=blink[24];
       if(panel_valid)details<=panel;
       if(blank)begin
          // Retain the last complete page until the new renderer has a ticket.
          if(staged && next_owner[1] && !text_valid)begin top<=pending_top;cursor<=pending_cursor;end
          if((next_owner[1] && staged && !text_valid) || (!next_owner[1] && ticket_pop))begin
             owner<=next_owner;
             changed<=0;
          end
          if(ticket_pop)published<=1;
       end
       if(text_valid)begin
          if(text_data[49])begin next_owner<=text_data[1:0];pending_cursor<=4095;pending_top<=0;changed<=1;end
          else if(taddr==13'h1000 && mask[0])pending_top<=text_data[4:0];
          else if(taddr==13'h1004)begin
             if(mask[0])pending_cursor[7:0]<=text_data[7:0];
             if(mask[1])pending_cursor[11:8]<=text_data[11:8];
          end
       end
    end
 end
 assign {VGA_R,VGA_G,VGA_B}=owner[1] ? text_rgb : published ? rgb : 12'h000;
 wire [7:0] mirror_status={error,|under,1'b1,front,published,details[10:8]};
 // Optional passive 24-line aperture, no writes and no display stalls.
 wire [7:0] part=details[7:0];
 wire [9:0] y0=(part>25?part-26:part-1)*24;
 // Part 51 is a diagnostic stream of live 5x5 centres (F7).
 wire capture=part!=0 && part<=50;
 wire select_pixel=capture?(v>=y0 && v<y0+24):(cx==2 && cy==2);
 wire [7:0] probe=capture?(part>25?{4'b0,sample[11:8]}:sample[7:0]):preview;
 wire [31:0] ui_word;
 for(genvar d=0;d<8;d=d+1)begin: unpack_ui
   assign ui_word[4*d+:4]=group[d*16+12+:4];
 end
 mirror_stream viewer(pix,!rstn,h<1024,visible && select_pixel,h[9:0],v,owner,mirror_status,dim,
    published && available?probe:8'b0,ch,inside_text && gx==2 && gy==1,top,cursor,blink_frame,
    details[47:32],details[79:48],details[31:16],details[15:8],worst,details[111:80],details[207:112],part,uart_tx,ui_word);
 always @(posedge pix)begin
    if(!rstn)begin
       h<=0;v<=0;x<=0;y<=0;cx<=0;cy<=0;frames<=0;active<=0;front<=0;dim<=16;
       under<=0;worst<=0;signature<=0;error<=0;pending<=0;receiving<=0;
       tag[0]<=0;tag[1]<=0;duration<=0;beat<=0;want<=0;left<=0;issued<=0;ptr<=0;
       color<=0;rgb<=0;VGA_HS<=!HIGH;VGA_VS<=!HIGH;hs0<=!HIGH;vs0<=!HIGH;
    end else begin
       hs0<=(h>=HS && h<HE)?HIGH:!HIGH;vs0<=(v>=VS && v<VE)?HIGH:!HIGH;
       VGA_HS<=hs0;VGA_VS<=vs0;
       color<=visible && active && available ? sample : 12'h000;
       rgb<={red[7:4],green[7:4],blue[7:4]};
       if(h==HT-1)begin
           h<=0;cx<=0;x<=0;
           if(v==VT-1)begin v<=0;cy<=0;y<=0;end
           else begin
              v<=v+1'b1;
              if(v<H)begin
                if(cy==SCALE-1)begin cy<=0;y<=y+1'b1;end else cy<=cy+1'b1;
              end
           end
       end else begin
           h<=h+1'b1;
           if(h<W)begin
              if(cx==SCALE-1)begin cx<=0;x<=x+1'b1;end else cx<=cx+1'b1;
           end
       end
       if(blank)begin
          frames<=frames+1'b1;signature<=0;tag[0]<=0;tag[1]<=0;
          if(!report_ok || pending || receiving)error<=1;
          if(ticket_pop)begin active<=1;front<=ticket[5];dim<=ticket[4:0];end
       end
       if(first && active && !available)under<=under+1'b1;
       if(visible && active && available && cx==0 && cy==0)
           signature<={signature[26:0],signature[31:27]} ^ {20'b0,sample};
       if(active && (prefetch || (first && v<599)))begin
          if(pending || receiving)error<=1;
          else begin
            if(prefetch)ptr<=front?32'h80900000:32'h80800000;
            want<=prefetch?0:v+1'b1;pending<=1;duration<=0;issued<=0;beat<=0;
          end
       end
       if(pending || receiving)duration<=duration+1'b1;
       if(pending && accept)begin
          ptr<=ptr+{count,4'b0};issued<=issued+count;
          if(issued+count==100)pending<=0;
          if(!receiving)begin receiving<=1;left<=len;end
       end
       if(receiving && valid)begin
          if(reply[129:128]!=0 || reply[130]!=(left==0))error<=1;
          lines[{want[0],beat}]<=reply[127:0];
          beat<=beat+1'b1;
          if(left==0)left<=beat>=84?98-beat:15;
          else left<=left-1'b1;
          if(beat==99)begin
            tag[want[0]]<={1'b1,want};receiving<=0;
            if(duration+1>worst)worst<=duration+1'b1;
          end
       end
    end
 end
endmodule
