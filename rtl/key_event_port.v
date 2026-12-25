`timescale 1ns/1ps
// Local byte offsets in the existing keyboard page, 0x0030_0000.
// The CPU presents addresses on idle and wait cycles too. Only a qualified
// full-word STORE to CMD can acknowledge a head or change mode.
module key_event_port(
 input clk,reset,
 input [7:0] scan_code, input scan_valid,scan_error,
 input [19:0] offset, input store, input [3:0] wstrb, input [31:0] wdata,
 output reg [31:0] read_data
);
 localparam [19:0] STATUS=20'h10, PEEK=20'h14, CMD=20'h18;
 localparam [31:0] POP=1, REARM=2, DISABLE=4;
 wire command=store && offset==CMD && wstrb==4'hf;
 wire rearm=command && wdata==REARM;
 wire disable_events=command && wdata==DISABLE;
 reg enabled;
 always @(posedge clk) begin
   if(reset || disable_events) enabled<=0;
   else if(rearm) enabled<=1;
 end
 wire flush=!enabled || rearm || disable_events;
 wire overflow,protocol_error,valid,down;
 wire [8:0] key_id;
 wire [511:0] held;
 wire resync=overflow || protocol_error;
 wire available=enabled && valid && !resync;
 wire pop=command && wdata==POP && available;
 // Do not replay stale events after a dropped break. Quarantine until the
 // consumer cancels all active actions and starts a clean epoch with REARM.
 ps2_key_events events(
   .clk(clk),.reset(reset),.mode_change(flush),
   .scan_valid(scan_valid && !resync),.scan_code(scan_code),.scan_error(scan_error && !resync),
   .event_valid(valid),.event_ready(pop),.event_down(down),.event_key(key_id),
   .held(held),.overflow(overflow),.protocol_error(protocol_error)
 );
 always @* begin
   read_data=0;
   if(offset[19:2]==STATUS[19:2])
     read_data={27'b0,enabled,resync,protocol_error,overflow,available};
   else if(offset[19:2]==PEEK[19:2] && available)
     read_data={1'b1,21'b0,down,key_id};
   else if(offset[19:5]>=1 && offset[19:5]<=2 && enabled && !resync)
     // 0x20..0x5c, 16 words. Index 0x20 -> word 0, 0x40 -> word 8.
     read_data=held[{offset[6],offset[4:2],5'b00000} +: 32];
 end
endmodule
