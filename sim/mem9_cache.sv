`timescale 1ns/1ps
// Behavioral DDR and split, direct-mapped cache scoreboard. No hierarchical
// references to DUT internals. Drive at the falling edge and sample 2 ns
// later, so all valid/ready pairs are stable at the active edge.
module mem9_cache(input wire clk, output reg done);
  reg resetn,en,fetch,invalidate,req,take,sent,incoming;
  reg [180:0] cmd;
  reg [130:0] response;
  wire [1:0] ca,cr,cs,cp;
  wire [130:0] cy[0:1];
  wire [180:0] cd[0:1];
  wire [31:0] ih[0:1],im[0:1],dh[0:1],dm[0:1],uc[0:1],st[0:1],fe[0:1];
  for(genvar g=0; g<2; g=g+1) begin: bank
    h13_cache #(.ENABLE(g)) dut(
      .clk(clk),.resetn(resetn && en==g),.fetch(fetch),.invalidate(invalidate),
      .req(req),.accept(ca[g]),.cmd(cmd),.result(cr[g]),.take(take),.reply(cy[g]),
      .send(cs[g]),.sent(sent),.downstream(cd[g]),.incoming(incoming),.pop(cp[g]),
      .response(response),.ihit(ih[g]),.imiss(im[g]),.dhit(dh[g]),.dmiss(dm[g]),
      .uncached(uc[g]),.stores(st[g]),.fences(fe[g]));
  end
  wire accept=ca[en],result=cr[en],send=cs[en],pop=cp[en];
  wire [180:0] downstream=cd[en];
  wire [130:0] reply=cy[en];
  reg [31:0] r=32'h7d63d210;
  function automatic [31:0] next(input [31:0] x);
    reg [31:0] u,v;
    begin u=x^(x<<13);v=u^(u>>17);next=v^(v<<5);end
  endfunction
  always @(posedge clk)r<=next(r);

  // Eight independent 8 KiB spans. Slots 0..639 are cacheable and the
  // remaining framebuffer and asset spans must be bypassed.
  function automatic [31:0] base(input integer slot);
    begin
      case(slot/128)
        0:base=32'h80000000;
        1:base=32'h80200000;
        2:base=32'h81000000;
        3:base=32'h87ffe000;
        4:base=32'h807fe000;
        5:base=32'h80800000;
        6:base=32'h80ffe000;
        default:base=32'h80a00000;
      endcase
      base=base+64*(slot%128);
    end
  endfunction
  reg [127:0] ram[0:4095],mirror[0:1023];
  integer resident[0:255];
  integer ihits,imisses,dhits,dmisses,bypass,writes,fences;
  integer merges,failures,early,missing,stalls,wait_down,wait_cpu,attempts;
  integer lanes[0:3];
  integer current_slot;
  task automatic counters;
    begin
      if({ih[en],im[en],dh[en],dm[en],uc[en],st[en],fe[en]}!==
         {ihits,imisses,dhits,dmisses,bypass,writes,fences})
        $fatal(1,"cache counter mismatch after request %0d",attempts);
    end
  endtask
  task automatic boot(input integer enable);
    integer n,j;
    begin
      en=enable;resetn=0;invalidate=0;fetch=0;req=0;cmd=0;take=0;sent=0;incoming=0;response=0;
      repeat(4)@(negedge clk);
      ihits=0;imisses=0;dhits=0;dmisses=0;bypass=0;writes=0;fences=0;
      merges=0;failures=0;early=0;missing=0;stalls=0;wait_down=0;wait_cpu=0;attempts=0;
      for(n=0;n<4;n=n+1)lanes[n]=0;
      for(n=0;n<256;n=n+1)resident[n]=-1;
      for(n=0;n<4096;n=n+1)
        for(j=0;j<4;j=j+1)ram[n][j*32+:32]=next(32'h2340812a+n*4+j);
      if({accept,result,send,pop}!==4'b0000)$fatal(1,"cache not quiescent at reset");
      counters();resetn=1;
    end
  endtask
  task automatic fence;
    integer n;
    begin
      // A competing request must not enter on the barrier edge.
      req=1;invalidate=1;#2;
      if({accept,result,send,pop}!==4'b0000)$fatal(1,"cache accepted request with fence");
      @(negedge clk);invalidate=0;req=0;fences=fences+1;
      for(n=0;n<256;n=n+1)resident[n]=-1;
      counters();
    end
  endtask
  // Failure injection: 1..4 RESP error on specified fill beat, 5..7 early
  // RLAST, 8 missing RLAST. For single transfers any nonzero code is RESP.
  task automatic access_line(input integer slot,input integer wordno,input integer inst,
                        input integer wr,input [15:0] mask,input integer err,input integer slow);
    reg [31:0] addr;
    reg [127:0] data,before_write,after_write;
    reg [180:0] transaction,expected_down;
    reg [130:0] expected;
    integer idx,hit,cacheable,fill,access_mem,wordidx,beat,n,k,delay_cycles,count;
    begin
      attempts=attempts+1;current_slot=slot;
      idx=128*inst+slot%128;wordidx=4*slot+wordno;
      addr=base(slot)+16*wordno;
      data={next(r),r,~r,next(~r)};
      transaction={wr[0],4'd0,addr,mask,data};
      cacheable=en && slot<640;
      hit=cacheable && resident[idx]==slot;
      fill=cacheable && !wr && !hit;
      access_mem=wr || !hit;
      expected_down=fill?{1'b0,4'd3,base(slot),144'b0}:transaction;
      before_write=ram[wordidx];after_write=before_write;
      if(wr)begin
        writes=writes+1;
        for(k=0;k<16;k=k+1)if(mask[k])after_write[8*k+:8]=data[8*k+:8];
      end else if(!cacheable)bypass=bypass+1;
      else if(hit)begin
        if(inst)ihits=ihits+1;else dhits=dhits+1;
      end else begin
        if(inst)imisses=imisses+1;else dmisses=dmisses+1;
        lanes[wordno]=lanes[wordno]+1;
      end
      if(err && !access_mem)$fatal(1,"test attempted DDR failure on hit");
      req=1;fetch=inst;cmd=transaction;take=slow?r[7]:1;sent=slow?r[8]:1;#2;
      if({accept,send,pop,result}!==4'b1000)$fatal(1,"CPU request not accepted");
      @(negedge clk);req=0;cmd=~transaction;fetch=!inst;
      #2;
      if({accept,send,pop,result}!==0)$fatal(1,"unrequested handshake in lookup");
      @(negedge clk);
      if(access_mem)begin
        delay_cycles=slow?r[2:0]:0;
        wait_down=wait_down+delay_cycles;
        for(n=0;n<=delay_cycles;n=n+1)begin
          sent=n==delay_cycles;take=r[7];#2;
          if({accept,send,pop,result}!==4'b0100 || downstream!==expected_down)
             $fatal(1,"cache downstream changed at slot %0d expected %h got %h",slot,expected_down,downstream);
          @(negedge clk);
        end
        sent=0;count=fill?4:1;
        if(fill && err>=5 && err<=7)begin count=err-4;early=early+1;end
        if(fill && err==8)missing=missing+1;
        for(beat=0;beat<count;beat=beat+1)begin
          delay_cycles=slow?r[2:0]:0;
          stalls=stalls+delay_cycles;
          for(n=0;n<=delay_cycles;n=n+1)begin
            incoming=n==delay_cycles;take=r[23];
            if(!incoming)response={3'b111,data};
            else if(fill)response={beat==count-1 && err!=8,err==beat+1?2'b10:2'b00,ram[slot*4+beat]};
            else response={1'b1,err?(err[0]?2'b10:2'b11):2'b00,wr?128'b0:before_write};
            #2;
            if({accept,send,pop,result}!==4'b0010)
               $fatal(1,"word dropped or premature completion at slot %0d beat %0d",slot,beat);
            @(negedge clk);
          end
          incoming=0;
        end
        if(err)failures=failures+1;
        if(fill)begin
          expected=err?{3'b110,128'b0}:{3'b100,before_write};
          resident[idx]=err?-1:slot;
          if(!err)for(k=0;k<4;k=k+1)mirror[idx*4+k]=ram[slot*4+k];
        end else begin
          expected=response;
          if(wr)begin
            // Model uncertain memory after a failed write. A stale D hit or
            // an optimistic merge would both return the wrong next value.
            ram[wordidx]=err?~after_write:after_write;
            if(hit && err)resident[idx]=-1;
            if(hit && !err)begin
              merges=merges+1;
              for(k=0;k<16;k=k+1)if(mask[k])mirror[idx*4+wordno][k*8+:8]=data[k*8+:8];
            end
          end
        end
        response=~response;
      end else expected={3'b100,mirror[idx*4+wordno]};
      delay_cycles=slow?r[2:0]:0;wait_cpu=wait_cpu+delay_cycles;
      for(n=0;n<=delay_cycles;n=n+1)begin
        take=n==delay_cycles;sent=r[21];#2;
        if({accept,send,pop,result}!==4'b0001 || reply!==expected)
          $fatal(1,"cache reply slot %0d word %0d hit %0d error %0d expected %h got %h",slot,wordno,hit,err,expected,reply);
        @(negedge clk);
      end
      take=0;sent=0;counters();
    end
  endtask
  task automatic summary;
    integer k;
    begin
      $display("CACHE enable=%0d requests=%0d I_hit=%0d I_miss=%0d D_hit=%0d D_miss=%0d bypass=%0d stores=%0d merge=%0d fence=%0d",
          en,attempts,ihits,imisses,dhits,dmisses,bypass,writes,merges,fences);
      $display("CACHE enable=%0d stalls_down=%0d stalls_incoming=%0d stalls_cpu=%0d errors=%0d early=%0d missing=%0d miss_words=%0d/%0d/%0d/%0d",
          en,wait_down,stalls,wait_cpu,failures,early,missing,lanes[0],lanes[1],lanes[2],lanes[3]);
      if(wait_down<50 || stalls<50 || wait_cpu<50 || failures<4 || fences<1)$fatal(1,"cache stall coverage");
      if(en)begin
        if(ihits<50 || dhits<50 || imisses<50 || dmisses<50 || merges<64 || early<3 || missing<1)
          $fatal(1,"cache directed coverage");
        for(k=0;k<4;k=k+1)if(lanes[k]<25)$fatal(1,"cache beat coverage");
      end else if(ihits+imisses+dhits+dmisses+merges!=0)$fatal(1,"disabled cache hit");
    end
  endtask
  integer i,j,m,s,a,b,op,inj;
  initial begin
    done=0;
    boot(0);
    for(i=0;i<256;i=i+1)begin
      s=r[9:0];op=r[11:10];
      access_line(s,i%4,op==1,op==2,op==2?16'h5a33:0,i%19==0,1);
      access_line(s,i%4,op==1,0,0,0,0);
      if(i%47==0)fence();
    end
    summary();
    boot(1);
    // Every slot and both endpoints of every line, including 0x87fffff0.
    for(i=0;i<1024;i=i+1)begin
      access_line(i,i%4,0,0,0,0,i%2);
      for(j=0;j<4;j=j+1)access_line(i,j,0,0,0,0,0);
    end
    // Separate I/D views. Stores update D, previously fetched instructions
    // retain their bytes until FENCE, then both sides see backing DDR.
    for(i=0;i<128;i=i+1)begin
      access_line(i,i%4,1,0,0,0,0);
      access_line(i,i%4,0,0,0,0,0);
      access_line(i,i%4,0,1,16'hffff,0,1);
      access_line(i,i%4,1,0,0,0,1);
      access_line(i,i%4,0,0,0,0,1);
    end
    fence();
    for(i=0;i<128;i=i+1)begin
      access_line(i,i%4,1,0,0,0,0);
      access_line(i,i%4,0,0,0,0,0);
    end
    for(j=0;j<4;j=j+1)for(m=0;m<16;m=m+1)begin
      access_line(0,j,0,1,16'b1<<m,0,1);
      for(i=0;i<4;i=i+1)access_line(0,i,0,0,0,0,0);
    end
    // Conflicting writes do not allocate. A failed B invalidates its
    // matching line. Bad refills may not leave either tag resident.
    for(i=1;i<=8;i=i+1)begin
      s=i+256;
      access_line(s,0,0,0,0,0,1);
      access_line(s+128,1,0,1,16'hf0f0,0,1);
      access_line(s,3,0,0,0,0,0);
      access_line(s,2,0,1,16'h300c,1+(i%2),1);
      access_line(s,2,0,0,0,0,1);
      access_line(s+128,i%4,0,0,0,i,1);
      access_line(s,0,0,0,0,0,1);
      access_line(s+128,0,0,0,0,i,0);
      access_line(s+128,1,0,0,0,0,0);
      access_line(768+i,2,0,0,0,i,1);
    end
    // Mixed cold accesses, hot reuse, aliases, and back-to-back transfers.
    s=0;
    for(i=0;i<6000;i=i+1)begin
      if(r[13] || i==0)s=r[9:0];
      else if(r[14:13]==2)s=(s+128)%1024;
      a=r[18:17];b=r[20:19];op=r[24:23];
      inj=op==2 && r[29:25]==0;
      access_line(s,a,op==1,op==2,op==2?(r[15:0]|16'h1):0,inj,b!=0);
      if(i%83==0)fence();
    end
    summary();done=1;resetn=0;
  end
endmodule
