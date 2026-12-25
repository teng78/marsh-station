`timescale 1ns/1ps
// FIFO reset is synchronous to its write clock. Both domains are reset
// together at platform reset. Read and write enables respect reset-busy.
module crossing #(parameter W=32)(
    input wire src_clk,src_resetn,src_valid,output wire src_ready,input wire [W-1:0] src_data,
    input wire dst_clk,dst_resetn,output wire dst_valid,input wire dst_ready,output wire [W-1:0] dst_data
);
    wire empty,full,wr_busy,rd_busy;
    assign src_ready=src_resetn && !wr_busy && !full;
    assign dst_valid=dst_resetn && !rd_busy && !empty;
    xpm_fifo_async #(.CDC_SYNC_STAGES(3),.FIFO_MEMORY_TYPE("distributed"),
        .FIFO_WRITE_DEPTH(16),.WRITE_DATA_WIDTH(W),.READ_DATA_WIDTH(W),
        .READ_MODE("fwft"),.FIFO_READ_LATENCY(0),.USE_ADV_FEATURES("0000"),
        // 2020.2 S-5 compares async read pointer after a single
        // write clock regardless of CDC_SYNC_STAGES. Check the public
        // protocol and every word using an independent scoreboard below.
        .SIM_ASSERT_CHK(0),.WR_DATA_COUNT_WIDTH(5),.RD_DATA_COUNT_WIDTH(5),
        .PROG_FULL_THRESH(10),.PROG_EMPTY_THRESH(5))
      fifo(.rst(!src_resetn),.wr_clk(src_clk),.rd_clk(dst_clk),.din(src_data),.dout(dst_data),
           .full(full),.empty(empty),.wr_rst_busy(wr_busy),.rd_rst_busy(rd_busy),
           .wr_en(src_valid && src_ready),.rd_en(dst_ready && dst_valid),
           .sleep(1'b0),.injectsbiterr(1'b0),.injectdbiterr(1'b0));
    // synthesis translate_off
    // FWFT effective capacity is FIFO_WRITE_DEPTH + 1 (UG953).
    reg [W-1:0] scoreboard [0:16];
    integer accepted=0,received=0;
    reg last_blocked=0;
    reg [W-1:0] held;
    always @(posedge src_clk)begin
        // Both domains reset once per epoch. The sink may still accept the
        // last old word until its *local* reset arrives one clock later.
        if(!src_resetn)begin
            if(!dst_resetn)accepted=0;
            last_blocked<=0;
        end
        else begin
            if($isunknown(src_valid && src_ready))$fatal(1,"unknown FIFO write");
            if(last_blocked && (!src_valid || src_data!==held))$fatal(1,"stalled payload changed");
            last_blocked<=src_valid && !src_ready;
            held<=src_data;
            if(src_ready && src_valid)begin
                if(accepted-received>=17 || full || wr_busy || $isunknown(src_data))$fatal(1,"bad FIFO write %d outstanding",accepted-received);
                scoreboard[accepted%17]=src_data;
                accepted=accepted+1;
            end
        end
    end
    always @(posedge dst_clk)begin
        if(!dst_resetn)begin if(!src_resetn)received=0;end
        else begin
            if($isunknown(dst_valid && dst_ready))$fatal(1,"unknown FIFO read");
            if(dst_valid)begin
                if(empty || rd_busy || accepted<=received || dst_data!==scoreboard[received%17])
                    $fatal(1,"FIFO order a=%d r=%d src_rstn=%b dst_rstn=%b expected=%h got=%h",accepted,received,src_resetn,dst_resetn,scoreboard[received%17],dst_data);
                if(dst_ready)received=received+1;
            end
        end
    end
    // synthesis translate_on
endmodule
