`timescale 1ns/1ps
`include "h1_map.vh"
// Split I/D, 128 direct-mapped 64-byte lines per side. One blocking CPU port.
// No dirty data. Every store waits for B and merges into a matching D line.
// FENCE in the student core is used as a conservative whole-cache barrier.
module h13_cache #(parameter ENABLE=1)(
    input wire clk,resetn,fetch,invalidate,
    input wire req,output wire accept,input wire [180:0] cmd,
    output wire result,input wire take,output reg [130:0] reply,
    output wire send,input wire sent,output wire [180:0] downstream,
    input wire incoming,output wire pop,input wire [130:0] response,
    output reg [31:0] ihit,imiss,dhit,dmiss,uncached,stores,fences
);
    localparam IDLE=0,LOOK=1,SEND=2,BEAT=3,RETURN=4;
    reg [2:0] state;
    reg [180:0] saved;
    reg fill,merge,bad;
    reg [1:0] beat;
    reg [7:0] index;
    reg [255:0] valid;
    (* ram_style="distributed" *) reg [13:0] tags[0:255];
    // 1024 x 128 bits. Four RAMB36, twice the usable space of the old
    // 256 x 256 organisation. A miss fetches both halves in one burst.
    (* ram_style="block" *) reg [127:0] lines[0:1023];
    reg [127:0] q,requested;
    wire [31:0] addr=saved[175:144];
    wire [7:0] key={fetch,cmd[156:150]};
    wire cached=ENABLE && ((addr>=`H1_CODE_BASE && addr<`H1_FB0_BASE) ||
                           (addr>=`H1_USER_BASE && addr<`H1_USER_END));
    wire hit=valid[index] && tags[index]==addr[26:13];
    assign accept=state==IDLE && resetn && !invalidate;
    assign result=state==RETURN;
    assign send=state==SEND;
    assign pop=state==BEAT;
    assign downstream=fill ? {1'b0,4'd3,addr[31:6],6'b0,144'b0} : saved;
    wire good=response[129:128]==0 && response[130]==(beat==3);
    wire arrival=resetn && incoming && pop;
    wire update=merge && response[130:128]==3'b100;
    wire [9:0] dest={index,fill?beat:addr[5:4]};
    wire [127:0] merged;
    for(genvar k=0;k<16;k=k+1)begin: lane
       assign merged[k*8+:8]=saved[128+k]?saved[k*8+:8]:q[k*8+:8];
    end
    always @(posedge clk)begin
        if(req && accept)q<=lines[{key,cmd[149:148]}];
        if(arrival && (fill || update))lines[dest]<=fill?response[127:0]:merged;
        if(arrival && fill && beat==3 && good && !bad)tags[index]<=addr[26:13];
    end
    always @(posedge clk)begin
        if(!resetn)begin
            state<=IDLE;valid<=0;reply<=0;index<=0;fill<=0;merge<=0;bad<=0;beat<=0;
            ihit<=0;imiss<=0;dhit<=0;dmiss<=0;uncached<=0;stores<=0;fences<=0;
        end else begin
            if(invalidate)begin valid<=0;fences<=fences+1;end
            case(state)
              IDLE:if(req && accept)begin
                  saved<=cmd;index<=key;state<=LOOK;fill<=0;merge<=0;bad<=0;beat<=0;
              end
              LOOK:begin
                  if(saved[180])begin
                      stores<=stores+1;
                      if(cached && hit)begin valid[index]<=0;merge<=1;end
                      state<=SEND;
                  end else if(!cached)begin uncached<=uncached+1;state<=SEND;end
                  else if(hit)begin
                      reply<={3'b100,q};state<=RETURN;
                      if(index[7])ihit<=ihit+1;else dhit<=dhit+1;
                  end else begin
                      valid[index]<=0;fill<=1;state<=SEND;
                      if(index[7])imiss<=imiss+1;else dmiss<=dmiss+1;
                  end
              end
              SEND:if(sent)state<=BEAT;
              BEAT:if(incoming)begin
                  if(!fill)begin
                      if(update)valid[index]<=1;
                      reply<=response;state<=RETURN;
                  end else begin
                      if(addr[5:4]==beat)requested<=response[127:0];
                      if(!good)bad<=1;
                      beat<=beat+1'b1;
                      if(response[130] || beat==3)begin
                          if(good && !bad)begin
                              valid[index]<=1;
                              reply<={3'b100,beat==addr[5:4]?response[127:0]:requested};
                          end else reply<={3'b110,128'b0};
                          state<=RETURN;
                      end
                  end
              end
              RETURN:if(take)state<=IDLE;
              default:state<=IDLE;
            endcase
        end
    end
    // synthesis translate_off
    always @(posedge clk)if(resetn && invalidate && state!=IDLE)$fatal(1,"barrier with an unretired request");
    // synthesis translate_on
endmodule
