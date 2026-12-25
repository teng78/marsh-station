`timescale 1ns/1ps
`include "stores.vh"
module h13_system #(parameter HIGH=1,parameter ENABLE=1,parameter ROMFILE="boot/rom.hex")(
    input wire clk,sys,resetn,calibrated,pix,px_ok,
    output wire QSPI_CSN,inout wire [3:0] QSPI_DQ,
    input wire SW2,BTNU,BTND,BTNR,ACL_MISO,output wire ACL_MOSI,ACL_SCLK,ACL_CSN,
    inout wire PS2_CLK,PS2_DATA,input wire [1:0] HID_SW,input wire UART_TXD_IN,output wire AUD_PWM,AUD_SD,
    output wire [3:0] VGA_R,VGA_G,VGA_B,output wire VGA_HS,VGA_VS,
    output wire [3:0] id,output wire [26:0] addr, output wire [7:0] len,
    output wire awvalid, input wire awready,
    output wire [127:0] wdata, output wire [15:0] wstrb,
    output wire wlast,wvalid,input wire wready,input wire [3:0] bid,
    input wire [1:0] bresp,input wire bvalid,output wire bready,
    output wire arvalid,input wire arready,input wire [3:0] rid,
    input wire [1:0] rresp,input wire [127:0] rdata,
    input wire rlast,rvalid, output wire rready,
    output wire [3:0] bus_fault,output wire [15:0] led,output wire uart_tx
);
    wire [2:0] req,grant,valid,ready;
    wire [2:0][180:0] cmd;
    wire [130:0] reply;
    wire [31:0] completed;
    wire [1:0] test_done,test_failed;
    (* ASYNC_REG="TRUE" *) reg [3:0] sys_hold=0;
    always @(posedge sys or negedge resetn)
        if(!resetn)sys_hold<=0;else sys_hold<={sys_hold[2:0],1'b1};
    // Only the four synchronizer flops have asynchronous clear. A local
    // FDRE isolates block RAM controls from asynchronous assertion, too.
    reg sys_resetn=0;
    always @(posedge sys)sys_resetn<=sys_hold[3];
    wire [3:0] fault;
    fabric arb(.*);
    assign bus_fault=fault;
    wire cal_s,failed_s;
    reg ui_failed=0;
    always @(posedge clk)ui_failed<=resetn && (|fault);
    xpm_cdc_single #(.DEST_SYNC_FF(3),.SRC_INPUT_REG(0)) cal_sync(.src_clk(clk),.src_in(calibrated),.dest_clk(sys),.dest_out(cal_s));
    xpm_cdc_single #(.DEST_SYNC_FF(3),.SRC_INPUT_REG(0)) fail_sync(.src_clk(clk),.src_in(ui_failed),.dest_clk(sys),.dest_out(failed_s));
    reg entry_seen;
    reg [1:0] owner;
    wire video_ready,sealed;
    wire io_wr;
    wire [31:0] io_addr,io_data,io_read;
    wire [3:0] io_mask;
    wire creq,cack,cvalid,cready;
    wire [180:0] ccmd;
    wire [130:0] creply;
    crossing #(.W(181)) requests(.src_clk(sys),.src_resetn(sys_resetn),.src_valid(creq),.src_ready(cack),
        .src_data(ccmd),.dst_clk(clk),.dst_resetn(resetn),.dst_valid(req[0]),.dst_ready(grant[0]),.dst_data(cmd[0]));
    crossing #(.W(131)) results(.src_clk(clk),.src_resetn(resetn),.src_valid(valid[0]),.src_ready(ready[0]),
        .src_data(reply),.dst_clk(sys),.dst_resetn(sys_resetn),.dst_valid(cvalid),.dst_ready(cready),.dst_data(creply));
    wire [31:0] pc,led_word,cycles,issues,retired,stalls,fault_addr;
    wire [3:0] cpu_fault;
    wire up_req,up_accept,up_result,up_take,fetch,barrier;
    wire [180:0] up_cmd;
    wire [130:0] up_reply;
    wire [31:0] ihit,imiss,dhit,dmiss,uncached,stores,fences;
    h13_cache #(.ENABLE(ENABLE)) cache(.clk(sys),.resetn(sys_resetn),.fetch(fetch),.invalidate(barrier),
        .req(up_req),.accept(up_accept),.cmd(up_cmd),.result(up_result),.take(up_take),.reply(up_reply),
        .send(creq),.sent(cack),.downstream(ccmd),.incoming(cvalid),.pop(cready),.response(creply),
        .ihit(ihit),.imiss(imiss),.dhit(dhit),.dmiss(dmiss),.uncached(uncached),.stores(stores),.fences(fences));
    h13_cpu #(.ROMFILE(ROMFILE)) cpu(.classic_access(owner==3),.shell_access(owner==2),.video_ready(video_ready),.sealed(sealed),.io_wr(io_wr),.io_addr(io_addr),.io_data(io_data),.io_mask(io_mask),.io_read(io_read),.clk(sys),.resetn(sys_resetn),.calibrated(cal_s),.req(up_req),.accept(up_accept),.is_fetch(fetch),.barrier(barrier),
        .cmd(up_cmd),.result(up_result),.take(up_take),.reply(up_reply),.pc(pc),.led_word(led_word),.cycles(cycles),
        .issues(issues),.retired(retired),.stalls(stalls),.fault(cpu_fault),.fault_addr(fault_addr));
    wire px_ready;
    xpm_cdc_single #(.DEST_SYNC_FF(4),.SRC_INPUT_REG(0)) px_start(.src_clk(clk),.src_in(resetn),.dest_clk(pix),.dest_out(px_ready));
    (* ASYNC_REG="TRUE" *) reg [2:0] px_lock=0;
    always @(posedge pix or negedge px_ok)
        if(!px_ok)px_lock<=0;else px_lock<={px_lock[1:0],1'b1};
    reg pix_resetn=0;
    always @(posedge pix)pix_resetn<=px_ready && px_lock[2];
    wire [14:0] dma_index;
    wire [7:0] dma_byte;
    wire publish,page;
    wire [4:0] level;
    wire frame,presented,upload_error;
    wire [95:0] report_bus,stats;
    wire [31:0] writes;
    reg [95:0] monitor;
    assign presented=frame && report_bus[0];
    always @(posedge sys)if(!sys_resetn)monitor<=0;else if(frame)monitor<=report_bus;
    wire [31:0] boot_read,gfx_read,elapsed;
    wire [15:0] reads;
    boot_port image_source(sys,sys_resetn,io_wr,io_addr,io_data,pc,io_mask,boot_read,sealed,reads,elapsed,cycles);
 wire clk50=sys,reset=!sys_resetn;
 wire [31:0] addr_io=io_addr;
 wire store=io_wr;
 wire [3:0] io_strobe=io_mask;
 wire [31:0] wdata_io=io_data;
 wire switching=io_wr && io_addr==32'h00400010 && io_mask==15 && io_data[31:3]==(32'h53330000>>3) &&
    ((pc==`ENTER_STORE && owner==0 && io_data[1:0]!=0 && (!io_data[2] || io_data[1:0]==3)) ||
     (pc==`LEAVE_STORE && owner!=0 && io_data[2:0]==0) ||
     (pc==`LAB_STORE && owner==3 && io_data[1:0]==3));
 // C keeps its own access policy even on native scanout. Only three
 // reviewed STORE PCs may change owners or the C text/graphics mux.
 reg lab;
 reg [31:0] lab_hash,lab_perf;
 always @(posedge sys)begin
    if(reset)begin owner<=0;lab<=0;end
    else if(switching)begin owner<=io_data[1:0];lab<=io_data[2];end
    if(reset || switching)begin lab_hash<=0;lab_perf<=0;end
    else if(lab && io_wr && io_mask==15)begin
       if(io_addr==32'h00500040)lab_hash<=io_data;
       if(io_addr==32'h00500044)lab_perf<=io_data;
    end
 end
 wire shell=owner==2,gaming=owner==1;
 wire flush=reset || switching;
 wire game_reset=reset || !gaming;
 wire key_sel=io_addr[31:12]==20'h00300;
 wire servicing;
 wire ss,sck,mosi,miso;
 wire [2:0] unused;
 wire [31:0] storage_read;
 wire granted=shell && sealed && entry_seen && io_addr[31:12]==20'h00700;
 wire control=io_addr[11:0]==0 && pc==`READ_CTRL0 && io_data[31:19]==0 &&
    ((io_data[18:16]==3 && io_data[15:8]>=8'hfa && io_data[15:8]<=8'hfd) ||
     (io_data[18:16]>=6 && io_data[15:8]>=8'hfa && io_data[15:8]<=8'hfd && io_data[7:0]==0) ||
     ((io_data[18:16]==0 || io_data[18:16]==1 || io_data[18:16]==4 || io_data[18:16]==5) && io_data[15:0]==0));
 wire service=io_addr[11:0]==12'h01c && (pc==`SERVICE0 || pc==`SERVICE1 || pc==`SERVICE2);
 wire flash_request=granted && io_wr && (control || service);
 s2_mmio #(.AUTH(0)) storage(sys,reset || !shell || !sealed,flash_request,io_mask,io_addr,io_data,storage_read,
               ss,sck,mosi,miso,servicing);
 pins flash_pads(ss,sck,mosi,miso,QSPI_CSN,QSPI_DQ,unused);
 reg [15:0] read_count;
 reg access_error;
 always @(posedge sys)begin
    if(reset)begin read_count<=0;access_error<=0;end
    else begin
       if(flash_request && control)read_count<=read_count+1;
       if((!ss && (!shell || !sealed)) || (io_wr && io_addr[31:12]==20'h00700 && !flash_request))access_error<=1;
    end
 end
 reg [31:0] preferences;
 wire [63:0] audio_trace;
 wire [31:0] audio_read,concert;
 wire music,music_ack,music_valid;
 wire [31:0] music_addr,bytes_read,flips_count;
 wire [23:0] peak;
 wire [15:0] underruns;
 wire [9:0] low_mark,high_mark;
 wire [130:0] response;
 sample_player sound(sys,game_reset,io_wr && io_addr[31:12]==20'h00600,io_mask,io_addr[11:0],io_data,
                 audio_read,AUD_PWM,AUD_SD,audio_trace,concert,music,music_addr,music_ack,music_valid,response[130],response[127:0],underruns,bytes_read,low_mark,high_mark,preferences[2:0]);
 wire [7:0] key_ascii; wire key_valid,frame_error;
 wire [7:0] scan_code;
 wire scan_valid,scan_error;
 wire [31:0] event_read;
 // Only format-checked key events reach the original boundary filter.
 wire [7:0] raw_scan;
 wire raw_valid,raw_error;
 wire [7:0] remote_scan,local_scan;
 wire local_valid,local_error,remote_valid;
 (* ASYNC_REG="TRUE",SHREG_EXTRACT="NO" *) reg [1:0] straps0=0,straps1=0;
 always @(posedge sys)begin straps0<=HID_SW;straps1<=straps0;end
 wire pull_clk,pull_data,tx_mask,fall,sd,sc,stream,loss,key_down,mouse_down;
 assign PS2_CLK=pull_clk?1'b0:1'bz;
 assign PS2_DATA=pull_data?1'b0:1'bz;
 wire [2:0] physical;
 keyboard_rx keyboard0(clk50,reset,PS2_CLK,PS2_DATA,local_scan,local_valid,local_error,tx_mask,fall,sd,sc);
 // Explicit diagnostic strap only before the CPU seals the loader.
 // One protocol is active for the entire boot. Normal USB keys never select it.
 wire packet,expired;
 wire [7:0] opcode,payload;
 reg usb_boot;
 wire select_usb=!sealed && packet && opcode==8'h37 && payload==8'ha7 && !usb_boot;
 always @(posedge sys)if(reset)usb_boot<=0;else if(select_usb)usb_boot<=1;
 ps_host host0(sys,reset || select_usb,usb_boot?2'b11:straps1,fall,sd,sc,local_valid,local_error,local_scan,
       mouse_down,key_down,pull_clk,pull_data,tx_mask,stream,physical,loss);
 remote_keys test_io(clk50,reset,UART_TXD_IN,remote_scan,remote_valid,packet,opcode,payload,expired);
 reg [2:0] test_mode;
 wire [2:0] hid=physical==3?test_mode:physical;
 wire switch_test=physical==3 && owner==0 && packet && (opcode==8'h35 || opcode==8'h37);
 always @(posedge sys)begin
    if(reset || physical!=3)test_mode<=3;
    else if(switch_test)test_mode<=opcode==8'h35 ? 5:4;
    else if(test_mode==3 && packet && opcode==8'h31)test_mode<=4;
 end
 reg [7:0] aperture;
 always @(posedge sys)begin
   if(reset || switching || expired || physical!=3)aperture<=0;
   else if(packet && opcode==8'h38 && payload<=51)aperture<=payload;
 end
 wire valid_dev=local_valid && stream;
 assign raw_scan=hid==1?local_scan:remote_scan;
 assign raw_valid=(hid==1 && valid_dev) || (hid==4 && remote_valid);
 assign raw_error=loss || (hid==1 && local_error);
 key_boundary boundary_keys(clk50,reset || switch_test,flush,owner,raw_scan,raw_valid,raw_error,scan_code,scan_valid,scan_error,key_down);
 wire [31:0] movement;
 wire [6:0] buttons;
 wire take_mouse=store && key_sel && io_strobe==15 && io_addr[11:0]==12'h060;
 wire mouse_mode=hid==2 || hid==5;
 reg was_expired;
 always @(posedge sys)was_expired<=expired;
 wire remote_drop=hid==5 && ((expired && !was_expired) || (packet && opcode==8'h34));
 wire input_reset=store && key_sel && io_strobe==15 && io_addr[11:0]==12'h018 && io_data!=1;
 reg [7:0] diag_n;
 always @(posedge sys)begin
   if(reset || expired || switching)diag_n<=0;
   else if(packet && opcode==8'h38)diag_n<=payload>=128 && payload<=137?payload:0;
 end
 wire [31:0] board_actions,board_report;
 wire [7:0] up_press_count;
 board_controls motion(sys,reset,SW2,BTNU,BTND,BTNR,ACL_MISO,gaming,
     flush || input_reset || switch_test,gaming && io_wr && io_addr==32'h00300068,
     ACL_CSN,ACL_SCLK,ACL_MOSI,board_actions,diag_n[3:0],board_report,up_press_count);
 mouse_acc pointer(sys,reset,mouse_mode,flush || input_reset || switch_test,take_mouse,
    (hid==2 && valid_dev) || (hid==5 && packet && opcode==8'h36),
    (hid==2 && local_error) || remote_drop,hid==2?local_scan:payload,movement,buttons,mouse_down);
 keyboard_ascii ascii0(clk50,flush || gaming,scan_code,scan_valid,scan_error,key_ascii,key_valid,frame_error);
 key_event_port event0(clk50,game_reset,scan_code,scan_valid,scan_error,
                       addr_io[19:0],store && key_sel,io_strobe,wdata_io,event_read);
 // Quarantine repeat makes of a key that was pressed during a save until its break.
 reg [127:0] held_mute;
 reg break_pending,block_repeat;
 always @(posedge clk50)begin
   if(flush)begin held_mute<=0;break_pending<=0;block_repeat<=0;end
   else if(scan_error)break_pending<=0;
   else if(scan_valid)begin
      if(scan_code==8'hf0)break_pending<=1;
      else if(!scan_code[7])begin
         block_repeat<=!servicing && held_mute[scan_code[6:0]];
         if(break_pending)held_mute[scan_code[6:0]]<=0;
         else if(servicing)held_mute[scan_code[6:0]]<=1;
         break_pending<=0;
      end
   end
 end
 // Add one make token for menu-only keys to the ASCII FIFO.
 // The PS/2 boundary filters typematic repeats and owns physical down bits.
 reg nav_e0,nav_f0,nav_make;
 reg [7:0] nav_key;
 always @(posedge clk50)begin
    if(flush || scan_error || gaming)begin nav_e0<=0;nav_f0<=0;nav_make<=0;nav_key<=0;end
    else begin
       nav_make<=0;
       if(scan_valid)begin
          if(scan_code==8'he0)nav_e0<=1;
          else if(scan_code==8'hf0)nav_f0<=1;
          else begin
             nav_e0<=0;nav_f0<=0;
             nav_make<=!nav_f0 && (!shell || (!nav_e0 && scan_code==8'h76));
             case({nav_e0,scan_code})
               9'h076:nav_key<=27;
               9'h175:nav_key<=128;
               9'h172:nav_key<=129;
               9'h16b:nav_key<=130;
               9'h174:nav_key<=131;
               default:nav_key<=132;
             endcase
          end
       end
    end
 end
 reg [7:0] key_fifo[0:31]; reg [4:0] head,tail;
 reg overflow,error_sticky;
 wire [4:0] tail_next=tail+5'd1;
 always @(posedge clk50)begin
    if(flush || switch_test)begin head<=0;tail<=0;overflow<=0;error_sticky<=0;end
    else begin
   if(frame_error) error_sticky<=1;
   if((key_valid || nav_make) && !gaming && !block_repeat) begin
    if(tail_next!=head) begin key_fifo[tail]<=key_valid ? key_ascii : nav_key;tail<=tail_next;end
    else overflow<=1;
   end
   if(!gaming && store && key_sel && addr_io[19:0]==0 && io_strobe[0]) head<=wdata_io[4:0];
    end
 end
 reg [31:0] keys_read;
 always @* begin
   keys_read=0;
   if(io_addr[11:0]==12'h060)keys_read={21'b0,buttons,1'b0,hid};
   else if(io_addr[11:0]==12'h064)keys_read=movement;
   else if(gaming && io_addr[11:0]==12'h068)keys_read=board_actions;
   // Read-only sequence. Ownership changes cannot synthesize a new press.
   else if(io_addr[11:0]==12'h06c)keys_read={24'd0,up_press_count};
   else if(io_addr[19:2]==0)keys_read={27'b0,head};
   else if(io_addr[19:2]==1)keys_read={27'b0,tail};
   else if(io_addr[19:2]==2)keys_read={30'b0,error_sticky,overflow};
   else if(io_addr[19:7]==13'h2)keys_read={24'b0,key_fifo[io_addr[6:2]]};
   else if(gaming)keys_read=event_read;
 end

    // Count accepted AXI beats (including the display, CPU and music).
    // Gray-coded monotonic snapshots avoid tearing a multi-bit CDC counter.
    reg [31:0] rd_beats=0,wr_beats=0;
    wire [31:0] rd_sys,wr_sys;
    always @(posedge clk)begin
        if(!resetn)begin rd_beats<=0;wr_beats<=0;end
        else begin
           if(rvalid && rready)rd_beats<=rd_beats+1'b1;
           if(wvalid && wready)wr_beats<=wr_beats+1'b1;
        end
    end
    xpm_cdc_gray #(.WIDTH(32),.DEST_SYNC_FF(4),.REG_OUTPUT(1)) count_rd(
        .src_clk(clk),.src_in_bin(rd_beats),.dest_clk(sys),.dest_out_bin(rd_sys));
    xpm_cdc_gray #(.WIDTH(32),.DEST_SYNC_FF(4),.REG_OUTPUT(1)) count_wr(
        .src_clk(clk),.src_in_bin(wr_beats),.dest_clk(sys),.dest_out_bin(wr_sys));
    reg [31:0] sampled_pc;
    reg [13:0] sample_div;
    always @(posedge sys)begin
       if(reset)begin preferences<=4;sample_div<=0;sampled_pc<=0;end
       else begin
          if(lab && io_wr && io_addr==32'h005000bc && io_mask==15 && io_data[2:0]<=4)preferences<=io_data;
          sample_div<=sample_div+1;
          if(!sample_div)sampled_pc<=pc;
       end
    end
    reg [31:0] metric;
    always @*case(io_addr[5:2])
      0:metric=sampled_pc;1:metric=issues;2:metric=retired;3:metric=cycles;
      4:metric=stalls;5:metric=ihit;6:metric=imiss;7:metric=dhit;8:metric=dmiss;
      9:metric=rd_sys;10:metric=wr_sys;
      14:metric=flips_count;15:metric=preferences;
      default:metric=gfx_read;
    endcase
    assign io_read=io_addr[31:6]==(32'h00500080>>6)?metric:io_addr==32'h00400010 ? {30'd0,owner} : granted ? storage_read:io_addr[31:12]==20'h00802 ? boot_read:
                   io_addr[31:12]==20'h00300 ? keys_read:
                   io_addr[31:12]==20'h00600 ? (gaming?audio_read:0):
                   io_addr[31:12]==20'h00500 ? gfx_read:0;
    wire wreq,wacc,wret,wtake,rreq,racc,rret,rtake;
    wire [180:0] wcmd,rcmd;
    wire [130:0] rreply;
    wire send,sent,ticket_valid,ticket_pop,report,report_ok;
    wire [5:0] tx_ticket,ticket;
    native_gpu gfx(sys,reset,frame,presented,(!owner[1] || lab) && io_addr[11:6]!=2 && io_addr[11:3]!=9'h008 && io_wr && io_addr[31:12]==20'h00500,
        io_mask,io_addr[11:0],io_data,gfx_read,send,sent,tx_ticket,
        music,music_addr,music_ack,music_valid,wreq,wacc,wcmd,wret,wtake,response,
        upload_error,writes,flips_count,peak);
    crossing #(.W(181)) uploads(sys,sys_resetn,wreq,wacc,wcmd,clk,resetn,req[1],grant[1],cmd[1]);
    crossing #(.W(131)) receipts(clk,resetn,valid[1],ready[1],reply,sys,sys_resetn,wret,wtake,response);
    crossing #(.W(6)) flips(sys,sys_resetn,send,sent,tx_ticket,pix,pix_resetn,ticket_valid,ticket_pop,ticket);
    crossing #(.W(96)) vblanks(pix,pix_resetn,report,report_ok,stats,sys,sys_resetn,frame,1'b1,report_bus);
    crossing #(.W(36)) lines(pix,pix_resetn,rreq,racc,rcmd[179:144],clk,resetn,req[2],grant[2],cmd[2][179:144]);
    assign cmd[2][180]=0;
    assign cmd[2][143:0]=0;
    crossing #(.W(131)) pixels(clk,resetn,valid[2],ready[2],reply,pix,pix_resetn,rret,rtake,rreply);
    wire text_write=io_wr && io_addr[31:13]==19'h00100;
    wire [49:0] text_data;
    wire text_valid;
    crossing #(.W(50)) characters(sys,sys_resetn,text_write || switching,video_ready,
         {switching,io_addr[12:0],io_mask,(switching && io_data[2])?32'd0:io_data},pix,pix_resetn,text_valid,1'b1,text_data);
    wire [207:0] panel;
    wire panel_valid,panel_ready;
    wire [7:0] sound_flags={entry_seen,sealed,AUD_SD,concert[31],concert[30],|audio_trace[63:48],|audio_trace[47:32],gaming};
    crossing #(.W(208)) details(sys,sys_resetn,frame,panel_ready,
         {lab?lab_perf:{bytes_read[19:8],low_mark,high_mark},{underruns[7:0],peak},{report_bus[95:80],flips_count[15:0]},
         gaming?{audio_trace[63:48],led_word[31:16]}:lab?{2{led_word[31:16]}}:elapsed,diag_n[7]?board_report:lab?lab_hash:pc,led,read_count,sound_flags,aperture},pix,pix_resetn,panel_valid,1'b1,panel);
    scanout #(.HIGH(HIGH)) display(pix,pix_resetn,ticket_valid,ticket,ticket_pop,rreq,racc,rcmd,rret,rtake,rreply,
          report,stats,report_ok,text_valid,text_data,panel_valid,panel,uart_tx,VGA_R,VGA_G,VGA_B,VGA_HS,VGA_VS);

    always @(posedge sys)begin
        if(!sys_resetn)entry_seen<=0;
        else if(fetch && up_result && up_take && up_reply[130:128]==3'b100 && pc==32'h80000000 && sealed)
            entry_seen<=1;
    end
    wire failed=(|underruns) || access_error || failed_s || upload_error || monitor[3] || (|monitor[31:16]) || (|cpu_fault);
    assign led={failed,overflow,error_sticky,led_word[12:0]};
endmodule
