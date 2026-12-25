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
    bit BTNU=0;
    wire SW2=0,BTND=0,BTNR=0,ACL_MISO=0;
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
    // Accelerated application simulation only. Boot validated separately in H3.
    // Preload model DDR and graphics caches. Skip only the two load_art call words.
    reg [31:0] image[0:262143];
    integer seg,base,off,words,j;
    task automatic preload;
        begin
          $readmemh("boot/image.hex",image);
          for(seg=0;seg<image[2];seg=seg+1)begin
             off=image[8+8*seg]>>2;
             base=(image[9+8*seg]&32'h07ffffff)>>4;
             words=image[10+8*seg]>>4;
             for(j=0;j<words;j=j+1)begin
                mem[base+j]={image[off+3],image[off+2],
                       image[off+1],image[off]};
                off=off+4;
             end
          end
          mem[0][127:64]=64'h0000001300000013;
          

        end
    endtask
    task automatic key(input [7:0] q);
       integer t; reg [10:0] bits;
       begin
          bits={1'b1,~^q,q,1'b0};
          for(t=0;t<11;t=t+1)begin
            dt=bits[t];repeat(16)@(negedge sys);
            ck=0;repeat(20)@(negedge sys);ck=1;
            repeat(15)@(negedge sys);
          end
       end
    endtask
    initial begin
        #20;dut.cpu.boot[0]=32'h800002b7;dut.cpu.boot[1]=32'h00028067;
        force dut.sealed=1;
        
        resetn=0;repeat(60)@(negedge clk);
        resetn=1;preload();calibrated=1;
        wait(dut.sys_resetn);repeat(10)@(negedge sys);dut.host0.timer=1500000;
        wait(led==16'h313 || dut.failed || bus_fault);
        if(dut.failed || bus_fault || dut.owner!=0)$fatal(1,"desktop");
        $display("R5 Desktop PC=%h",dut.pc);

        // The only user input in this run is the raw BTNU pin. Keep the
        // synthesized debounce period, board clock and production binary.
        BTNU=1;repeat(900000)@(negedge sys);
        if(dut.up_press_count!==0 || led[11:8]==11)$fatal(1,"accepted before 20ms");
        wait(led==16'h0b00 || dut.failed || bus_fault);
        if(dut.failed || bus_fault || dut.up_press_count!==1)$fatal(1,"start");
        $display("R12 BTNU accepted PC=%h LED=%h",dut.pc,led);
        repeat(1450000)@(negedge sys);
        if(dut.up_press_count!==1 || led!==16'h0b00)$fatal(1,"retrigger while held");
        BTNU=0;repeat(1050000)@(negedge sys);
        BTNU=1;repeat(1050000)@(negedge sys);
        wait(led==16'h0340 || dut.failed || bus_fault);
        if(dut.failed || bus_fault || dut.up_press_count!==2 || dut.gfx.err || dut.display.under ||
           dut.owner!=0 || flash.enables || flash.programs || flash.erases || flash.reads || !QSPI_CSN || AUD_SD)
            $fatal(1,"exit");
        repeat(1250000)@(negedge sys);
        if(led!==16'h0340 || dut.up_press_count!==2)$fatal(1,"rearm");
        $display("PASS R12 physical BTNU pin through 20ms debounce, MMIO and CPU: start, hold, release, cancel, desktop PC=%h LED=%h",dut.pc,led);
        $finish;
    end
    initial #350000000 $fatal(1,"timeout led=%h pc=%h state=%h",led,dut.pc,dut.up_press_count);
endmodule
module test_tb;run_ddr sysdut();endmodule
