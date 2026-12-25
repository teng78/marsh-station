`timescale 1ns/1ps
`include "image.vh"
// Model a separate SPI device initialized via the JTAG bitstream. No pin
// bridge exists between this model and the physical S2FS chip. Mode 0.
module boot_flash_model(input wire clk,reset,cs,sck,mosi,output wire miso,
 output reg bad,output reg [15:0] reads);
  (* rom_style="block" *) reg [31:0] image[0:16383];
  (* rom_style="distributed" *) reg [31:0] extension[0:((`MUSIC_OFFSET-65536)/4)-1];
  (* rom_style="block" *) reg [71:0] music0[0:16383],music1[0:2047];
  initial begin
      $readmemh("boot/extension.hex",extension);
      $readmemh("boot/music_base.hex",music0);
      $readmemh("boot/music_tail.hex",music1);
  end
  // Registered sparse texture lookup settles within the 10-cycle SPI bit.
  (* rom_style="block" *) reg [11:0] m64[0:`MAP64-1],m16[0:`MAP16-1],m4[0:`MAP4-1];
  (* rom_style="block" *) reg [31:0] words[0:`WORDS-1];
  initial begin
      $readmemh("boot/r64.hex",m64); $readmemh("boot/r16.hex",m16);
      $readmemh("boot/r4.hex",m4); $readmemh("boot/rwords.hex",words);
  end
  reg [11:0] a64,a16,a4;
  reg [31:0] tex;
  initial $readmemh("boot/prefix.hex",image);
  reg was,reading;
  reg [5:0] n;
  reg [31:0] header,q;
  reg [23:0] address;
  reg [2:0] bit_no;
  wire [31:0] request={header[30:0],mosi};
  wire [4:0] lane={address[1:0],~bit_no};
  wire [23:0] rel=address-`PREFIX;
  reg [31:0] ext_q;
  wire [31:0] source_word=address>=`PREFIX?tex:address[16]?ext_q:q;
  // Exact integer /9 on 0..162559. At least nine fabric clocks per
  // SPI bit. Address and data pipeline therefore settles before sampling.
  wire [17:0] song_addr=address-`MUSIC_OFFSET;
  reg [35:0] product;
  wire [14:0] line_idx=product[35:21];
  reg [71:0] m0_q,m1_q,chunk;
  reg [3:0] byte_idx;
  reg high;
  reg [7:0] sample;
  always @(posedge clk)begin
     product<=song_addr*18'd233017;
     byte_idx<=song_addr[3:0]-(line_idx[3:0]+{line_idx[0],3'b0});
     high<=line_idx[14];
     m0_q<=music0[line_idx[13:0]];m1_q<=music1[line_idx[10:0]];
     chunk<=high?m1_q:m0_q;
     sample<=chunk[byte_idx*8+:8];
  end
  wire packed_byte=address>=`MUSIC_OFFSET && address<`PREFIX;
  assign miso=reading?(packed_byte?sample[~bit_no]:source_word[lane]):1'b1;
  always @(posedge clk)begin
      q<=image[address[15:2]];ext_q<=extension[address[15:2]];
      a64<=m64[rel[18:6]];
      a16<=m16[{a64,rel[5:4]}];
      a4<=m4[{a16,rel[3:2]}];
      tex<=words[a4];
      was<=sck;
      if(reset)begin bad<=0;reads<=0;end
      if(cs || reset)begin n<=0;reading<=0;address<=0;bit_no<=0;end
      else if(sck && !was)begin
         if(!reading)begin
            header<=request;
            if(n==31)begin
               if(request[31:24]!=8'h03 || |request[7:0] || request[23:0]>=`IMAGE_SIZE)bad<=1;
               else begin address<=request[23:0];bit_no<=0;reading<=1;reads<=reads+1'b1;end
            end else n<=n+1'b1;
         end else begin
            bit_no<=bit_no+1'b1;
            if(bit_no==7)address<=address+1'b1;
         end
      end
  end
endmodule

// A page request is possible only while the program runs in Boot ROM.
module boot_port(input wire clk,rstn,wr,input wire [31:0] addr,data,pc,
 input wire [3:0] mask,output reg [31:0] value,output reg sealed,
 output wire [15:0] reads,output reg [31:0] elapsed,input wire [31:0] cycles);
 wire selected=addr[31:12]==20'h00802 && pc<32'h4000 && !sealed;
 wire busy,done,error,bad,ss,sck,mosi,miso;
 reg go,rejected;
 reg [15:0] page;
 wire [31:0] word_data;
 boot_reader rd(.clk(clk),.reset(!rstn || sealed),.go(go),.kind(3'd3),.page(page),
    .index(addr[7:2]),.dout(word_data),.busy(busy),.done(done),.error(error),
    .cs(ss),.sck(sck),.mosi(mosi),.miso(miso));
 boot_flash_model model(clk,!rstn,ss,sck,mosi,miso,bad,reads);
 always @(posedge clk)begin
    go<=0;
    if(!rstn)begin page<=0;sealed<=0;rejected<=0;elapsed<=0;end
    else if(selected && wr)begin
       if(mask!=15 || busy || go)rejected<=1;
       else if(addr[11:0]==0 && data<(`IMAGE_SIZE/256))begin page<=data[15:0];go<=1;end
       else if(addr[11:0]==8 && data==32'h42544f4b && !bad && !rejected && !error)begin
           sealed<=1;elapsed<=cycles;
       end else rejected<=1;
    end
 end
 always @* begin
    value=0;
    if(selected)case(addr[11:0])
       0:value={30'd0,bad||error||rejected,busy||go};
       4:value=`IMAGE_SIZE;
       default:if(addr[11:8]==1 && !busy)value=word_data;
    endcase
 end
endmodule
