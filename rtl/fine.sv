`timescale 1ns/1ps
// Scalar light (not palette codes) at four adjacent lattice points.
// One write pair from C per transaction. Four parity banks provide four
// reads every clock, with clamped addressing at the right and bottom.
module fine_shade(input clk,reset,init,load,input [31:0] data,
 input [14:0] tx,ty,input [9:0] x,y,input [8:0] style,
 output reg [11:0] field,star,
 input [5:0] capture_row,capture_col,output reg [15:0] pair_q,output plane_wet);
 reg wet;
 reg [5:0] col,line_n;
 reg signed [15:0] tail;
 (* ram_style="distributed" *) reg [31:0] above[0:47];
 wire [31:0] up=above[col];
 wire [10:0] addr={line_n[5:1],col};
 (* ram_style="block" *) reg [7:0] a[0:2047],b[0:2047],c[0:2047],d[0:2047];
 // Second, read-only port on the four lighting banks. No shadow framebuffer.
 wire [10:0] pair_idx={capture_row[5:1],capture_col};
 assign plane_wet=wet;
 always @(posedge clk)begin
    pair_q<=capture_row[0]?{d[pair_idx],c[pair_idx]}:{b[pair_idx],a[pair_idx]};
 end
 function automatic [7:0] light(input signed [15:0] h,l,u);
   integer k;
   begin
     k=80+((h+4*(h-l)+3*(h-u))>>>3);
     light=k<0?0:k>255?255:k[7:0];
   end
 endfunction
 wire [7:0] first=wet?light(data[15:0],col==0?data[15:0]:tail,line_n==0?data[15:0]:up[15:0]):data[7:0];
 wire [7:0] second=wet?light(data[31:16],data[15:0],line_n==0?data[31:16]:up[31:16]):data[23:16];
 always @(posedge clk)begin
    if(reset || init)begin wet<=!reset && data[0];col<=0;line_n<=0;end
    else if(load && line_n<48)begin
      tail<=data[31:16];above[col]<=data;
      if(line_n[0])begin c[addr]<=first;d[addr]<=second;end
      else begin a[addr]<=first;b[addr]<=second;end
      if(col==47)begin col<=0;line_n<=line_n+1'b1;end
      else col<=col+1'b1;
    end
 end
 wire [6:0] u=tx[14:8]>95?95:tx[14:8];
 wire [5:0] v=ty[14:8]>47?47:ty[13:8];
 wire [5:0] ex=u[6:1]+(u[0] && u<95),ox=u[6:1];
 wire [4:0] ey=v[5:1]+(v[0] && v<47),oy=v[5:1];
 reg [7:0] aa,bb,cc,dd,top,bottom,level;
 reg [4:0] wx,wy,wy1;
 function automatic [7:0] blend(input [7:0] s,t,input [4:0] w);
    reg [12:0] r;
    begin r=s*(16-w)+t*w+8;blend=r[11:4];end
 endfunction
 function automatic [3:0] threshold(input [1:0] i,j);
    threshold={i[0]^j[0],j[0],i[1]^j[1],j[1]};
 endfunction
 function automatic [3:0] quant(input [7:0] val,input [3:0] f);
    quant=val[7:4]+(val[3:0]>f);
 endfunction
 function automatic [3:0] distance2(input [3:0] pos,input half_pixel);
    integer offset;
    begin offset=pos*2-10-half_pixel;distance2=offset<0?-offset:offset;end
 endfunction
 (* rom_style="block" *) reg [23:0] ramp[0:511];
 (* rom_style="block" *) reg [11:0] glow[0:4095];
 initial begin $readmemh("rtl/ramp.hex",ramp);$readmemh("rtl/glow.hex",glow);end
 reg [23:0] rgb;
 reg [3:0] f0,f1,f2,f3;
 reg [11:0] gp,g1,g2,g3;
 always @(posedge clk)begin
    aa<=a[{ey,ex}];bb<=b[{ey,ox}];cc<=c[{oy,ex}];dd<=d[{oy,ox}];
    wx<=u==95?16:u[0]?16-tx[7:4]:tx[7:4];
    wy<=v==47?16:v[0]?16-ty[7:4]:ty[7:4];
    top<=blend(aa,bb,wx);bottom<=blend(cc,dd,wx);wy1<=wy;
    level<=blend(top,bottom,wy1);
    rgb<=ramp[{wet,level}];
    f0<=threshold(x[1:0],y[1:0]);f1<=f0;f2<=f1;f3<=f2;
    field<={quant(rgb[23:16],f3),quant(rgb[15:8],f3),quant(rgb[7:0],f3)};
    gp<={style[7:4],distance2(tx[11:8],style[0]),distance2(ty[11:8],style[1])};
    g1<=glow[gp];g2<=g1;g3<=g2;star<=g3;
 end
endmodule
