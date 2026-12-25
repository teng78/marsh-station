`timescale 1ns/1ps
// Multicycle RV32I. All logic uses clk100; ce controls architectural progress.
// Aligned little-endian accesses. Unsupported/misaligned operations latch fault.
module rv32_core(input clk, reset, ce,
 output reg [31:0] pc, input [31:0] insn,
 output reg [31:0] addr, wdata, output reg [3:0] wstrb,
 input [31:0] rdata, output reg fault,
 output [2:0] debug_state);
 localparam FETCH=0, EXEC=1, LOAD_WAIT=2, LOAD_FIN=3, STORE=4;
 reg [2:0] state;
 assign debug_state=state;
 reg [31:0] regs[0:31];
 wire [6:0] op=insn[6:0];
 wire [2:0] f3=insn[14:12];
 wire [6:0] f7=insn[31:25];
 wire [4:0] rd=insn[11:7];
 wire [31:0] a=insn[19:15]==0 ? 0 : regs[insn[19:15]];
 wire [31:0] b=insn[24:20]==0 ? 0 : regs[insn[24:20]];
 wire [31:0] ii={{20{insn[31]}},insn[31:20]};
 wire [31:0] si={{20{insn[31]}},insn[31:25],insn[11:7]};
 wire [31:0] bi={{19{insn[31]}},insn[31],insn[7],insn[30:25],insn[11:8],1'b0};
 wire [31:0] ji={{11{insn[31]}},insn[31],insn[19:12],insn[20],insn[30:21],1'b0};
 reg [31:0] result, nextpc, effective, shifted;
 reg take, write_rd, bad;
 reg [4:0] load_rd;
 reg [2:0] load_f3;
 integer i;
 always @* begin
  result=0; nextpc=pc+4; effective=0; take=0; write_rd=0; bad=0;
  case(op)
   7'h37: begin result={insn[31:12],12'b0}; write_rd=1; end
   7'h17: begin result=pc+{insn[31:12],12'b0}; write_rd=1; end
   7'h6f: begin result=pc+4; nextpc=pc+ji; write_rd=1; end
   7'h67: begin result=pc+4; nextpc=(a+ii)&32'hfffffffe; write_rd=1; if(f3!=0) bad=1; end
   7'h63: begin
    case(f3)
     0: take=a==b; 1: take=a!=b;
     4: take=$signed(a)<$signed(b); 5: take=$signed(a)>=$signed(b);
     6: take=a<b; 7: take=a>=b; default: bad=1;
    endcase
    if(take) nextpc=pc+bi;
   end
   7'h13: begin
    write_rd=1;
    case(f3)
     0: result=a+ii; 2: result={31'b0,$signed(a)<$signed(ii)};
     3: result={31'b0,a<ii}; 4: result=a^ii;
     6: result=a|ii; 7: result=a&ii;
     1: begin result=a<<insn[24:20]; if(f7!=0) bad=1; end
     5: begin
      if(f7==7'h20) result=$signed(a)>>>insn[24:20];
      else if(f7==0) result=a>>insn[24:20]; else bad=1;
     end
    endcase
   end
   7'h33: begin
    write_rd=1;
    case(f3)
     0: if(f7==0) result=a+b; else if(f7==7'h20) result=a-b; else bad=1;
     1: result=a<<b[4:0]; 2: result={31'b0,$signed(a)<$signed(b)};
     3: result={31'b0,a<b}; 4: result=a^b;
     5: if(f7==7'h20) result=$signed(a)>>>b[4:0]; else result=a>>b[4:0];
     6: result=a|b; 7: result=a&b;
    endcase
    if(f3!=0 && f3!=5 && f7!=0) bad=1;
    if(f3==5 && f7!=0 && f7!=7'h20) bad=1;
   end
   7'h03: begin
    effective=a+ii;
    if(f3!=0 && f3!=1 && f3!=2 && f3!=4 && f3!=5) bad=1;
    if((f3==1 || f3==5) && effective[0]) bad=1;
    if(f3==2 && effective[1:0]!=0) bad=1;
   end
   7'h23: begin
    effective=a+si;
    if(f3>2) bad=1;
    if(f3==1 && effective[0]) bad=1;
    if(f3==2 && effective[1:0]!=0) bad=1;
   end
   7'h0f: begin if(f3!=0) bad=1; end // FENCE: single core, ordered bus
   default: bad=1; // no CSR, traps, M, A, or C extensions
  endcase
  if(nextpc[1:0]!=0) bad=1;
  shifted=rdata >> {addr[1:0],3'b000};
 end
 always @(posedge clk) begin
  if(reset) begin
   pc<=0; state<=FETCH; addr<=0; wdata<=0; wstrb<=0; fault<=0;
   load_rd<=0; load_f3<=0;
   for(i=0;i<32;i=i+1) regs[i]<=0;
  end else if(ce && !fault) begin
   regs[0]<=0;
   case(state)
    FETCH: state<=EXEC; // synchronous instruction ROM has settled
    EXEC: begin
     if(bad) fault<=1;
     else begin
      if(write_rd && rd!=0) regs[rd]<=result;
      if(op==7'h03) begin
       addr<=effective; load_rd<=rd; load_f3<=f3; state<=LOAD_WAIT;
      end else if(op==7'h23) begin
       addr<=effective; wdata<=b << {effective[1:0],3'b000};
       case(f3)
        0: wstrb<=4'b0001 << effective[1:0];
        1: wstrb<=4'b0011 << effective[1:0];
        2: wstrb<=4'b1111;
       endcase
       state<=STORE;
      end else state<=FETCH;
      pc<=nextpc;
     end
    end
    LOAD_WAIT: state<=LOAD_FIN;
    LOAD_FIN: begin
     if(load_rd!=0) case(load_f3)
      0: regs[load_rd]<={{24{shifted[7]}},shifted[7:0]};
      1: regs[load_rd]<={{16{shifted[15]}},shifted[15:0]};
      2: regs[load_rd]<=shifted;
      4: regs[load_rd]<={24'b0,shifted[7:0]};
      5: regs[load_rd]<={16'b0,shifted[15:0]};
     endcase
     state<=FETCH;
    end
    STORE: begin wstrb<=0; state<=FETCH; end
    default: fault<=1;
   endcase
  end
 end
endmodule
