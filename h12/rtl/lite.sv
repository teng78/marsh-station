`timescale 1ns/1ps
`include "h1_map.vh"
// AXI4-Lite test peripheral. AW and W are buffered independently.
// B13 timer and GPIO LED offsets retained. A bad access never writes.
module lite_regs(
    input wire video_ready,output wire io_wr, output wire [31:0] io_addr,io_data,output wire [3:0] io_mask,
    input wire [31:0] io_read,
    input wire clk,resetn,calibrated, input wire [31:0] pc,
    input wire [31:0] awaddr,wdata,araddr,input wire [3:0] wstrb,
    input wire awvalid,wvalid,arvalid,bready,rready,
    output wire awready,wready,arready,
    output reg bvalid,rvalid,output reg [1:0] bresp,rresp,output reg [31:0] rdata,
    output reg [31:0] led_word,cycles
);
    reg have_aw,have_w;
    reg [31:0] wa,wd,ms;
    reg [3:0] ws;
    reg [15:0] div;
    assign awready=resetn && !have_aw && !bvalid;
    assign wready=resetn && !have_w && !bvalid;
    assign arready=resetn && !rvalid;
    wire permit=video_ready || !(wa[31:13]==19'h00100 || wa==32'h400010);
    assign io_wr=have_aw && have_w && permit;
    assign io_addr=io_wr?wa:araddr;
    assign io_data=wd;
    assign io_mask=ws;
    integer j;
    always @(posedge clk) begin
        if(!resetn)begin
            have_aw<=0; have_w<=0; bvalid<=0;rvalid<=0; bresp<=0;rresp<=0;rdata<=0;
            led_word<=0;cycles<=0;ms<=0;div<=0;
        end else begin
            cycles<=cycles+1;
            if(div==49999)begin ms<=ms+1;div<=0;end else div<=div+1;
            if(bready && bvalid)bvalid<=0;
            if(rready && rvalid)rvalid<=0;
            if(awready && awvalid)begin have_aw<=1;wa<=awaddr;end
            if(wready && wvalid)begin have_w<=1;wd<=wdata;ws<=wstrb;end
            if(io_wr)begin
                have_aw<=0;have_w<=0;bvalid<=1;bresp<=0;
                case(wa)
                  `H1_GPIO_BASE+8:for(j=0;j<4;j=j+1)if(ws[j])led_word[8*j+:8]<=wd[8*j+:8];
                  `H1_GPIO_BASE,`H1_MEMCTL_BASE,`H1_TIMER_BASE:bresp<=2'b10;
                  default:if(wa[31:12]!=20'h00500 && wa[31:12]!=20'h00802 && wa[31:12]!=20'h00300 && wa[31:12]!=20'h00600 && wa!=32'h400010 && wa!=32'h40000c && wa[31:13]!=19'h00100 && wa[31:12]!=20'h00700)bresp<=2'b11;
                endcase
            end
            if(arready && arvalid)begin
                rvalid<=1;rresp<=0;
                case(araddr)
                  `H1_GPIO_BASE:rdata<=ms;
                  `H1_GPIO_BASE+8:rdata<=led_word;
                  `H1_MEMCTL_BASE:rdata<={31'd0,calibrated};
                  `H1_MEMCTL_BASE+4:rdata<=pc;
                  `H1_TIMER_BASE:rdata<=cycles;
                  default:if(araddr[31:12]==20'h00500 || araddr[31:12]==20'h00802 || araddr[31:12]==20'h00300 || araddr[31:12]==20'h00600 || araddr==32'h400010 || araddr==32'h400014 || araddr[31:12]==20'h00700)rdata<=io_read;else begin rdata<=0;rresp<=2'b11;end
                endcase
            end
        end
    end
endmodule
