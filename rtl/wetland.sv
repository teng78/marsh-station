`timescale 1ns/1ps
// Each stage advances on the same enable. The last pixel survives arbitrary
// upload backpressure. Coordinates cover exactly 4096 steps per full turn.
module wetland(input clk,reset,ce,feed,input [9:0] x,y,input [12:0] overlay,
 input [31:0] camera,env,output reg valid,output reg [11:0] color);
 (* rom_style="distributed" *) reg [11:0] az[0:799],el[0:599];
 (* rom_style="block" *) reg [31:0] heights[0:4095];
 (* rom_style="block" *) reg [17:0] clouds[0:4095];
 initial begin
    $readmemh("rtl/az.hex",az);$readmemh("rtl/el.hex",el);
    $readmemh("rtl/ridges.hex",heights);$readmemh("rtl/clouds.hex",clouds);
 end
 wire [15:0] time_q=env[15:0];
 wire [11:0] u=camera[11:0]+az[x],v=camera[27:16]+el[y];
 wire [11:0] wind=u+time_q[13:2];
 reg [31:0] terrain;
 reg [17:0] cloud;
 reg [11:0] a,b,c,d;
 reg [12:0] over1,over2;
 reg [2:0] dith,dith2;
 reg [9:0] i,j,xi,yj;
 reg v1,v2;
 wire [11:0] du=a-12'd203;
 wire [11:0] dv=b-12'd1050;
 wire [23:0] r1=$signed(du)*$signed(du);
 wire [23:0] r2=$signed(dv)*$signed(dv);
 reg [23:0] radius;
 reg [11:0] summit,ridge,forest,cloudtop,cloudbase,shore;
 reg [7:0] sparkle;
 wire [11:0] ripple=a+{b[4:0],4'd0}+{b[7:5],6'd0}+time_q[12:1];
 reg [11:0] flow;
 reg [5:0] sun;
 wire [5:0] jitter=time_q[5]?~time_q[5:0]:time_q[5:0];
 wire [11:0] grass_u=a+{9'd0,jitter[4:2]}+b[10:4];
 reg [11:0] reed;
 reg [11:0] blade;
 reg [5:0] seed;
 wire night=env[16];
 wire sunset=env[17] && {1'b0,dith2}<env[23:20];
 wire [11:0] dist_sky=d+{dith2,2'b00};
 wire [11:0] sky=night?
    (dist_sky<912?12'h112:dist_sky<978?12'h224:dist_sky<1024?12'h237:
     dist_sky<1072?12'h448:dist_sky<1112?12'h759:dist_sky<1152?12'hb78:12'hfa8):
    sunset?(dist_sky<952?12'h346:dist_sky<1020?12'h658:dist_sky<1080?12'h968:
      dist_sky<1120?12'hd88:dist_sky<1164?12'hfb8:12'hfd9):
    dist_sky<572?12'h258:dist_sky<740?12'h369:dist_sky<882?12'h47a:
    dist_sky<946?12'h58b:dist_sky<1010?12'h69c:dist_sky<1060?12'h7ad:
    dist_sky<1110?12'h8ce:dist_sky<1160?12'hade:12'hced;
 wire [11:0] haze=night?12'hb8a:sunset?12'hfbb:12'hdef;
 wire [11:0] water=night?(d<1252?12'h347:d<1320?12'h235:12'h124):
    sunset?(d<1240?12'h967:d<1330?12'h657:12'h436):
    d<1248?12'h6bc:d<1300?12'h4ab:d<1380?12'h389:12'h267;
 wire [11:0] strand=12'd1380-{4'd0,seed,2'd0}/4;
 wire [11:0] star_x=c[11:6]*21+d[11:6]*47;
 wire [11:0] star_y=d[11:6]*13+c[11:6]*27;
 wire [5:0] glint=c[5:0]-star_x[5:0];
 wire [5:0] drift=d[5:0]-star_y[5:0]-(d>1140?time_q[6:3]:0);
 wire [11:0] glimmer=night?12'hfea:sunset?12'hfd9:12'hcef;
 wire [11:0] foam=night?12'h569:sunset?12'hda9:12'h9dd;
 wire [11:0] beach=night?12'h132:sunset?12'h432:12'h353;
 wire [11:0] reed_color=night?12'h253:sunset?12'h963:12'h684;
 reg [11:0] base,bank_color,final_bg;
 wire [11:0] wphase=flow+{d[3:0],3'b000};
 wire [11:0] light_dx=c-203;
 wire [11:0] reflection=light_dx[11]?-light_dx:light_dx;
 wire [11:0] pole=shore-{6'b0,seed};
 // Low viewing angles: stagger short blades per 32 by 32 world cell.
 wire [4:0] key=c[9:5]^d[8:4]^{d[5:3],c[11:10]};
 wire [4:0] sx=c[4:0]-{d[7:5],2'b00}-key;
 wire [4:0] sy=d[4:0]-(c[9:5]^d[11:7]);
 wire [4:0] lx=sx+sy[4:2];
 wire [4:0] rx=sx-sy[3:1];
 wire [11:0] turf=night?12'h132:sunset?12'h542:12'h363;
 wire [11:0] high_cloud=cloudtop-12'd521;

 always @*begin
    base=sky;
    if(!env[24])begin
      if(radius<3025)base=night?12'hfea:12'hffc;
      if(radius<2116)base=night?12'hffe:12'hfff;
      if(d>=high_cloud && d<cloudbase-521 && !night)base=sunset?12'h978:12'h7ac;
      if(d>=cloudtop && d<cloudbase)base=d+3>=cloudbase?(night?12'h976:12'hfff):haze;
      if(night && d<1090 && glint==0 && drift==0)base=sparkle[6]?12'hffd:12'h8ab;
    end
    if(!env[25])begin
      if(d>=summit)base=night?12'h548:sunset?12'ha67:12'h69a;
      if(d>=ridge)base=night?12'h335:sunset?12'h755:12'h477;
      if(d>=forest)base=night?12'h123:sunset?12'h433:12'h254;
      if(d>=1185)base=night?12'h234:sunset?12'h854:12'h574;
      if(d>=1195)base=night?12'h112:12'h133;
    end
    bank_color=base;
    if(d>=1200 && !env[26])begin
       bank_color=water;
       if((wphase[6:3]==0 && d[3:1]==0) || (flow[7:5]==1 && d[4:0]==10))
          bank_color=foam;
       if(reflection<24+{1'b0,flow[5:0]} && (d[3:0]==0 || (d[2:1]==1 && flow[6])))
          bank_color=glimmer;
       if(d>=shore-4)bank_color=reed_color;
       if(d>=shore)bank_color=beach;
    end
    final_bg=bank_color;
    if(!env[27])begin
       if(d>=pole && reed[4:0]<2)final_bg=beach;
       if(d>=pole && d<pole+13 && (reed[4:0]<4 || reed[4:0]>29))
          final_bg=reed[4:0]<4?12'h742:12'hc83;
       if(d>=blade && reed[3:0]<3 && reed[4])final_bg=reed_color;
       if(d>=blade+9 && ((c[4:0]-d[5:2])&31)<3)final_bg=beach;
       if(d>1384+{2'b0,seed})begin
          final_bg=key[2]?beach:turf;
          if(sy<12 && (lx==8 || lx==9 || rx==1))final_bg=reed_color;
          if(key[2:0]==5 && sy<4 && sx<3)final_bg=sunset?12'hc95:12'hac6;
       end
       if((night || sunset) && d>1130 && d<1410 && glint<2 && drift<2 && sparkle[7])final_bg=12'hfd6;
    end
    if(env[31])begin
       if(xi<200)final_bg=(xi[0]^yj[0])?12'hfff:0;
       else if(xi<400)final_bg=xi[3:0]==3 || yj[3:0]==4?12'h0f9:12'h124;
       else if(xi<600)final_bg={xi[7:4],yj[7:4],dith2,1'b1};
       else final_bg=xi*13+yj*337+(xi^yj);
    end
    if(env[30])final_bg=env[27:16];
 end
 always @(posedge clk)begin
   if(reset)begin v1<=0;v2<=0;valid<=0;end
   else if(ce)begin
     v1<=feed;v2<=v1;valid<=v2;
     terrain<=heights[u];cloud<=clouds[wind];a<=u;b<=v;i<=x;j<=y;
     over1<=overlay;over2<=over1;
     dith<={x[0]^y[0],y[0],x[1]^y[1]};dith2<=dith;
     c<=a;d<=b;xi<=i;yj<=j;radius<=r1+r2;
     summit<=1195-terrain[31:24];ridge<=1195-terrain[23:16];forest<=1191-terrain[15:8];
     cloudtop<=1136-cloud[17:9];cloudbase<=1136-cloud[8:0];
     shore<=1370-terrain[7:0];flow<=ripple;
     reed<=grass_u;seed<={a[7:5]^a[10:8],a[11:9]^3'd6};
     blade<=1362-terrain[7:0]-{a[6:4],2'b0};
     sparkle<=a[11:4]+b[11:5]+time_q[9:2];
     color<=over2[12]?over2[11:0]:final_bg;
   end
 end
endmodule
