`timescale 1ns/1ps
// Four-wire mode 0. CS setup/hold and every clock half-period are at
// least HALF clocks. The only sampling clock in this module is clk.
module acl_spi #(parameter HALF=25)(
 input clk,reset,miso,start,input [6:0] bits,input [23:0] request,
 output reg cs,sck,mosi,done,output reg [47:0] rx);
 (* ASYNC_REG="TRUE", SHREG_EXTRACT="NO" *) reg [1:0] miso_ff;
 always @(posedge clk)miso_ff<={miso_ff[0],miso};
 reg [23:0] tx;
 reg [6:0] left;
 reg [7:0] timer;
 always @(posedge clk)begin
   done<=0;
   if(reset)begin cs<=1;sck<=0;mosi<=0;left<=0;timer<=0;rx<=0;end
   else if(cs)begin
     if(start)begin
       tx<=request;mosi<=request[23];cs<=0;sck<=0;timer<=HALF-1;left<=bits;rx<=0;
     end
   end else if(timer!=0)timer<=timer-1'b1;
   else begin
     timer<=HALF-1;
     if(!left)begin cs<=1;done<=1;mosi<=0;end
     else if(!sck)begin rx<={rx[46:0],miso_ff[1]};sck<=1;end
     else begin sck<=0;left<=left-1'b1;tx<=tx<<1;mosi<=tx[22];end
   end
 end
endmodule

module acl362 #(parameter HALF=25,MS=50000)(
 input clk,reset,miso,output cs,sck,mosi,
 output reg [23:0] identity,output reg [15:0] config_read,
 output reg signed [15:0] x,y,z,output reg valid,online,output reg [3:0] fault,output reg [15:0] samples);
 localparam ID=0,STBY=1,FILTER=2,POWER=3,CHECK=4,STATUS=5,XYZ=6,VERIFY=7;
 reg [2:0] phase;
 reg start,waiting;
 reg [23:0] timer;
 reg [17:0] watchdog;
 reg [7:0] stale;
 reg recovered;
 // ADXL362 only. A confirmed missing DATA_READY is the sole reason to
 // replace STBY with a one-shot soft reset, following a fresh ID read.
 wire soft_reset_needed=fault==3 && !recovered && config_read==16'h1412 && identity==24'had1df2;
 reg [6:0] count;
 reg [23:0] op;
 wire done;
 wire [47:0] rx;
 wire hung=waiting && watchdog==20000;
 acl_spi #(.HALF(HALF)) spi(clk,reset||hung,miso,start,count,op,cs,sck,mosi,done,rx);
 always @* begin
   count=24;op=24'h0b0000;
   case(phase)
     ID,VERIFY:count=40;
     STBY:op=soft_reset_needed ? 24'h0a1f52 : 24'h0a2d00;
     FILTER:op=24'h0a2c14;  // +/-2g, 200 Hz ODR, 50 Hz bandwidth
     POWER:op=24'h0a2d12;   // low noise, measurement
     CHECK:begin op=24'h0b2c00;count=32;end
     STATUS:op=24'h0b0b00;
     XYZ:begin op=24'h0b0e00;count=64;end
   endcase
 end
 wire signed [15:0] xx={rx[39:32],rx[47:40]},yy={rx[23:16],rx[31:24]},zz={rx[7:0],rx[15:8]};
 function automatic [15:0] mag(input signed [15:0] a);
   mag=a<0?-a:a;
 endfunction
 wire invalid=mag(xx)>1900 || mag(yy)>1900 || mag(zz)>1900 ||
      (mag(xx)<350 && mag(yy)<350 && mag(zz)<350);
 task automatic retry(input [3:0] reason);
   begin online<=0;fault<=reason;timer<=MS*100;phase<=ID;waiting<=0;stale<=0;end
 endtask
 always @(posedge clk)begin
   start<=0;valid<=0;
   if(reset)begin
     phase<=ID;timer<=MS*20;waiting<=0;watchdog<=0;identity<=0;config_read<=0;
     online<=0;fault<=0;samples<=0;stale<=0;recovered<=0;x<=0;y<=0;z<=0;
   end else if(hung)retry(5);
   else if(waiting)begin
     watchdog<=watchdog+1'b1;
     if(done)begin
       timer<=HALF*4;waiting<=0;
       case(phase)
         ID,VERIFY:begin
           identity<=rx[23:0];
           if(rx[23:0]!=24'had1df2)retry(1);
           else phase<=phase==ID?STBY:CHECK;
         end
         STBY:begin
            if(soft_reset_needed)begin
               recovered<=1;phase<=ID;timer<=MS*5;
            end else phase<=FILTER;
         end
         FILTER:phase<=POWER;
         POWER:phase<=CHECK;
         CHECK:begin
            config_read<=rx[15:0];
            if(rx[15:0]!=16'h1412)retry(2);
            else begin phase<=STATUS;timer<=MS;end
         end
         STATUS:begin
            if(rx[7])retry(6);
            else if(rx[0])phase<=XYZ;
            // Drop stale motion promptly. Cold startup has a longer grace
            // period and never asserts online before a fresh, plausible XYZ.
            else if((online && stale>=30) || stale>=239)retry(3);
            else begin timer<=MS;stale<=stale+1'b1;end
         end
         XYZ:begin
           if(invalid)retry(4);
           else begin
             x<=xx;y<=yy;z<=zz;valid<=1;online<=1;fault<=0;stale<=0;recovered<=0;
             samples<=samples+1'b1;phase<=(&samples[6:0])?VERIFY:STATUS;timer<=MS;
           end
         end
       endcase
     end
   end else if(timer!=0)timer<=timer-1'b1;
   else begin waiting<=1;watchdog<=0;start<=1;end
 end
endmodule

module stable_input #(parameter DEBOUNCE=1000000)(
 input clk,reset,pin,output reg level,press,output wire synced);
 (* ASYNC_REG="TRUE", SHREG_EXTRACT="NO" *) reg [1:0] ff;
 always @(posedge clk)ff<={ff[0],pin};
 assign synced=ff[1];
 reg [20:0] n;
 always @(posedge clk)begin
   press<=0;
   if(reset)begin n<=0;level<=0;end
   else if(ff[1]==level)n<=0;
   else if(n==DEBOUNCE-1)begin level<=ff[1];press<=ff[1];n<=0;end
   else n<=n+1'b1;
 end
endmodule

module tilt_filter(input clk,reset,enable,online,valid,input signed [15:0] x,y,z,
 output reg calibrated,output signed [9:0] yaw_rate,pitch_rate,
 output reg signed [15:0] fx,fy,fz,bx,by,bz);
 function automatic signed [15:0] median(input signed [15:0] a,b,c);
   median=(a>b)?(b>c?b:(a>c?c:a)):(a>c?a:(b>c?c:b));
 endfunction
 function automatic [15:0] abs16(input signed [15:0] a);
   abs16=a<0?-a:a;
 endfunction
 function automatic signed [9:0] curve(input signed [15:0] v);
   // Half gain after the original dead zone. Round ties away from zero.
   if(v>448)curve=192;
   else if(v< -448)curve=-192;
   else if(v>64)curve=($signed(v)-63)>>>1;
   else if(v< -64)curve=($signed(v)+64)>>>1;
   else curve=0;
 endfunction
 reg signed [15:0] x1,x2,y1,y2,z1,z2,mx,my,mz;
 reg [5:0] settle;
 reg warm,update;
 reg signed [20:0] sx,sy,sz;
 wire quiet=abs16(mx-bx)<45 && abs16(my-by)<45 && abs16(mz-bz)<45;
 // Component side up, switches toward the player. The installed ADXL362
 // reports +X when the near edge drops and +Y when the left edge drops.
 // Game camera: yaw positive right, pitch positive up. Never swap axes.
 wire signed [15:0] dx=by-fy;
 wire signed [15:0] dy=fx-bx;
 reg anchored;
 wire active=enable && online && calibrated;
 assign yaw_rate=active?curve(dx):0;
 assign pitch_rate=active?curve(dy):0;
 always @(posedge clk)begin
   update<=0;
   if(reset || !enable)begin
     anchored<=0;settle<=0;calibrated<=0;warm<=0;sx<=0;sy<=0;sz<=0;
     fx<=0;fy<=0;fz<=0;bx<=0;by<=0;bz<=0;
   end else if(!online)begin
     // A transient SPI failure must never turn a held tilt into a new center.
     calibrated<=0;warm<=0;settle<=0;
     fx<=bx;fy<=by;fz<=bz;
   end else begin
     if(valid)begin
       warm<=1;
       x2<=warm?x1:x;y2<=warm?y1:y;z2<=warm?z1:z;
       x1<=x;y1<=y;z1<=z;
       mx<=warm?median(x,x1,x2):x;my<=warm?median(y,y1,y2):y;mz<=warm?median(z,z1,z2):z;
       update<=1;
     end
     if(update)begin
       if(!calibrated && anchored)begin
         // Refill the median window with three fresh samples, restart from rest.
         if(settle==2)calibrated<=1;
         else settle<=settle+1'b1;
       end else if(!calibrated)begin
         if(settle==0 || !quiet)begin
            bx<=mx;by<=my;bz<=mz;settle<=1;sx<=mx;sy<=my;sz<=mz;
         end else if(settle==32)begin
            bx<=sx>>>5;by<=sy>>>5;bz<=sz>>>5;
            fx<=sx>>>5;fy<=sy>>>5;fz<=sz>>>5;calibrated<=1;anchored<=1;
         end else begin sx<=sx+mx;sy<=sy+my;sz<=sz+mz;settle<=settle+1'b1;end
       end else begin
         fx<=fx+(($signed(mx-fx)+2)>>>2);fy<=fy+(($signed(my-fy)+2)>>>2);fz<=fz+(($signed(mz-fz)+2)>>>2);
       end
     end
   end
 end
endmodule

module board_controls #(parameter MS=50000,HALF=25,DEBOUNCE=20*MS)(
 input clk,reset,enable_pin,up_pin,down_pin,right_pin,miso,game,clear,snapshot,
 output cs,sck,mosi,output reg [31:0] actions,input [3:0] probe,output reg [31:0] report,output wire [7:0] up_press_count);
 wire [23:0] identity;
 wire [15:0] config_read,samples;
 wire signed [15:0] x,y,z,fx,fy,fz,bx,by,bz;
 wire valid,online,calibrated;
 wire [3:0] fault,level,press,synced;
 wire [3:0] pins={enable_pin,down_pin,right_pin,up_pin};
 for(genvar j=0;j<4;j=j+1)begin:button
    stable_input #(.DEBOUNCE(DEBOUNCE)) filter(clk,reset,pins[j],level[j],press[j],synced[j]);
 end
 wire enabled=level[3] && synced[3];
 wire signed [9:0] yaw_rate,pitch_rate;
 acl362 #(.MS(MS),.HALF(HALF)) sensor(clk,reset,miso,cs,sck,mosi,identity,config_read,x,y,z,valid,online,fault,samples);
 tilt_filter tilt(clk,reset,enabled,online,valid,x,y,z,calibrated,yaw_rate,pitch_rate,fx,fy,fz,bx,by,bz);
 reg [2:0] pending,armed;
 reg [7:0] up_n,down_n,right_n;
 // Same 20 ms qualified make for desktop and in-game controls.
 assign up_press_count=up_n;
 // Capture is atomic. A make concurrent with snapshot is retained for the next call.
 wire [1:0] state=!enabled?0:|fault?3:calibrated && online?2:1;
 wire [31:0] now={2'b0,pitch_rate,yaw_rate,state,2'b0,pending,level[2:0]&armed};
 always @(posedge clk)begin
    if(reset)begin up_n<=0;down_n<=0;right_n<=0;end
    else begin
      if(press[0])up_n<=up_n+1'b1;
      if(press[1])right_n<=right_n+1'b1;
      if(press[2])down_n<=down_n+1'b1;
    end
    if(reset || clear || !game)begin pending<=0;actions<=0;armed<=0;end
    else begin
      armed<=armed | (~level[2:0] & ~synced[2:0]);
      pending<=(snapshot?3'b0:pending) | (press[2:0]&armed);
      if(snapshot)actions<=now;
    end
    case(probe)
      0:report<={8'ha5,identity};
      1:report<={config_read,4'b0,level,fault,1'b0,calibrated,enabled,online};
      2:report<={y,x};
      3:report<={samples,z};
      4:report<={fy,fx};
      5:report<={by,bx};
      6:report<={bz,fz};
      7:report<=now;
      8:report<={8'hb5,down_n,right_n,up_n};
      9:report<=actions;
      default:report<=0;
    endcase
 end
endmodule
