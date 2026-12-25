`timescale 1ns/1ps
module h13_top #(parameter HIGH=1)(
    output wire [3:0] VGA_R,VGA_G,VGA_B,output wire VGA_HS,VGA_VS,
    input wire sys_clk_i, input wire reset_n,
    output wire QSPI_CSN,inout wire [3:0] QSPI_DQ,
    input wire SW2,BTNU,BTND,BTNR,ACL_MISO,output wire ACL_MOSI,ACL_SCLK,ACL_CSN,
    inout wire PS2_CLK,PS2_DATA,input wire [1:0] HID_SW,input wire BTNC,UART_TXD_IN,output wire AUD_PWM,AUD_SD,
    output wire [15:0] led, output wire uart_tx,
    inout wire [15:0] ddr2_dq, inout wire [1:0] ddr2_dqs_p,ddr2_dqs_n,
    output wire [12:0] ddr2_addr, output wire [2:0] ddr2_ba,
    output wire ddr2_ras_n,ddr2_cas_n,ddr2_we_n,
    output wire [0:0] ddr2_ck_p,ddr2_ck_n,ddr2_cke,ddr2_cs_n,ddr2_odt,
    output wire [1:0] ddr2_dm
);
    wire sys,sys_raw,clk, ui_rst, locked, calibrated, refclk, ref_unbuf, fb, fb_g, ref_ok;
    // MIG UI is free-running before IDELAY and calibration. Give the
    // IDELAY reference its own MMCM. 81.25 * 8 / 3.25 = 200 MHz.
    MMCME2_BASE #(.CLKIN1_PERIOD(12.308), .DIVCLK_DIVIDE(1),
                  .CLKFBOUT_MULT_F(8.0), .CLKOUT0_DIVIDE_F(3.25),.CLKOUT1_DIVIDE(13))
        ref_mmcm (.CLKIN1(clk),.RST(!locked),.PWRDWN(1'b0),
                  .CLKFBOUT(fb),.CLKFBIN(fb_g),.CLKOUT1(sys_raw),.CLKOUT0(ref_unbuf),.LOCKED(ref_ok));
    BUFG sys_buf (.I(sys_raw),.O(sys));
    BUFG fb_buf (.I(fb),.O(fb_g));
    BUFG ref_buf (.I(ref_unbuf),.O(refclk));

    (* ASYNC_REG="TRUE" *) reg [2:0] board_run=0, ref_ready=0;
    always @(posedge clk or negedge reset_n)
        if (!reset_n) board_run<=0; else board_run<={board_run[1:0],1'b1};
    always @(posedge clk or negedge ref_ok)
        if (!ref_ok) ref_ready<=0; else ref_ready<={ref_ready[1:0],1'b1};
    (* ASYNC_REG="TRUE",SHREG_EXTRACT="NO" *) reg [2:0] button=0;
    always @(posedge clk)button<={button[1:0],BTNC};
    reg [3:0] run=0;
    always @(posedge clk)
        if (button[2] || ui_rst || !board_run[2] || !ref_ready[2]) run<=0;
        else run<={run[2:0],1'b1};
    wire resetn=run[3];

    wire [26:0] addr;
    wire [7:0] len;
    wire awvalid,wvalid,wlast,bready,arvalid,rready;
    wire [127:0] wdata,rdata;
    wire [15:0] wstrb;
    wire [3:0] bid,rid,id,bus_fault;
    wire awready,wready,bvalid,arready,rvalid,rlast;
    wire [1:0] bresp,rresp;
    wire px_raw,pix,px_ok,pfb,pfbg;
    MMCME2_BASE #(.CLKIN1_PERIOD(5.0),.DIVCLK_DIVIDE(4),.CLKFBOUT_MULT_F(16.0),
              .CLKOUT0_DIVIDE_F(HIGH?20.0:32.0)) pixel_mmcm(
        .CLKIN1(refclk),.RST(!ref_ok),.PWRDWN(1'b0),.CLKFBOUT(pfb),.CLKFBIN(pfbg),
        .CLKOUT0(px_raw),.LOCKED(px_ok));
    BUFG px_buf(.I(px_raw),.O(pix));
    BUFG pfb_buf(.I(pfb),.O(pfbg));
    h13_system #(.HIGH(HIGH)) system_under_test (.*);
    wire link_up=resetn && !bus_fault;
    mig_h1 dram(
        .ddr2_dq(ddr2_dq), .ddr2_dqs_n(ddr2_dqs_n), .ddr2_dqs_p(ddr2_dqs_p),
        .ddr2_addr(ddr2_addr),.ddr2_ba(ddr2_ba),.ddr2_ras_n(ddr2_ras_n),
        .ddr2_cas_n(ddr2_cas_n),.ddr2_we_n(ddr2_we_n),.ddr2_cke(ddr2_cke),
        .ddr2_ck_p(ddr2_ck_p),.ddr2_ck_n(ddr2_ck_n),.ddr2_cs_n(ddr2_cs_n),
        .ddr2_dm(ddr2_dm),.ddr2_odt(ddr2_odt),
        .sys_clk_i(sys_clk_i), .sys_rst(reset_n), .clk_ref_i(refclk),
        .ui_clk(clk),.ui_clk_sync_rst(ui_rst),.mmcm_locked(locked),
        .init_calib_complete(calibrated),.aresetn(link_up),
        .app_sr_req(1'b0), .app_ref_req(1'b0), .app_zq_req(1'b0),
        .s_axi_awid(id), .s_axi_awaddr(addr), .s_axi_awlen(len),
        .s_axi_awsize(3'd4), .s_axi_awburst(2'b01), .s_axi_awlock(1'b0),
        .s_axi_awcache(4'h0), .s_axi_awprot(3'b0), .s_axi_awqos(4'b0),
        .s_axi_awvalid(awvalid && link_up), .s_axi_awready(awready),
        .s_axi_wdata(wdata), .s_axi_wstrb(wstrb), .s_axi_wlast(wlast),
        .s_axi_wvalid(wvalid && link_up), .s_axi_wready(wready),
        .s_axi_bid(bid), .s_axi_bresp(bresp), .s_axi_bvalid(bvalid), .s_axi_bready(bready),
        .s_axi_arid(id), .s_axi_araddr(addr), .s_axi_arlen(len),
        .s_axi_arsize(3'd4), .s_axi_arburst(2'b01), .s_axi_arlock(1'b0),
        .s_axi_arcache(4'h0), .s_axi_arprot(3'b0), .s_axi_arqos(4'b0),
        .s_axi_arvalid(arvalid && link_up), .s_axi_arready(arready),
        .s_axi_rid(rid), .s_axi_rdata(rdata), .s_axi_rresp(rresp),
        .s_axi_rlast(rlast), .s_axi_rvalid(rvalid), .s_axi_rready(rready)
    );
endmodule
