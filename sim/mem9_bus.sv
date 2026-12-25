`timescale 1ns/1ps
// Three persistent masters and an AXI peer with independent AW/W, B and R
// stalls. The scoreboard allows one buffered read beat at the output and
// checks RREADY on every clock, including same-cycle drain/replacement.
module mem9_bus(input wire clk, output reg done);
  localparam LIMIT=48;
  reg resetn,calibrated;
  reg [2:0] req,ready;
  reg [2:0][180:0] cmd;
  wire [2:0] grant,valid;
  wire [130:0] reply;
  wire [3:0] fault,id;
  wire [31:0] completed;
  wire [26:0] addr;
  wire [7:0] len;
  wire awvalid,wvalid,wlast,bready,arvalid,rready;
  wire [127:0] wdata;
  wire [15:0] wstrb;
  reg awready,wready,bvalid,arready,rlast,rvalid;
  reg [3:0] bid,rid;
  reg [1:0] bresp,rresp;
  reg [127:0] rdata;
  fabric #(.TIMEOUT(LIMIT)) dut(.*);

  reg [31:0] r=32'h9e3779b9;
  function automatic [31:0] step(input [31:0] x);
    reg [31:0] a,b;
    begin a=x^(x<<13);b=a^(a>>17);step=b^(b<<5);end
  endfunction
  always @(posedge clk)r<=step(r);
  function automatic [127:0] memory(input [31:0] address,input integer seqno);
    reg [31:0] k;
    begin
      k=address+16*seqno;
      memory={k,~k,step(k),step(~k)};
    end
  endfunction
  function automatic [180:0] make_cmd(input integer wr,input integer count,
                                    input [31:0] address,input [15:0] mask);
    make_cmd={wr[0],count[3:0],address,mask,memory(address,r[7:0])};
  endfunction
  function automatic [180:0] random_cmd(input [31:0] x);
    reg [31:0] address;
    begin
      // Reserve 256 B to avoid accidental page crossings in legal traffic.
      address=32'h80000000|((x&32'h7ffff)<<8);
      if(x[19])random_cmd=make_cmd(1,0,address+(x[23:20]*16),x[31:16]|16'h0001);
      else random_cmd=make_cmd(0,x[23:20],address,16'b0);
    end
  endfunction
  integer turn,served,count[0:2],full[0:2],n_done,n_read,n_write,n_bad,n_resp;
  integer dual,aw_first,w_first,together,b_pressure,a_pressure,r_pressure,out_pressure,holes;
  integer tags[0:15],faults[0:4],mask_seen;
  task automatic idle_peer;
    begin
      awready=0;wready=0;bvalid=0;bid=0;bresp=0;
      arready=0;rvalid=0;rid=0;rdata=0;rlast=0;rresp=0;ready=0;
    end
  endtask
  task automatic boot;
    begin
      idle_peer();req=0;cmd='0;resetn=0;calibrated=0;
      repeat(3)@(negedge clk);
      if({grant,valid,fault,completed,awvalid,wvalid,bready,arvalid,rready}!==0)
        $fatal(1,"fabric reset did not clear outputs");
      resetn=1;turn=0;served=-1;n_done=0;
      // A pending command must not escape while initially uncalibrated.
      req=7;
      repeat(3)begin
        #2;if({grant,valid,fault,awvalid,wvalid,bready,arvalid,rready}!==0)
           $fatal(1,"uncalibrated transfer");
        @(negedge clk);
      end
      req=0;calibrated=1;
    end
  endtask
  task automatic quiescent;
    begin
      if({awvalid,wvalid,bready,arvalid,rready}!==5'd0)$fatal(1,"spurious AXI traffic");
    end
  endtask
  task automatic start_command;
    integer k,chosen;
    begin
      chosen=-1;
      for(k=0;k<3;k=k+1)
        if(req[(turn+k)%3] && chosen<0)chosen=(turn+k)%3;
      #2;
      if(chosen<0 || grant!==(3'b001<<chosen) || {fault,valid}!==0 || completed!==n_done)
        $fatal(1,"bad round robin req=%b next=%0d grant=%b expected=%0d",req,turn,grant,chosen);
      quiescent();
      turn=(chosen+1)%3;served=chosen;
      @(negedge clk);
      req[chosen]=0;
      // Remove accepted data immediately, other owners retain their commands.
      cmd[chosen]=~cmd[chosen];
      #2;
      if({grant,valid,fault}!==0 || completed!==n_done)$fatal(1,"CHECK phase ownership");
      quiescent();
      @(negedge clk);
    end
  endtask
  task automatic busy_check;
    begin
      if({fault,grant}!==0 || completed!==n_done || id!==served[3:0])
        $fatal(1,"incorrect AXI owner, progress, fault, or duplicate grant");
    end
  endtask
  task automatic finish_response(input [130:0] want,input integer slow);
    integer loops;
    begin
      loops=0;
      ready=r[9:7];ready[served]=0;
      while(!ready[served])begin
        ready=r[9:7];ready[served]=!slow || r[18];
        #2;busy_check();quiescent();
        if(valid!==(3'b1<<served) || reply!==want)
          $fatal(1,"local reply mismatch owner=%0d reply=%h want=%h",served,reply,want);
        if(!ready[served])out_pressure=out_pressure+1;
        @(negedge clk);loops=loops+1;
        if(loops>LIMIT)$fatal(1,"test response starvation");
      end
      ready=0;
    end
  endtask
  // mode 0 always ready, 1 independent stalls, 2 AW first, 3 W first.
  task automatic serve(input integer mode,input integer err);
    reg [180:0] c;
    reg [31:0] a;
    reg [130:0] pending;
    reg [1:0] status;
    integer k,bad,aw_done,w_done,loops,beats,launched,delivered,consume,accept_beat;
    begin
      c=0;
      for(k=2;k>=0;k=k-1)if(req[(turn+k)%3])c=cmd[(turn+k)%3];
      start_command();
      count[served]=count[served]+1;
      a=c[175:144];beats=1+c[179:176];
      // Reference uses remaining bytes, independent of the DUT end-adder.
      bad=(a<32'h80000000 || a>32'h87ffffff || (a%16)!=0 ||
           4096-(a%4096)<beats*16 || (c[180] && (beats!=1 || !c[143:128])));
      if(bad)begin
        n_bad=n_bad+1;
        finish_response({3'b111,128'b0},mode);
      end else if(c[180])begin
        n_write=n_write+1;aw_done=0;w_done=0;loops=0;
        while(!(aw_done && w_done))begin
          awready=mode==1?r[0]:mode==3?loops>=3:1;
          wready=mode==1?r[16]:mode==2?loops>=3:1;
          #2;busy_check();
          if(awvalid!==!aw_done || wvalid!==!w_done || {bready,arvalid,rready,valid}!==0 ||
             addr!==a[26:0] || len!==0 || !wlast || {wstrb,wdata}!==c[143:0])
            $fatal(1,"AW/W payload changed or handshake repeated");
          if(!aw_done && !w_done)begin
            if(awready && wready)together=together+1;
            if(awready && !wready)aw_first=aw_first+1;
            if(wready && !awready)w_first=w_first+1;
          end
          if((awvalid && !awready) || (wvalid && !wready))a_pressure=a_pressure+1;
          if(awready)aw_done=1;
          if(wready)w_done=1;
          @(negedge clk);loops=loops+1;
          if(loops>LIMIT)$fatal(1,"AW/W starvation");
        end
        awready=0;wready=0;bid=served;bresp=err?2'b10:2'b00;
        if(err)n_resp=n_resp+1;
        bvalid=0;
        while(!bvalid)begin
          bvalid=!mode || r[10];#2;busy_check();
          if({awvalid,wvalid,bready,arvalid,rready,valid}!==8'b00100000)
            $fatal(1,"B ordering");
          if(!bvalid)b_pressure=b_pressure+1;
          @(negedge clk);
        end
        bvalid=0;
        finish_response({1'b1,bresp,128'b0},mode);
      end else begin
        n_read=n_read+1;tags[beats-1]=tags[beats-1]+1;
        arready=0;
        while(!arready)begin
          arready=!mode || r[20];#2;busy_check();
          if({awvalid,wvalid,bready,arvalid,rready,valid}!==8'b00010000 ||
             addr!==a[26:0] || len!==beats-1)
             $fatal(1,"AR payload or ordering");
          if(!arready)a_pressure=a_pressure+1;
          @(negedge clk);
        end
        arready=0;rid=served;launched=0;delivered=0;rvalid=0;loops=0;
        while(delivered<beats)begin
          ready=mode?r[11:9]:7;
          if(!rvalid && launched<beats)begin
            rvalid=!mode || r[2] || r[26];
            rlast=launched==beats-1;
            rresp=err && launched==beats/2?2'b10:2'b00;
            rdata=memory(a,launched);
          end
          #2;busy_check();
          if({awvalid,wvalid,bready,arvalid}!==4'd0)$fatal(1,"interleaved transaction");
          if(launched>delivered)begin
            if(launched-delivered!=1 || valid!==(3'b1<<served) || reply!==pending)
               $fatal(1,"read beat dropped, misrouted or overwritten");
            if(!ready[served])out_pressure=out_pressure+1;
          end else if(valid!==0)$fatal(1,"duplicate read beat");
          consume=launched>delivered && ready[served];
          if(rready!==((launched==delivered || consume) && launched<beats))
             $fatal(1,"RREADY bubble or overflow");
          if(!mode && loops!=delivered+(launched>delivered))
             $fatal(1,"unexpected bubble at full rate");
          accept_beat=rready && rvalid;
          if(!rvalid && rready)holes=holes+1;
          if(rvalid && !rready)r_pressure=r_pressure+1;
          if(consume)delivered=delivered+1;
          if(accept_beat)begin
            if(rresp)n_resp=n_resp+1;
            pending={rlast,rresp,rdata};
            launched=launched+1;
            if(consume)dual=dual+1;
          end
          @(negedge clk);
          if(accept_beat)rvalid=0;
          loops=loops+1;
          if(loops>LIMIT*beats)$fatal(1,"read starvation");
        end
        if(launched!=beats || (!mode && loops!=beats+1))$fatal(1,"read count or throughput");
      end
      n_done=n_done+1;idle_peer();
      #1;
      if(completed!==n_done || {fault,valid}!==0)$fatal(1,"completed counter or lingering fault");
    end
  endtask

  task automatic expect_fault(input integer code,input integer grace);
    integer k;
    begin
      for(k=0;k<grace;k=k+1)begin
        #2;
        if(fault!==0)$fatal(1,"premature fault code=%d expected=%d at %d",fault,code,k);
        @(negedge clk);
      end
      // Every fault is terminal until synchronous reset.
      req=7;ready=7;calibrated=1;rvalid=1;bvalid=1;awready=1;wready=1;arready=1;
      repeat(5)begin
        #2;quiescent();
        if(fault!==code || {grant,valid}!==0 || completed!==0)
          $fatal(1,"non-sticky fabric fault %d expected %d",fault,code);
        @(negedge clk);
      end
      faults[code]=faults[code]+1;
    end
  endtask
  task automatic fault_case(input integer which);
    integer owner,write_op;
    begin
      boot();owner=which%3;write_op=which>=10;
      req=1<<owner;cmd[owner]=make_cmd(write_op,write_op?0:2,32'h87fff000,16'hffff);
      start_command();
      if(which==0 || which==1)begin
        if(which==0)calibrated=0;
        expect_fault(which==0?2:1,which==0?1:LIMIT);
      end else if(!write_op)begin
        arready=1;#2;if(!arvalid)$fatal(1,"expected AR");@(negedge clk);arready=0;
        rid=owner;rdata=128'h12345;
        case(which)
          2:expect_fault(1,LIMIT);                         // R timeout
          3:begin rvalid=1;rid=owner+1;expect_fault(4,1);end
          4:begin rvalid=1;rlast=1;expect_fault(4,1);end
          default:begin
            rvalid=1;@(negedge clk);rdata=128'h12346;ready=7;
            case(which)
              5:begin ready=0;expect_fault(1,LIMIT);end   // output stalled
              6:begin rid=owner+1;expect_fault(4,1);end  // wrong ID on replacement
              7:begin rlast=1;expect_fault(4,1);end      // early last on replacement
              8:begin @(negedge clk);rdata=128'h12347;expect_fault(4,1);end
              9:begin
                // Insert one idle cycle, then omit the final RLAST in state R.
                @(negedge clk);rvalid=0;@(negedge clk);rvalid=1;expect_fault(4,1);
              end
            endcase
          end
        endcase
      end else begin
        awready=which!=11;wready=which!=10;
        #2;if(!awvalid || !wvalid)$fatal(1,"expected AW and W");
        @(negedge clk);awready=0;wready=0;
        case(which)
          10,11,12:expect_fault(1,LIMIT);  // W, AW, B
          13:begin bvalid=1;bid=owner+1;expect_fault(3,1);end
          14:begin calibrated=0;expect_fault(2,1);end
        endcase
      end
    end
  endtask
  task automatic single(input [180:0] c,input integer reject,input integer mode,input integer err);
    integer n;
    begin
      n=n_bad;req=1<<turn;cmd[turn]=c;
      serve(mode,err);
      if(n_bad!=n+reject)$fatal(1,"directed boundary case classification %h",c);
    end
  endtask
  integer i,j,total;
  initial begin
    done=0;n_read=0;n_write=0;n_bad=0;n_resp=0;dual=0;aw_first=0;w_first=0;together=0;
    b_pressure=0;a_pressure=0;r_pressure=0;out_pressure=0;holes=0;mask_seen=0;
    for(i=0;i<3;i=i+1)count[i]=0;
    for(i=0;i<16;i=i+1)tags[i]=0;
    for(i=0;i<5;i=i+1)faults[i]=0;
    boot();
    // Continuous requests. Count exactly 400 full rotations of the arbiter.
    req=7;
    for(i=0;i<3;i=i+1)cmd[i]=random_cmd(step(r+i));
    for(i=0;i<1200;i=i+1)begin
      serve(i%4,i%23==0);
      if(served!=i%3)$fatal(1,"round-robin starvation");
      req[served]=1;cmd[served]=random_cmd(r);
    end
    for(i=0;i<3;i=i+1)begin
      full[i]=count[i];
      if(full[i]!=400)$fatal(1,"wrong persistent grant count");
    end
    // Sparse and persistent combinations. Keep every request until granted.
    for(i=0;i<1800;i=i+1)begin
      for(j=0;j<3;j=j+1)if(!req[j] && r[j])begin
        req[j]=1;cmd[j]=random_cmd(step(r^(j*32'h3955a4d1)));
      end
      if(!req)begin req[turn]=1;cmd[turn]=random_cmd(r);end
      mask_seen=mask_seen|(1<<req);
      serve(1,i%17==0);
    end
    while(req!=0)serve(1,0);
    single(make_cmd(0,15,32'h80000000,0),0,0,0);
    single(make_cmd(0,15,32'h87ffff00,0),0,0,0);
    single(make_cmd(0,0,32'h87fffff0,0),0,1,0);
    single(make_cmd(1,0,32'h87fffff0,16'h8000),0,2,0);
    single(make_cmd(1,0,32'h80000000,16'h0001),0,3,1);
    single(make_cmd(0,0,32'h7ffffff0,0),1,1,0);
    single(make_cmd(0,0,32'h88000000,0),1,1,0);
    single(make_cmd(0,1,32'h87fffff0,0),1,1,0);
    single(make_cmd(0,15,32'hfffffff0,0),1,1,0);
    single(make_cmd(0,0,32'h80000001,0),1,1,0);
    single(make_cmd(1,0,32'h8000000f,16'hffff),1,1,0);
    single(make_cmd(1,0,32'h80000000,0),1,1,0);
    single(make_cmd(1,1,32'h80000000,16'hffff),1,1,0);
    for(i=1;i<16;i=i+1)begin
      single(make_cmd(0,i,32'h81101000-16*(i+1),0),0,0,0);
      single(make_cmd(0,i,32'h81101000-16*i,0),1,1,0);
    end
    if(mask_seen!=254 || n_bad!=23 || n_read<500 || n_write<500 || dual<500 ||
       aw_first<100 || w_first<100 || together<100 || n_resp<60 ||
       a_pressure<100 || b_pressure<100 || r_pressure<100 || out_pressure<100 || holes<100)
      $fatal(1,"insufficient bus coverage");
    for(i=0;i<16;i=i+1)if(tags[i]<10)$fatal(1,"insufficient length coverage");
    total=n_done;
    if(total!=n_read+n_write+n_bad)$fatal(1,"fabric completions");
    $display("BUS complete=%0d read=%0d write=%0d DECERR=%0d injected_RESP=%0d lengths=1..16",total,n_read,n_write,n_bad,n_resp);
    $display("BUS persistent=%0d/%0d/%0d mixed_masks=%h total_grants=%0d/%0d/%0d AW_first=%0d W_first=%0d same=%0d",
        full[0],full[1],full[2],mask_seen,count[0],count[1],count[2],aw_first,w_first,together);
    $display("BUS stalls_AW_W_AR=%0d stalls_B=%0d stalls_R=%0d stalls_out=%0d gaps_R=%0d R_replacements=%0d",
        a_pressure,b_pressure,r_pressure,out_pressure,holes,dual);
    for(i=0;i<15;i=i+1)fault_case(i);
    boot();
    single(make_cmd(0,15,32'h87ffff00,0),0,0,0);
    if(faults[1]!=6 || faults[2]!=2 || faults[3]!=1 || faults[4]!=6)$fatal(1,"fault coverage");
    $display("BUS sticky faults timeout=%0d calibration=%0d BID=%0d RID_RLAST=%0d recovery=PASS",
             faults[1],faults[2],faults[3],faults[4]);
    done=1;resetn=0;
  end
endmodule

module mem9_tb;
  bit clk;
  wire cache_done,bus_done;
  always #5 clk=~clk;
  mem9_cache ca(clk,cache_done);
  mem9_bus bu(clk,bus_done);
  initial begin
    wait(cache_done && bus_done);
    $display("PASS MEM9 independent cache and AXI fabric scoreboards");
    $finish;
  end
  initial begin repeat(1000000)@(posedge clk);$fatal(1,"MEM9 watchdog");end
endmodule
