`timescale 1ns/1ps
// PS/2 Set-2 receiver and ASCII decoder. Raw inputs synchronized; clock filtered.
module keyboard_rx(input clk,reset, input ps2_clk,ps2_data,
 output [7:0] scan_code, output scan_valid, output scan_error,input tx,output fall,sd,sc);
 (* ASYNC_REG="TRUE" *) reg [1:0] cs,ds;
 reg [3:0] filter; // 80 ns at 50 MHz
 reg filtered, previous;
 reg [3:0] count;
 reg [10:0] bits;
 reg [19:0] timeout;
 // Same sampling edge as B01. Consumers capture these strobes on clk.
 assign sd=ds[1];assign sc=filtered;assign fall=previous && !filtered;
 wire falling=previous && !filtered;
 wire complete=falling && count==10;
 wire expired=count!=0 && timeout==20'd499999;
 wire good=ds[1] && (^bits[9:1]);
 assign scan_code=bits[8:1];
 assign scan_valid=!reset && !tx && complete && good && !expired;
 assign scan_error=!reset && !tx && (expired || (complete && !good));
 always @(posedge clk) begin
  if(reset) begin
   cs<=3; ds<=3; filter<=4'hf; filtered<=1; previous<=1;
   count<=0; bits<=0; timeout<=0;
  end else begin
   cs<={cs[0],ps2_clk}; ds<={ds[0],ps2_data};
   filter<={filter[2:0],cs[1]};
   if(&filter) filtered<=1; else if(~|filter) filtered<=0;
   previous<=filtered;
   if(expired || tx) begin count<=0; timeout<=0; end
   else if(falling) begin
    timeout<=0;
    if(count==0) begin if(!ds[1]) begin bits[0]<=0; count<=1; end end
    else if(count<10) begin bits[count]<=ds[1]; count<=count+1; end
    else count<=0;
   end else if(count!=0) timeout<=timeout+1;
  end
 end
endmodule

module keyboard_ascii(input clk,reset,input [7:0] scan,input scan_valid,scan_error,
 output reg [7:0] ascii, output reg valid, output reg frame_error);
 reg release_code,extended,shift_l,shift_r,caps;
 reg [7:0] character;
 wire shift=shift_l|shift_r;
 always @* begin
  character=0;
  case(scan)
   8'h1c:character="a"; 8'h32:character="b"; 8'h21:character="c";
   8'h23:character="d"; 8'h24:character="e"; 8'h2b:character="f";
   8'h34:character="g"; 8'h33:character="h"; 8'h43:character="i";
   8'h3b:character="j"; 8'h42:character="k"; 8'h4b:character="l";
   8'h3a:character="m"; 8'h31:character="n"; 8'h44:character="o";
   8'h4d:character="p"; 8'h15:character="q"; 8'h2d:character="r";
   8'h1b:character="s"; 8'h2c:character="t"; 8'h3c:character="u";
   8'h2a:character="v"; 8'h1d:character="w"; 8'h22:character="x";
   8'h35:character="y"; 8'h1a:character="z";
   8'h45:character=shift?")":"0"; 8'h16:character=shift?"!":"1";
   8'h1e:character=shift?"@":"2"; 8'h26:character=shift?"#":"3";
   8'h25:character=shift?"$":"4"; 8'h2e:character=shift?"%":"5";
   8'h36:character=shift?"^":"6"; 8'h3d:character=shift?"&":"7";
   8'h3e:character=shift?"*":"8"; 8'h46:character=shift?"(":"9";
   8'h29:character=32; 8'h5a:character=10; 8'h66:character=8;
   8'h4e:character=shift?"_":"-"; 8'h55:character=shift?"+":"=";
   8'h4c:character=shift?":":";"; 8'h52:character=shift?8'h22:8'h27;
   8'h41:character=shift?"<":","; 8'h49:character=shift?">":".";
   8'h4a:character=shift?"?":"/";
  endcase
  if(character>="a" && character<="z" && (shift^caps)) character=character-32;
 end
 always @(posedge clk) begin
  if(reset) begin
   release_code<=0; extended<=0; shift_l<=0; shift_r<=0; caps<=0;
   ascii<=0; valid<=0; frame_error<=0;
  end else begin
   valid<=0; frame_error<=scan_error;
   if(scan_error) begin release_code<=0; extended<=0; end
   else if(scan_valid) begin
      if(scan==8'he0) extended<=1;
      else if(scan==8'hf0) release_code<=1;
      else begin
       if(!extended && scan==8'h12) shift_l<=!release_code;
       else if(!extended && scan==8'h59) shift_r<=!release_code;
       else if(!extended && scan==8'h58 && !release_code) caps<=!caps;
       else if(!release_code) begin
        if(extended && scan==8'h71) begin ascii<=8; valid<=1; end // Delete
        else if((!extended || scan==8'h5a) && character!=0) begin ascii<=character; valid<=1; end
       end
       release_code<=0; extended<=0;
      end
   end
  end
 end
endmodule

// Preserve the original standalone interface for tb_keyboard.
module keyboard(input clk,reset,ps2_clk,ps2_data,
 output [7:0] ascii,output valid,frame_error);
 wire [7:0] code;
 wire rx_valid,rx_error;
 keyboard_rx rx(clk,reset,ps2_clk,ps2_data,code,rx_valid,rx_error,1'b0,,,);
 keyboard_ascii decode(clk,reset,code,rx_valid,rx_error,ascii,valid,frame_error);
endmodule
