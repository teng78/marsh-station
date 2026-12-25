`timescale 1ns/1ps
`include "h1_map.vh"
// Local command = {write, LEN, aligned system address, WSTRB, 128 bit data}.
// Local reply = {last, RESP, 128 bit data}. Read bursts, masked single writes.
// One owner through B or the accepted RLAST. The result register isolates
// downstream backpressure. On a protocol/timeout fault reset the entire link.
module fabric #(parameter integer TIMEOUT=8125000)(
    input wire clk,resetn,calibrated,
    input wire [2:0] req, output reg [2:0] grant,
    input wire [2:0][180:0] cmd,
    output reg [2:0] valid, input wire [2:0] ready, output reg [130:0] reply,
    output reg [3:0] fault, output reg [31:0] completed,
    output wire [3:0] id,output reg [26:0] addr, output wire [7:0] len,
    output wire awvalid, input wire awready,
    output reg [127:0] wdata, output reg [15:0] wstrb,
    output wire wlast, wvalid, input wire wready,
    input wire [3:0] bid, input wire [1:0] bresp, input wire bvalid, output wire bready,
    output wire arvalid, input wire arready,
    input wire [3:0] rid, input wire [1:0] rresp, input wire [127:0] rdata,
    input wire rlast, rvalid, output wire rready
);
    localparam IDLE=0,CHECK=1,AW=2,B=3,AR=4,R=5,OUT=6;
    reg [2:0] state;
    reg [1:0] owner,next_owner,who;
    reg [3:0] left;
    reg [31:0] address,wait_count;
    reg writing,sent_aw,sent_w;
    always @* begin
        case(next_owner)
            0:who=req[0]?0:req[1]?1:2;
            1:who=req[1]?1:req[2]?2:0;
            default:who=req[2]?2:req[0]?0:1;
        endcase
        grant=0;
        if(resetn && !fault && state==IDLE && calibrated && |req)grant[who]=1;
        valid=0;
        if(resetn && !fault && state==OUT)valid[owner]=1;
    end
    wire up=resetn && !fault;
    assign id={2'b0,owner};
    assign len={4'b0,left};
    assign awvalid=up && state==AW && !sent_aw;
    assign wvalid=up && state==AW && !sent_w;
    assign wlast=1;
    assign bready=up && state==B;
    assign arvalid=up && state==AR;
    // Consume a buffered beat while replacing it with the next one.
    // Keep the rotating grant between transactions; no client can starve.
    assign rready=up && (state==R || (state==OUT && !reply[130] && ready[owner]));
    wire ah=awvalid && awready;
    wire wh=wvalid && wready;
    wire progress=state==IDLE || state==CHECK || ah || wh || (bvalid && bready) ||
                  (arvalid && arready) || (rvalid && rready) || |(valid & ready);
    wire [32:0] last_byte={1'b0,address}+{25'b0,left,4'hf};
    wire illegal=address[3:0]!=0 || address<`H1_DDR_BASE || last_byte>={1'b0,`H1_DDR_END} ||
                 address[31:12]!=last_byte[31:12] || (writing && (left!=0 || wstrb==0));
    always @(posedge clk) begin
        if(!resetn) begin
            state<=IDLE; next_owner<=0; owner<=0; wait_count<=0; completed<=0;
            fault<=0; reply<=0; address<=0; addr<=0; writing<=0; left<=0;
            wstrb<=0; wdata<=0; sent_aw<=0; sent_w<=0;
        end else if(!fault) begin
            if(progress)wait_count<=0;
            else if(wait_count==TIMEOUT-1)fault<=1;
            else wait_count<=wait_count+1;
            if(!calibrated && state!=IDLE)fault<=2;
            case(state)
              IDLE:if(|grant)begin
                  owner<=who;
                  next_owner<=who==2 ? 0 : who+1;
                  {writing,left,address,wstrb,wdata}<=cmd[who];
                  state<=CHECK;
              end
              CHECK:begin
                  if(illegal)begin reply<={1'b1,2'b11,128'b0}; state<=OUT; end
                  else begin
                      addr<=address[26:0]; sent_aw<=0; sent_w<=0; state<=writing?AW:AR;
                  end
              end
              AW:begin
                  if(ah)sent_aw<=1;
                  if(wh)sent_w<=1;
                  if((sent_aw || ah) && (sent_w || wh))state<=B;
              end
              B:if(bvalid)begin
                  if(bid!=id)fault<=3;
                  else begin reply<={1'b1,bresp,128'b0}; state<=OUT; end
              end
              AR:if(arready)state<=R;
              R:if(rvalid)begin
                  if(rid!=id || rlast!=(left==0))fault<=4;
                  else begin reply<={rlast,rresp,rdata}; state<=OUT; end
              end
              OUT:if(ready[owner])begin
                  if(reply[130])begin completed<=completed+1;state<=IDLE;end
                  else begin
                      left<=left-1;
                      if(rvalid)begin
                          if(rid!=id || rlast!=(left==1))fault<=4;
                          else reply<={rlast,rresp,rdata};
                      end else state<=R;
                  end
              end
              default:fault<=5;
            endcase
        end
    end
endmodule
