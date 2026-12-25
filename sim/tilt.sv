`timescale 1ns/1ps
module test_tb;
 reg clk=0,reset=1,sw=0,u=0,d=0,r=0,game=1,clear=0,snap=0;
 always #5 clk=~clk;
 wire cs,sck,mosi;
 reg miso=0;
 reg [3:0] probe=7;
 wire [31:0] act,report;
 wire [7:0] up_count;
 board_controls #(.MS(100),.HALF(5)) m(clk,reset,sw,u,d,r,miso,game,clear,snap,cs,sck,mosi,act,probe,report,up_count);
 reg [23:0] id=24'hffffff;
 reg signed [15:0] x=31,y=-46,z=-980;
 reg [7:0] fc=0,pm=0,flags=8'h41;
 reg [63:0] req;
 reg [47:0] resp;
 integer n=0,tr=0,logfile,trace;
 integer resets=0,after_reset=0,stalled_polls=0;
 always @(negedge cs)if(after_reset)begin
    if($time-after_reset<5000)$fatal(1,"short reset holdoff");
    after_reset=0;
 end
 always @(negedge cs)begin n=0;req=0;tr=tr+1;end
 always @(posedge sck)if(!cs)begin
    n=n+1;req=(req<<1)|mosi;
    if(n==16)case(req[15:0])
      16'h0b00:resp={id,24'd0};
      16'h0b2c:resp={fc,pm,32'd0};
      16'h0b0b:resp={flags,40'd0};
      16'h0b0e:resp={x[7:0],x[15:8],y[7:0],y[15:8],z[7:0],z[15:8]};
      16'h0a1f,16'h0a2c,16'h0a2d:resp=0;
      default:$fatal(1,"unexpected request %h",req);
    endcase
 end
 always @(negedge sck)if(!cs && n>=16)begin miso=resp[47];resp=resp<<1;end
 always @(posedge cs)if(n>=16)begin
    if(n==24 && req[23:8]==16'h0b0b && flags==0)stalled_polls=stalled_polls+1;
    if(req[23:8]==16'h0a1f)begin
       if(n!=24 || req[7:0]!=8'h52 || id!=24'had1df2 || {fc,pm}!=16'h1412 || m.fault!=3 || m.online)
          $fatal(1,"invalid sensor reset");
       after_reset=$time;resets=resets+1;fc=0;pm=0;
    end
    if(n==24 && req[23:8]==16'h0a2c)fc=req[7:0];
    if(n==24 && req[23:8]==16'h0a2d)pm=req[7:0];
    if(tr<12)$display("SPI transaction %h n=%d",req,n);
 end
 task clocks(input integer cnt);begin repeat(cnt)@(negedge clk);end endtask
 task sample(input integer cnt);begin repeat(cnt)@(posedge m.valid);clocks(4);end endtask
 task capture;begin snap=1;clocks(1);snap=0;clocks(1);end endtask
 always @(m.fault)$display("fault=%d t=%t",m.fault,$time);
 integer cycle=0,j;
 integer outcomes;
 // X/Y values recorded on this board in out/axis2/axes.json.  Z is a
 // simulated constant for SPI, as the signed camera paths use only X and Y.
 task pose(input integer i,input integer ax,input integer ay,input integer az,
           input integer sx,input integer sy);
   integer h,v;
   begin
     x=ax;y=ay;z=az;sample(36);capture();
     h=$signed(act[19:10]);v=$signed(act[29:20]);
     if(act[9:8]!==2 || ^act===1'bx || h!=m.yaw_rate || v!=m.pitch_rate)
        $fatal(1,"MMIO snapshot %d %h",i,act);
     if((sx==0?h!=0:sx*h<=0) || (sy==0?v!=0:sy*v<=0) ||
        h>192 || h< -192 || v>192 || v< -192)
        $fatal(1,"pose=%d yaw=%d pitch=%d",i,h,v);
     $fdisplay(outcomes,"%0d,%0d,%0d,%0d,%0d,%0d,%h",i,ax,ay,az,h,v,act);
   end
 endtask
 always @(negedge clk)begin
    cycle=cycle+1;
    if(cycle%50==0)$fdisplay(logfile,"%0d,%b,%b,%b,%b,%b,%b,%b,%b,%b,%b,%b,%0d,%0d,%0d",cycle,u,r,d,m.level[0],m.level[1],m.level[2],m.pending[0],m.pending[1],m.pending[2],clear,game,m.up_n,m.right_n,m.down_n);
    if(m.valid)$fdisplay(trace,"%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d,%0d",cycle,m.x,m.y,m.z,m.fx,m.fy,m.fz,m.state,m.yaw_rate,m.pitch_rate);
 end
 initial begin
    // Independent scalar check for every signed projection and half-unit tie.
    for(j=-32768;j<32768;j=j+1)begin:verify_gain
       integer old,got;
       old=j<0?-j:j;
       old=old<64?0:old>448?384:old-64;
       got=$signed(m.tilt.curve(j));
       if(got!=(j<0?-1:1)*((old+1)/2))$fatal(1,"gain %d got %d",j,got);
    end
    $display("PASS all 65536 tilt projections, half gain, dead zone 64, clip 192");
    logfile=$fopen("buttons.csv","w");trace=$fopen("tilt.csv","w");
    $fdisplay(logfile,"clk,U,R,D,held_U,held_R,held_D,make_U,make_R,make_D,flush,game,nU,nR,nD");
    $fdisplay(trace,"clk,x,y,z,fx,fy,fz,state,yaw,pitch");
    clocks(8);reset=0;sw=1;
    wait(m.fault==1);if(m.online || m.yaw_rate)$fatal(1,"bad id");
    if(resets)$fatal(1,"reset on missing ID");
    id=24'had1df2;flags=0;
    wait(resets==1);
    if(stalled_polls!=240 || m.online || m.samples)$fatal(1,"cold grace %d",stalled_polls);
    wait(stalled_polls>=490);
    if(resets!=1 || m.online || m.samples)$fatal(1,"ghost data or repeated reset");
    flags=8'h41;
    wait(!m.calibrated);wait(m.calibrated);sample(3);
    if({fc,pm}!=16'h1412 || m.bx!=31 || m.by!=-46 || m.bz!=-980)$fatal(1,"calibration");
    x=1300;sample(1);x=31;sample(5);
    if(m.yaw_rate || m.pitch_rate)$fatal(1,"spike");
    for(j=0;j<12;j=j+1)begin x=31+(j%2?15:-15);y=-46+j;sample(1);if(m.yaw_rate || m.pitch_rate)$fatal(1,"noise");end
    x=550;y=-500;sample(24);
    if(m.yaw_rate!=192 || m.pitch_rate!=192)$fatal(1,"positive %d %d",m.yaw_rate,m.pitch_rate);
    x=-600;y=600;sample(24);
    if(m.yaw_rate!=-192 || m.pitch_rate!=-192)$fatal(1,"negative");
    sw=0;clocks(4);
    if(m.yaw_rate || m.pitch_rate || m.state!=0)$fatal(1,"sw off");
    clocks(2100);sw=1;wait(!m.calibrated);wait(m.calibrated);sample(3);
    if(m.yaw_rate || m.pitch_rate || m.bx!=-600)$fatal(1,"rebase");
    stalled_polls=0;flags=0;wait(m.fault==3);
    if(stalled_polls!=31 || m.online)$fatal(1,"stale response %d",stalled_polls);
    wait(resets==2);flags=8'h41;wait(!m.calibrated);wait(m.calibrated);
    $display("PASS ADXL362 cold=240 runtime=31 one-shot soft recovery, ID, delay, rearm");
    x=2047;wait(m.fault==4);x=31;y=-46;wait(!m.calibrated);wait(m.calibrated);
    flags=8'h81;wait(m.fault==6);flags=8'h41;wait(!m.calibrated);wait(m.calibrated);
    pm=0;wait(m.fault==2);wait(!m.calibrated);wait(m.calibrated);
    id=24'hffffff;wait(m.fault==1);id=24'had1df2;wait(!m.calibrated);wait(m.calibrated);
    wait(m.sensor.waiting);force m.sensor.done=0;wait(m.fault==5);release m.sensor.done;wait(!m.calibrated);wait(m.calibrated);
    $display("Recovered after wrong ID, stale, OOR, status, config, link loss and SPI watchdog");
    sw=0;clocks(2100);x=43;y=7;z=-821;sw=1;wait(m.calibrated);sample(3);
    if(m.bx!=43 || m.by!=7 || m.bz!=-821)$fatal(1,"not neutral");
    outcomes=$fopen("poses.csv","w");
    $fdisplay(outcomes,"pose,x,y,z,yaw,pitch,actions");
    pose(0,43,7,-821,0,0);
    pose(1,-372,46,-821,0,-1); // far edge low
    pose(2,444,24,-821,0,1);   // near edge low
    pose(3,17,563,-821,-1,0);
    pose(4,6,-468,-821,1,0);
    pose(5,8,-45,-821,0,0);
    pose(6,-280,-270,-720,1,-1);
    pose(7,300,326,-650,-1,1);
    pose(8,43,7,800,0,0);
    // Failed samples kill both rates. A held tilt on reconnect is never
    // treated as the new center. The first outputs after recovery are zero.
    x=43;y=-320;z=-795;sample(35);flags=0;wait(m.fault==3);clocks(4);
    if(m.state!=3 || m.pitch_rate || m.yaw_rate || m.calibrated)$fatal(1,"fault gating");
    flags=8'h41;wait(m.calibrated);clocks(2);
    if(m.bx!=43 || m.by!=7 || m.bz!=-821 || m.yaw_rate || m.pitch_rate)$fatal(1,"zero moved on retry");
    pose(9,43,-320,-795,1,0);
    pose(10,43,7,-821,0,0);
    // At a steep initial pose, changing only Z must not swap either axis.
    sw=0;clocks(2100);x=790;y=10;z=-355;sw=1;wait(m.calibrated);
    pose(11,790,10,330,0,0);
    pose(12,790,300,330,-1,0);
    pose(13,560,10,-530,0,-1);
    sw=0;clocks(2100);x=-10;y=-797;z=-350;sw=1;wait(m.calibrated);
    pose(14,-10,-797,360,0,0);
    pose(15,260,-797,-250,0,1);
    pose(16,-10,-534,620,-1,0);
    flags=0;wait(m.fault==3);sw=0;clocks(2100);flags=8'h41;
    x=18;y=24;z=-800;wait(m.online);sample(6);sw=1;wait(m.calibrated);
    if(m.bx!=18 || m.by!=24 || m.bz!=-800)$fatal(1,"new center after SW2");
    pose(17,18,24,-800,0,0);
    $fclose(outcomes);
    $display("PASS 18 poses through SPI and MMIO, board medians, cross-axis, no Z swap, retain center on retry, SW2 rebase");
    repeat(8)begin u=1;clocks(150);u=0;clocks(190);end
    capture();if(act[5:0])$fatal(1,"false make");
    u=1;clocks(1999);if(m.level[0])$fatal(1,"early");
    clocks(180);capture();if(act[5:0]!=9)$fatal(1,"press");
    repeat(5)begin u=0;clocks(180);u=1;clocks(300);end
    clocks(20000);capture();if(act[5:0]!=1 || m.up_n!=1)$fatal(1,"repeat");
    u=0;clocks(2100);capture();if(act[5:0])$fatal(1,"break");
    r=1;d=1;clocks(2200);capture();if(act[5:0]!=54)$fatal(1,"chord");
    clear=1;clocks(1);clear=0;clocks(4000);capture();if(act[5:0])$fatal(1,"pause leak");
    r=0;d=0;clocks(2200);
    repeat(3)begin u=1;clocks(2100);u=0;clocks(2100);capture();if(act[5:0]!=8)$fatal(1,"tap");end
    game=0;u=1;clocks(2300);game=1;clocks(2200);capture();
    if(act[5:0] || m.up_n!=5 || m.down_n!=1 || m.right_n!=1)$fatal(1,"rearm");
    if(up_count!==5)$fatal(1,"lost owner-independent make");
    game=0;clear=1;clocks(4500);
    if(up_count!==5)$fatal(1,"make repeated across owner change");
    clear=0;u=0;clocks(2150);
    repeat(6)begin u=1;clocks(130);u=0;clocks(210);end
    if(up_count!==5)$fatal(1,"desktop bounce");
    u=1;clocks(2250);if(up_count!==6)$fatal(1,"desktop press");
    u=0;clocks(2200);m.up_n=8'hff;u=1;clocks(2200);
    if(up_count!==0)$fatal(1,"make rollover");
    reset=1;clocks(5);if(act || up_count!==0 || m.calibrated)$fatal(1,"reset");
    $display("PASS R12 BTNU desktop bounce, held across owners, new make, wrap, reset");
    $fclose(logfile);$fclose(trace);
    $display("PASS tilt SPI, 32 stable, median/IIR, switch kill, reset, 20ms make/break, buttons, rearm");
    $finish;
 end
 initial #30000000 $fatal(1,"timeout tr=%d fault=%d state=%d",tr,m.fault,m.state);
endmodule
