set tag [lindex $argv 0]
if {![regexp {^sense[0-9]+$} $tag] || [file exists out/$tag]} {error "use new probe name"}
set out [file normalize out/$tag]
file mkdir $out
create_project -in_memory -part xc7a100tcsg324-1
read_verilog -sv {rtl/tilt.sv sim/diagnose9.sv}
synth_design -top diagnose9 -part xc7a100tcsg324-1
create_clock -period 10 [get_ports sys_clk_i]
foreach {p loc} {sys_clk_i E3 uart_tx D4 ACL_MISO E15 ACL_MOSI F14 ACL_SCLK F15 ACL_CSN D15} {
 set_property PACKAGE_PIN $loc [get_ports $p]
 set_property IOSTANDARD LVCMOS33 [get_ports $p]
}
if {[llength [get_ports]]!=6} {error "unexpected pins"}
set src [get_pins {spi/miso_ff_reg[0]/D}]
if {[llength $src]!=1} {error "synchronizer"}
set_false_path -from [get_ports ACL_MISO] -to $src
opt_design
place_design
route_design
report_timing_summary -file $out/timing.rpt
report_drc -file $out/drc.rpt
report_io -file $out/io.rpt
foreach side {min max} {
 if {[get_property SLACK [get_timing_paths -delay_type $side -max_paths 1]]<0} {error "probe timing"}
}
write_bitstream $out/bench.bit
close_project
