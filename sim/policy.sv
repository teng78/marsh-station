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
    // Inject three instructions at the local ROM, never alter the board image.
    task automatic attempt(input [31:0] base,input bit wr);
       begin
         @(negedge clk);resetn=0;calibrated=0;repeat(80)@(negedge clk);
         dut.cpu.boot[0]={base[31:12],12'h2b7}; // lui x5, page
         dut.cpu.boot[1]=wr?32'h0002a023:32'h0002a303; // sw x0 / lw x6
         dut.cpu.boot[2]=32'h0000006f;
         calibrated=1;resetn=1;
         repeat(700)@(negedge clk);
         if(!QSPI_CSN || flash.ops || dut.read_count || AUD_SD || dut.owner)$fatal(1,"peripheral isolation");
       end
    endtask
    task automatic reject(input [31:0] base,input bit wr);
       begin
         attempt(base,wr);
         if(dut.cpu_fault!==8 || commits || ids || bus_fault)$fatal(1,"permission %h %d %h",base,wr,dut.cpu_fault);
         $display("DENY %h write=%d",base,wr);
       end
    endtask
    initial begin
       #25;force dut.sealed=1;
       reject(32'h80000000,1);
       reject(32'h80200000,1);
       reject(32'h80400000,0);reject(32'h8040f000,1);
       reject(32'h80800000,0);reject(32'h80900000,1);
       reject(32'h80a00000,1);reject(32'h80a08000,1);reject(32'h80a4f000,1);
       reject(32'h80fff000,1);reject(32'h88000000,0);reject(32'hfffff000,1);
       attempt(32'h81000000,1);if(dut.failed || commits!=1)$fatal(1,"first user page");
       attempt(32'h87fff000,1);if(dut.failed || commits!=1)$fatal(1,"last user page");
       attempt(32'h00700000,1);
       if(!dut.access_error)$fatal(1,"unauthorized QSPI");
       attempt(32'h80204000,1);
       if(dut.failed || commits!=1)$fatal(1,"postreset BSS");
       rresp=2;attempt(32'h80204000,0);
       if(dut.cpu_fault!==4)$fatal(1,"RRESP");
       rresp=0;bresp=2;attempt(32'h80204000,1);
       if(dut.cpu_fault!==4)$fatal(1,"BRESP");
       bresp=0;attempt(32'h80a00000,0);
       if(dut.failed || !dut.uncached || commits || !ids[0])$fatal(1,"bad asset read");
       $display("PASS R1 sealed permissions, QSPI deny, RRESP/BRESP faults, reset, uncached assets");$finish;
    end
    initial #500000 $fatal(1,"policy timeout");
endmodule
module test_tb;run_ddr sysdut();endmodule
