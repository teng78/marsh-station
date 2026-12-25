`timescale 1ns/1ps
module run_ddr #(parameter ENG=1);
    bit clk,sys,resetn,calibrated;
    always #6.154 clk=~clk;
    always #10 sys=~sys;
    wire [3:0] id,bus_fault;
    wire [26:0] addr;
    wire [7:0] len;
    wire awvalid,wvalid,wlast,bready,arvalid,rready,uart_tx;
    wire [127:0] wdata;
    wire [15:0] wstrb,led;
    bit awready,wready,bvalid,arready,rvalid,rlast;
    bit [3:0] bid,rid;
    bit [1:0] bresp,rresp;
    bit [127:0] rdata;
    bit pix;
    bit ck=1,dt=1,UART_TXD_IN=1;
    tri1 PS2_CLK,PS2_DATA;
    assign PS2_CLK=ck?1'bz:1'b0;
    assign PS2_DATA=dt?1'bz:1'b0;
    wire SW2=0,BTNU=0,BTND=0,BTNR=0,ACL_MISO=0;
    wire ACL_MOSI,ACL_SCLK,ACL_CSN;
    wire [1:0] HID_SW=1;
    wire AUD_PWM,AUD_SD,QSPI_CSN;
    wire [3:0] QSPI_DQ;
    nor_model flash(QSPI_CSN,dut.sck,QSPI_DQ[0],QSPI_DQ[1]);
    wire px_ok=1;
    wire [3:0] VGA_R,VGA_G,VGA_B;
    wire VGA_HS,VGA_VS;
    always #12.5 pix=~pix;
    h13_system #(.HIGH(1),.ENABLE(ENG),.ROMFILE("boot/rom.hex")) dut(.*);
    reg [127:0] mem [int unsigned];
    reg [31:0] rnd=32'h312aef25;
    integer i,wa,ra,left,commits;
    bit ga,gw,gr;
    bit [127:0] wd;
    bit [15:0] ws;
    bit [3:0] owner;
    reg [2:0] ids;
    always @(posedge clk)begin
        if(!resetn)begin
            ga=0;gw=0;gr=0;ids=0;commits=0;
            awready<=0;wready<=0;bvalid<=0;arready<=0;rvalid<=0;
            mem.delete();
        end else begin
            rnd={rnd[30:0],rnd[31]^rnd[21]^rnd[1]^rnd[0]};
            if((awvalid || arvalid || wvalid) && !calibrated)$fatal(1,"early transfer");
            if(awready && awvalid)begin
                if(len!==0 || addr[3:0]!=0 || id>2)$fatal(1,"write address");
                ga=1;wa=addr>>4;bid<=id;ids[id]=1;
            end
            if(wready && wvalid)begin
                if(!wlast || wstrb==0)$fatal(1,"write data");
                gw=1;wd=wdata;ws=wstrb;
            end
            if(ga && gw && !bvalid && rnd[1])begin
                if(!mem.exists(wa))mem[wa]=0;
                for(i=0;i<16;i=i+1)if(ws[i])mem[wa][i*8+:8]=wd[i*8+:8];
                bvalid<=1;commits=commits+1;
            end
            if(bvalid && bready)begin ga=0;gw=0;bvalid<=0;end
            if(arready && arvalid)begin
                if(addr[3:0]!=0 || addr[11:0]+(len+1)*16>4096 || id>2)$fatal(1,"read address");
                ids[id]=1;gr=1;ra=addr>>4;left=len+1;owner=id;
            end
            if(rvalid && rready)begin
                ra=ra+1;left=left-1;
                if(rlast)gr=0;
                rvalid<=0;
            end
            if(gr && (!rvalid || rready) && rnd[4])begin
                if(!mem.exists(ra))mem[ra]=0;
                rdata<=mem[ra];rid<=owner;rlast<=left==1;rvalid<=1;
            end
            arready<=!gr && rnd[5]; awready<=!ga && rnd[12];wready<=!gw && rnd[8];
        end
    end
    task automatic start;
        begin
            @(negedge clk); resetn=0; calibrated=0;
            repeat(60)@(negedge clk);
            resetn=1;
            repeat(500)@(negedge clk);
            calibrated=1;
        end
    endtask
    task automatic failed(input [7:0] code);
      begin
        wait(led[7:0]==code || dut.entry_seen || dut.cpu_fault || bus_fault);
        if(led[7:0]!==code || dut.entry_seen || dut.sealed || bus_fault || dut.cpu_fault)$fatal(1,"error path led=%h",led);
        $display("REJECT as expected %h pc=%h",code,dut.pc);
      end
    endtask
    initial begin
        resetn=0;repeat(60)@(negedge clk);resetn=1;
        wait(dut.led_word==32'h30); repeat(300)@(negedge sys);
        dut.cpu.mmio.cycles=160000000;
        failed(8'hdb);
        start();
        wait(dut.image_source.go);force dut.image_source.busy=1;
        repeat(400)@(negedge sys);
        dut.cpu.mmio.cycles=6000000;
        failed(8'hdc);
        release dut.image_source.busy;
        start();dut.image_source.model.image[0]=0;
        failed(8'hd1);
        start();dut.image_source.model.image[0]=32'h31335848;
        dut.image_source.model.image[6]=~dut.image_source.model.image[6];
        failed(8'hd3);
        // Now replace the SPI model data only, keeping H6 ROM/CPU, using
        // the small valid H3 image to exercise segment CRC, BSS and recovery.
        $readmemh("boot/hello_test.hex",dut.image_source.model.image,0,127);
        start();
        dut.image_source.model.image[64]=~dut.image_source.model.image[64];
        failed(8'hdd);
        start();dut.image_source.model.image[64]=~dut.image_source.model.image[64];
        wait(led==16'h00a3 || led[12] || bus_fault);
        if(led!==16'h00a3 || !dut.entry_seen || dut.read_count || !QSPI_CSN || AUD_SD || !dut.fences)$fatal(1,"recovery");
        $display("PASS R1 MIG/SPI timeout, bad magic/header/content, recovery");$finish;
    end
    initial #40000000 $fatal(1,"timeout led=%h pc=%h",led,dut.pc);
endmodule
module test_tb;run_ddr sysdut();endmodule
