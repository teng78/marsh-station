`timescale 1ns/1ps
`include "h1_map.vh"
// The student core is unchanged. Only assert CE on the execution step or
// once the corresponding fetch, load or store is guaranteed to complete.
module h13_cpu #(parameter ROMFILE="h13/fw/rom.hex")(
    input wire shell_access,classic_access,video_ready,sealed,output wire io_wr, output wire [31:0] io_addr,io_data,output wire [3:0] io_mask,
    input wire [31:0] io_read,
    input wire clk,resetn,calibrated, output wire req,input wire accept,
    output wire [180:0] cmd,input wire result,output wire take,input wire [130:0] reply,
    output wire [31:0] pc,led_word,cycles,output reg [31:0] issues,retired,stalls,
    output wire is_fetch,barrier,output wire [3:0] fault,output reg [31:0] fault_addr
);
    localparam FETCH=0,EX=1,LD=2,FIN=3,ST=4;
    localparam IDLE=0,SEND=1,WAIT_R=2,RET=3,LWRITE=4,LB=5,LREAD=6,LR=7;
    reg [2:0] state;
    wire [2:0] stage;
    wire [31:0] a,wd;
    wire [3:0] ws;
    wire core_fault;
    reg [3:0] err;
    reg tick;
    wire fetch=stage==FETCH;
    wire load=stage==LD;
    wire store=stage==ST;
    wire access=fetch || load || store;
    wire [31:0] addr=fetch ? pc : a;
    wire rom=addr<`H1_BOOT_END;
    wire sram=addr>=`H1_SRAM_BASE && addr<`H1_SRAM_END;
    wire ddr=addr[31];
    wire local_ok=(rom && !store) || (sram && !fetch);
    wire [31:0] word_addr={addr[31:2],2'b0};
    wire cpu_ce=tick && !fault && resetn && ((state==IDLE && (!access || local_ok)) || state==RET);
    assign is_fetch=fetch;
    assign fault=core_fault ? 4'hf : err;
    reg [31:0] read_value;
    reg [1:0] src;
    (* ram_style="block" *) reg [31:0] tcm[0:8191];
    (* rom_style="block" *) reg [31:0] boot[0:4095];
    reg [31:0] rom_q,ram_q;
    initial $readmemh(ROMFILE,boot);
    wire [31:0] bus_value=src==0 ? rom_q : src==1 ? ram_q : read_value;
    assign barrier=cpu_ce && stage==EX && bus_value[6:0]==7'h0f;
    rv32_core core(.clk(clk),.reset(!resetn),.ce(cpu_ce),.pc(pc),.insn(bus_value),
        .addr(a),.wdata(wd),.wstrb(ws),.rdata(bus_value),.fault(core_fault),.debug_state(stage));
    integer i;
    always @(posedge clk) begin
        if(cpu_ce && access && state==IDLE)begin
            if(rom)rom_q<=boot[addr[13:2]];
            if(sram)begin
                for(i=0;i<4;i=i+1)if(store && ws[i])tcm[addr[14:2]][8*i+:8]<=wd[8*i+:8];
                ram_q<=tcm[addr[14:2]];
            end
        end
    end
    assign req=state==SEND && !fault;
    assign take=state==WAIT_R && !fault;
    wire [15:0] strobe=store ? ({12'b0,ws} << {addr[3:2],2'b00}) : 0;
    wire [127:0] lane_data={96'b0,wd} << {addr[3:2],5'b0};
    assign cmd={store,4'd0,addr[31:4],4'b0,strobe,lane_data};
    wire awready,wready,bvalid,arready,rvalid;
    wire [1:0] bresp,rresp;
    wire [31:0] rdata;
    reg aw_done,w_done;
    lite_regs mmio(.video_ready(video_ready),.io_wr(io_wr),.io_addr(io_addr),.io_data(io_data),.io_mask(io_mask),.io_read(io_read),.clk(clk),.resetn(resetn),.calibrated(calibrated),.pc(pc),
         .awaddr(word_addr),.wdata(wd),.araddr(word_addr),.wstrb(ws),
         .awvalid(state==LWRITE && !aw_done),.wvalid(state==LWRITE && !w_done),
         .arvalid(state==LREAD),.bready(state==LB),.rready(state==LR),
         .awready(awready),.wready(wready),.arready(arready),
         .bvalid(bvalid),.rvalid(rvalid),.bresp(bresp),.rresp(rresp),.rdata(rdata),
         .led_word(led_word),.cycles(cycles));
    reg [25:0] wait_count;
    always @(posedge clk) begin
        if(!resetn)begin
            tick<=0;state<=IDLE;err<=0;issues<=0;retired<=0;stalls<=0;
            read_value<=0;src<=0;wait_count<=0;fault_addr<=0;aw_done<=0;w_done<=0;
        end else if(!fault)begin
            tick<=~tick;
            if(tick && !cpu_ce)stalls<=stalls+1;
            if(cpu_ce && stage==EX)retired<=retired+1;
            if(state==IDLE || state==RET)wait_count<=0;
            else if(wait_count==49999999)begin err<=1;fault_addr<=addr;end
            else wait_count<=wait_count+1;
            case(state)
              IDLE:if(access)begin
                 if(local_ok)begin if(cpu_ce)src<=rom ? 0 : 1; end
                 else if(ddr)begin
                     if((fetch && (!sealed || addr>=`H1_CODE_END)) ||
                        (sealed && classic_access && addr>=32'h80204000 && addr<32'h80210000) ||
                        (sealed && !shell_access && addr[31:16]==16'h8040) ||
                        (store && sealed && (addr<32'h80204000 || (addr>=`H1_ASSETS_BASE && addr<`H1_ASSETS_END))) ||
                        (addr>=`H1_FB0_BASE && addr<`H1_ASSETS_BASE) || addr>=`H1_USER_END ||
                        (!sealed && addr>=`H1_USER_BASE))begin err<=8;fault_addr<=addr;end
                     else if(!calibrated)begin err<=2;fault_addr<=addr;end
                     else state<=SEND;
                 end else if(fetch || rom)begin err<=3;fault_addr<=addr;end
                 else begin aw_done<=0;w_done<=0;state<=store?LWRITE:LREAD;end
              end
              SEND:if(accept)begin state<=WAIT_R;issues<=issues+1;end
              WAIT_R:if(result)begin
                  if(reply[130:128]!=3'b100)begin err<=4;fault_addr<=addr;end
                  else begin
                      read_value<=reply[addr[3:2]*32+:32];src<=2;state<=RET;
                  end
              end
              LWRITE:begin
                  if(awready)aw_done<=1;
                  if(wready)w_done<=1;
                  if((awready || aw_done) && (wready || w_done))state<=LB;
              end
              LB:if(bvalid)begin
                  if(bresp!=0)begin err<=5;fault_addr<=addr;end else state<=RET;
              end
              LREAD:if(arready)state<=LR;
              LR:if(rvalid)begin
                  if(rresp!=0)begin err<=6;fault_addr<=addr;end
                  else begin read_value<=rdata;src<=2;state<=RET;end
              end
              RET:if(cpu_ce)state<=IDLE;
              default:err<=7;
            endcase
        end
    end
endmodule
