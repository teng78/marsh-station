`timescale 1ns/1ps
`include "gfx_map.vh"
module gfx_device(input clk,reset,frame,presented,
 input [14:0] dma_index,output reg [7:0] dma_byte,output publish,output [4:0] level,output page,
 input store,input [3:0] wstrb,input [11:0] offset,input [31:0] wdata,
 output reg [31:0] rdata,output active,req,input ack,output [180:0] cmd,input ret,output take,input [130:0] reply);
 reg [4:0] dim,queued_dim;
 reg [31:0] xy,wh,ink,frames,flips;
 reg front,graphics,pending,done;
 reg [3:0] err;
 wire boundary=frame;
 reg [7:0] x;
 reg [6:0] y;
 reg drawing,prepare,sprite,bird,word4;
 wire abort=!active && !pending && store && wstrb==15 && offset==`G_ABORT && wdata==`G_CANCEL;
 (* rom_style="distributed" *) reg [3:0] chars[0:1023];
 initial begin

    $readmemh("rtl/small.hex",chars);
 end
 // Prefetch the next world pixel while the previous one is being written.
 wire [7:0] char_u=(x-xy[7:0]) >> ink[16];
 wire [7:0] char_v=({1'b0,y}-xy[23:16]) >> ink[16];
 wire [7:0] letter=wh[char_u[3:2]*8 +: 8];
 wire [3:0] glyph=chars[{letter[6:0],char_v[2:0]}];
 wire [7:0] text_pixel=glyph[3-char_u[1:0]] ? ink[7:0] : ink[15:8];
 (* ram_style="block" *) reg [7:0] sprites[0:32511];
 reg art_loaded;
 wire load_art=store && wstrb==15 && !art_loaded;
 always @(posedge clk)begin
    if(reset)art_loaded<=0;
    else if(load_art && offset==12'h02c && wdata==32'h41525431)art_loaded<=1;
    if(load_art && offset==12'h024 && wdata[31:8]<32512)sprites[wdata[22:8]]<=wdata[7:0];
 end
 // Unified sprite IDs 0..130. Keep 127 original tiles in their 8 BRAMs.
 // The four tiny desktop tiles fit in a distributed ROM at the same latency.
 (* rom_style="distributed" *) reg [7:0] icons[0:1023];
 initial $readmemh("rtl/desktop.hex",icons);
 reg [7:0] texel_game,texel_desk;
 wire [1:0] icon_id=ink[9:8]+2'd1;
 wire [7:0] texel=ink[15:8]>=`G_TILES ? texel_desk : texel_game;
 reg [7:0] left,last_x;
 reg [6:0] last_y;
 wire signed [17:0] sx={{2{xy[15]}},xy[15:0]};
 wire signed [17:0] sy={{2{xy[31]}},xy[31:16]};
 wire signed [17:0] rx=sx+$signed({2'b0,word4?(ink[16]?16'd32:16'd16):wh[15:0]});
 wire signed [17:0] by=sy+$signed({2'b0,word4?(ink[16]?16'd12:16'd6):wh[31:16]});
 wire empty=sx>=160 || sy>=120 || rx<=0 || by<=0;
 wire [7:0] start_x=sx<0?0:sx[7:0];
 wire [6:0] start_y=sy<0?0:sy[6:0];

 wire [7:0] px=prepare?start_x:(x<last_x?x+1'b1:left);
 wire [6:0] py=prepare?start_y:(x<last_x?y:y+1'b1);
 wire [4:0] bx=px[4:0]-xy[4:0],by0=py[4:0]-xy[20:16];
 wire [12:0] bu=bx*ink[7:0]+(ink[7:0]>>1),bv=by0*ink[7:0]+(ink[7:0]>>1);
 wire [3:0] u=bird?(bu[10:7]^{4{ink[27]}}):bx[3:0];
 wire [3:0] t=bird?bv[10:7]:by0[3:0];
 always @(posedge clk) if(sprite && (prepare || drawing)) begin
    texel_game<=sprites[{ink[14:8],t,u}];
    texel_desk<=icons[{icon_id,t,u}];
 end
 wire busy=drawing || pending || prepare || active;
 wire start=store && !busy && wstrb==15 && offset==`G_CMD && wdata==`G_RING && art_loaded &&
      xy[15:0]<1024 && xy[31:16]>=118 && xy[31:16]<=458;
 wire pwrite,pdone,perror;
 wire [14:0] ptr;
 wire [7:0] pcolor;
 ring_reader pano(clk,reset,start,xy[9:0],xy[25:16],active,req,ack,cmd,ret,take,reply,pwrite,ptr,pcolor,pdone,perror);
 function [7:0] feather;
    input [7:0] c;
    input [2:0] kind;
    begin
      feather=c;
      case(kind)
       1:if(c==11)feather=15;
       2:if(c==7)feather=123;else if(c==6)feather=49;else if(c==11)feather=9;
       3:if(c==7)feather=31;else if(c==6)feather=5;else if(c==11)feather=8;
       4:if(c==7)feather=253;else if(c==6)feather=9;else if(c==11)feather=4;else if(c==0)feather=1;
       5:feather=7;
      endcase
    end
 endfunction
 assign publish=pending;
 assign level=queued_dim;
 assign page=!front;
 wire [14:0] logical_addr={1'b0,y,7'b0}+{3'b0,y,5'b0}+x;
 wire wr=drawing && !reset && (!sprite || texel!=ink[23:16]);
 wire [7:0] pixel=sprite?(bird?feather(texel,ink[26:24]):texel):word4?text_pixel:ink[7:0];
 // Full repaint before publication. The two display pages live in DDR.
 (* ram_style="block" *) reg [7:0] canvas[0:19199];
 always @(posedge clk) begin
    if(pwrite || wr)canvas[pwrite?ptr:logical_addr]<=pwrite?pcolor:pixel;
    dma_byte<=canvas[dma_index];
 end
 always @* begin
    case(offset)
      `G_STATUS:rdata={20'b0,err,!front,frame,graphics,front,pending,|err,done,busy};
      `G_DIM:rdata=dim;
      `G_XY:rdata=xy;
      `G_WH:rdata=wh;
      `G_INK:rdata=ink;
      `G_FRAME:rdata=frames;
      `G_FLIPS:rdata=flips;
      default:rdata=0;
    endcase
 end
 always @(posedge clk) begin
    if(reset) begin
       dim<=16;queued_dim<=16;
       xy<=0;wh<=0;ink<=0;frames<=0;flips<=0;front<=0;graphics<=0;
       pending<=0;done<=0;err<=0;drawing<=0;prepare<=0;sprite<=0;bird<=0;word4<=0;x<=0;y<=0;left<=0;last_x<=0;last_y<=0;
    end else begin
       if(pdone)done<=1;
       if(perror)err<=`G_BAD_VIEW;
       if(boundary) begin
          frames<=frames+1;
          if(pending && presented && !abort) begin
             dim<=queued_dim;
             pending<=0;front<=!front;flips<=flips+1;graphics<=1;done<=1;
          end
       end
       if(prepare) begin
          prepare<=0;
          if(empty) done<=1;
          else begin
             drawing<=1;x<=start_x;left<=start_x;y<=start_y;
             last_x<=rx>=160?159:rx[7:0]-1'b1;
             last_y<=by>=120?119:by[6:0]-1'b1;
          end
       end
       if(drawing) begin
          if(x<last_x) x<=x+1'b1;
          else if(y<last_y) begin y<=y+1'b1;x<=left;end
          else begin drawing<=0;done<=1;end
       end
       if(abort) begin
          queued_dim<=16;
          // Cancel only unpublished work. A coincident back write is harmless.
          pending<=0;prepare<=0;drawing<=0;done<=0;err<=0;
          bird<=0;word4<=0;sprite<=0;
       end else if(store && !((pending || active) && offset==`G_ABORT)) begin
          if(busy) err<=`G_OCCUPIED;
          else if(wstrb!=15 || offset[1:0]!=0) err<=`G_BAD_WRITE;
          else case(offset)
             12'h024,12'h028,12'h02c:if(art_loaded)err<=`G_BAD_WRITE;
             `G_DIM:if(wdata<=16)queued_dim<=wdata[4:0];else err<=`G_BAD_WRITE;
             `G_XY:xy<=wdata;
             `G_WH:wh<=wdata;
             `G_INK:ink<=wdata;
             `G_CMD:begin
                done<=0;sprite<=0;word4<=0;bird<=0;
                case(wdata)
                   `G_ACK:err<=0;
                   `G_FLIP:pending<=1;
                   `G_CLEAR:begin
                      x<=0;y<=0;left<=0;last_x<=159;last_y<=119;drawing<=1;
                   end
                   `G_SPRITE:begin
                      if(ink[15:8]>=131) err<=`G_BAD_ID;
                      else if(wh[15:0]==0 || wh[31:16]==0 || wh[15:0]>16 || wh[31:16]>16)
                         err<=`G_BAD_SIZE;
                      else begin prepare<=1;sprite<=1;end
                   end
                   `G_WORD:begin
                      if(|(wh & 32'h80808080)) err<=`G_BAD_ID;
                      else begin prepare<=1;word4<=1;end
                   end
                   `G_RING:if(!start)err<=`G_BAD_VIEW;
                   `G_BIRD:begin
                      if(ink[15:8]>1 || ink[26:24]>5)err<=`G_BAD_ID;
                      else if(wh[15:0]!=wh[31:16] || wh[15:0]<10 || wh[15:0]>22)err<=`G_BAD_SIZE;
                      else begin prepare<=1;sprite<=1;bird<=1;end
                   end
                   `G_RECT:begin
                      if(wh[15:0]==0 || wh[31:16]==0) err<=`G_BAD_SIZE;
                      else prepare<=1;
                   end
                   `G_PLOT:begin
                      if(xy[15:0]<160 && xy[31:16]<120) begin
                         x<=xy[7:0];y<=xy[22:16];last_x<=xy[7:0];last_y<=xy[22:16];drawing<=1;
                      end else done<=1;
                   end
                   default:err<=`G_BAD_CMD;
                endcase
             end
             default:err<=`G_BAD_WRITE;
          endcase
       end
    end
 end
endmodule
