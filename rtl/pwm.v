`timescale 1ns/1ps
// The PCB supplies the pull-up. Only the output enable of a low driver toggles.
module pwm(input clk,reset,enable,input [7:0] duty,
           output AUD_PWM,output reg AUD_SD=0,output reg released=0);
 reg [7:0] carrier=0,level=128;
 always @(posedge clk) begin
    if(reset)begin
       carrier<=0;level<=128;AUD_SD<=0;released<=0;
    end else begin
       carrier<=carrier+1'b1;
       if(carrier==255)level<=duty;
       AUD_SD<=enable;
       released<=carrier<level;
    end
 end
 assign AUD_PWM=released?1'bz:1'b0;
endmodule
