set tag [lindex $argv 0]
if {![regexp {^sense[0-9]+$} $tag] || [file exists out/$tag]} {error "use new probe name"}
set out [file normalize out/$tag]
file mkdir $out
create_project -in_memory -part xc7a100tcsg324-1
read_verilog -sv {rtl/tilt.sv sim/motion_top.sv}
read_xdc constraints/tilt.xdc
synth_design -top motion_top -part xc7a100tcsg324-1
create_clock -period 10 [get_ports sys_clk_i]
foreach {p loc} {sys_clk_i E3 BTNC N17 uart_tx D4} {
 set_property PACKAGE_PIN $loc [get_ports $p]
 set_property IOSTANDARD LVCMOS33 [get_ports $p]
}
set prefix ""
source scripts/tilt_paths.tcl
set_false_path -from [get_ports BTNC] -to [get_pins {init_reg[0]/D}]
opt_design
place_design
route_design
report_timing_summary -file $out/timing.rpt
report_drc -file $out/drc.rpt
if {[get_property SLACK [get_timing_paths -max_paths 1]]<0} {error "probe timing"}
write_bitstream $out/bench.bit
close_project
