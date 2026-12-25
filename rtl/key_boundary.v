`timescale 1ns/1ps
// Reassemble E0/F0 before dispatch. Never feed an orphan prefix across modes.
// Physical down bits survive application changes, unlike the consumer queues.
module key_boundary(input clk,reset,flush,input [1:0] owner,
 input [7:0] raw,input valid,error,output [7:0] code,output strobe,output fault,output any_down);
 reg [255:0] down,blocked;
 assign any_down=|down;
 reg ext,rel;
 reg [2:0] pause_left;
 reg [18:0] ticks;
 reg [23:0] bytes;
 reg [1:0] left;
 wire prefix=ext || rel || |pause_left;
 wire expire=prefix && ticks==499999 && !valid;
 wire bad=error || expire;
 wire [7:0] id={ext,raw[6:0]};
 wire use_id=!raw[7];
 wire repeat_key=use_id && !rel && down[id] &&
                 (blocked[id] || owner!=2 || raw==8'h5a);
 assign code=bytes[7:0];
 assign strobe=(left!=0) && !flush && !reset;
 assign fault=bad && !flush;
 always @(posedge clk)begin
    if(reset)begin
       down<=0;blocked<=0;ext<=0;rel<=0;left<=0;pause_left<=0;ticks<=0;
    end else begin
       if(flush)begin blocked<=down;left<=0;end
       else if(left!=0)begin left<=left-1;bytes<={8'b0,bytes[23:8]};end
       if(!prefix || valid || bad)ticks<=0;else ticks<=ticks+1;
       if(bad)begin ext<=0;rel<=0;pause_left<=0;down<=0;blocked<=0;left<=0;end
       else if(valid) begin
          if(pause_left!=0)pause_left<=pause_left-1;
          else if(raw==8'he1)begin pause_left<=7;ext<=0;rel<=0;end
          else if(raw==8'he0)ext<=1;
          else if(raw==8'hf0)rel<=1;
          else begin
             if(use_id)begin
                 down[id]<=!rel;
                 if(rel || flush)blocked[id]<=!rel;
             end
             if(!repeat_key && !flush)begin
                if(ext && rel)begin bytes<={raw,16'hf0e0};left<=3;end
                else if(ext || rel)begin bytes<={8'b0,raw,ext?8'he0:8'hf0};left<=2;end
                else begin bytes<={16'b0,raw};left<=1;end
             end
             ext<=0;rel<=0;
          end
       end
    end
 end
endmodule
