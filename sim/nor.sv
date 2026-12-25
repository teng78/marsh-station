`timescale 1ns/1ps
// Independent bus monitor and model. Only four physical sectors are mapped.
module nor_model(input cs,sck,mosi,output reg so=1);
 reg [7:0] mem[0:262143];
 reg [7:0] bufpage[0:255];
 reg [7:0] cmd,val,sr=0,cr=2,bank=0,dyb=255,ppb=255;
 reg [23:0] id=24'h012018;
 reg [31:0] address;
 integer n=0,i,j,base,tx,ops=0,enables=0,erases=0,programs=0,reads=0;
 integer cut=-1,busy_reads=0,error_bits=0;
 reg no_wel=0,stuck=0,partial=0,bad_erase=0,allowed=0;
 reg [3:0] touched=0;
 time last_edge,last_cs;
 initial begin for(i=0;i<262144;i++)mem[i]=255;last_cs=0;end
 always @(negedge cs)begin
   n=0;cmd=0;address=0;tx=0;
   if(sck!==0 || ($time-last_cs<100 && $time>2000))$fatal(1,"CS lead");
   last_edge=$time;
 end
 always @(posedge sck)if(!cs)begin
   if(n>0 && $time-last_edge!=100)$fatal(1,"low time %t",$time-last_edge);
   last_edge=$time;
   if(n<8)cmd={cmd[6:0],mosi};
   else if(n<32 || ((cmd=='he0 || cmd=='he2 || cmd=='h5a) && n<40))
      address={address[30:0],mosi};
   else if(cmd==2)begin
      if(n>=2080)$fatal(1,"page wrap");
      bufpage[(n-32)/8][7-(n%8)]=mosi;
   end
   n++;
 end
 always @(negedge sck)if(!cs)begin
    if($time-last_edge!=100)$fatal(1,"high time");
    last_edge=$time;
    val=0;
    case(cmd)
      'h05:val=sr;
      'h35:val=cr;
      'h16:val=bank;
      'h9f:case((n-8)/8)
          0:val=id[23:16];1:val=id[15:8];2:val=id[7:0];3:val='h4d;4:val=1;5:val='h80;
          6,7:val='h30;16:val="Q";17:val="R";18:val="Y";39:val=24;42:val=8;44:val=2;
          default:val=0;
      endcase
      'he0:val=dyb;
      'he2:val=ppb;
      'h03:if(n>=32 && n<2080)begin
          if(address<32'hfa0000 || address>=32'hfe0000)$fatal(1,"invalid read %h",address);
          val=mem[address-'hfa0000+(n-32)/8];
      end
      default:val=0;
    endcase
    so=val[7-n%8];
 end
 always @(posedge cs)if(n>=8)begin
    last_cs=$time;
    if(sck!==0)$fatal(1,"SCK end");
    case(cmd)
     'h9f,'h16,'h35,'h5a: ;
     'he0,'he2:if(address<'hfa0000 || address>='hfe0000 || address[15:0])$fatal(1,"protect address");
     'h03:reads++;
     'h05:if(busy_reads && !stuck)begin
         busy_reads--;if(!busy_reads)sr=error_bits;
     end
     6:begin
        if(!allowed || n!=8 || sr!=0)$fatal(1,"illegal WREN");
        enables++;
        if(!no_wel)sr=2;
     end
     2,'hd8:begin
        if(!allowed || sr!=2 || address<'hfa0000 || address>='hfe0000 ||
          address[7:0]!=0 || (cmd==2 && n!=2080) || (cmd=='hd8 && (n!=32 || address[15:0]!=0)))$fatal(1,"scope/length %h %h %d",cmd,address,n);
        ops++;base=address-'hfa0000;touched[base/65536]=1;
        $display("NOR %h %06h n=%d",cmd,address,n);
        if(cmd==2)begin
           programs++;
           for(j=0;j<256;j++)if(!partial || j<123)mem[base+j]=mem[base+j]&bufpage[j];
        end else begin
           erases++;
           for(j=0;j<65536;j++)mem[base+j]=255;
           if(bad_erase)mem[base+7]=0;
        end
        sr=1;busy_reads=2;
     end
     default:$fatal(1,"opcode outside allow list %h",cmd);
    endcase
 end
endmodule
