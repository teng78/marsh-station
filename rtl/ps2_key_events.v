`timescale 1ns/1ps
// Set 2 bytes from a synchronous PS/2 receiver. No pin sampling here.
module ps2_key_events #(
    parameter integer PREFIX_TIMEOUT = 500000 // 10 ms at 50 MHz, minimum 2
) (
    input  wire         clk,
    input  wire         reset,
    input  wire         mode_change,
    input  wire         scan_valid,
    input  wire [7:0]   scan_code,
    input  wire         scan_error,
    output wire         event_valid,
    input  wire         event_ready,
    output wire         event_down,
    output wire [8:0]   event_key,
    output reg  [511:0] held,
    output reg          overflow,
    output reg          protocol_error
);
    wire clear = reset || mode_change;
    reg extended, releasing;
    reg [2:0] pause_index;
    reg [$clog2(PREFIX_TIMEOUT)-1:0] idle_ticks;
    wire partial = extended || releasing || (pause_index != 0);
    wire expired = partial && !scan_valid && (idle_ticks == PREFIX_TIMEOUT - 1);

    // Consume Pause without creating spurious Ctrl and NumLock events.
    function [7:0] pause_byte;
        input [2:0] index;
        begin
            case (index)
                1, 5: pause_byte = 8'h14;
                2, 7: pause_byte = 8'h77;
                3:    pause_byte = 8'he1;
                default: pause_byte = 8'hf0; // 4 and 6
            endcase
        end
    endfunction

    wire e0 = scan_code == 8'he0;
    wire e1 = scan_code == 8'he1;
    wire f0 = scan_code == 8'hf0;
    wire response = scan_code == 8'haa || scan_code == 8'hfa || scan_code == 8'hee;
    wire invalid_byte = scan_code == 8'h00 || scan_code == 8'hff ||
                        scan_code == 8'hfc || scan_code == 8'hfd || scan_code == 8'hfe;
    wire malformed = pause_index != 0 ? scan_code != pause_byte(pause_index) :
                     invalid_byte || (partial && (e0 || e1 || response)) || (releasing && f0);
    wire fault = scan_error || expired || (scan_valid && malformed);
    wire fake_shift = extended && scan_code == 8'h12;
    wire complete = scan_valid && !fault && pause_index == 0 && !e0 && !e1 &&
                    !f0 && !response && !fake_shift;

    always @(posedge clk) begin
        if (clear || fault || scan_valid || !partial)
            idle_ticks <= 0;
        else
            idle_ticks <= idle_ticks + 1'b1;

        if (clear)
            protocol_error <= 0;
        else if (fault)
            protocol_error <= 1;

        if (clear || fault) begin
            extended <= 0;
            releasing <= 0;
            pause_index <= 0;
        end else if (scan_valid) begin
            if (pause_index != 0)
                pause_index <= (pause_index == 7) ? 0 : pause_index + 1'b1;
            else if (e1)
                pause_index <= 1;
            else if (e0)
                extended <= 1;
            else if (f0)
                releasing <= 1;
            else begin
                extended <= 0;
                releasing <= 0;
            end
        end
    end

    // A new make on a held key and an orphan break are both no-ops.
    wire [8:0] key = {extended, scan_code};
    wire down = !releasing;
    wire transition = complete && (held[key] != down);
    always @(posedge clk) begin
        if (clear)
            held <= 0;
        else if (transition)
            held[key] <= down;
    end

    // The receiver cannot stall. Continue tracking held even if an event
    // is dropped. Allow a concurrent pop and push when the queue is full.
    reg [9:0] fifo [0:7];
    reg [2:0] rd, wr;
    reg [3:0] used;
    assign event_valid = !clear && (used != 0);
    assign {event_down, event_key} = event_valid ? fifo[rd] : 10'b0;
    wire pop = event_valid && event_ready;
    wire push = !clear && transition && ((used < 8) || pop);
    always @(posedge clk) begin
        if (clear) begin
            rd <= 0;
            wr <= 0;
            used <= 0;
            overflow <= 0;
        end else begin
            if (transition && !push)
                overflow <= 1;
            if (push) begin
                fifo[wr] <= {down, key};
                wr <= wr + 1'b1;
            end
            if (pop)
                rd <= rd + 1'b1;
            case ({push, pop})
                2'b10: used <= used + 1'b1;
                2'b01: used <= used - 1'b1;
                default: used <= used;
            endcase
        end
    end
endmodule
