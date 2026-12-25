# From exp21_r1. Keep accepted outputs in their stage/version directories.
set_param general.maxThreads 6
set tag [lindex $argv 0]
if {![regexp {^r12[a-z0-9]+$} $tag]} {error "use a unique R12 run id"}
set out [file normalize out/$tag]
if {[file exists $out]} {error "run id already exists"}
file mkdir $out
create_project -in_memory -part xc7a100tcsg324-1
set_property board_part digilentinc.com:nexys-a7-100t:part0:1.2 [current_project]
read_ip out/ip/h1.srcs/sources_1/ip/mig_h1/mig_h1.xci
if {[get_property PART [current_project]] ne "xc7a100tcsg324-1"} {error "part"}
# Recreate the generated MIG products locally from the checked-in XCI and PRJ.
set mig [get_ips mig_h1]
generate_target all $mig
if {![llength [get_files -quiet -all *mig_h1.dcp]]} { synth_ip $mig }
set_property XPM_LIBRARIES {XPM_CDC XPM_FIFO XPM_MEMORY} [current_project]
set high [lindex $argv 1]
if {$high ni {0 1}} {error "mode 0 or 1"}
read_verilog [glob rtl/*.v boot/*.v]
read_verilog -sv [glob rtl/*.sv boot/*.sv h12/rtl/*.sv h13/rtl/*.sv]
read_xdc constraints/h1.xdc
read_xdc constraints/video.xdc
read_xdc constraints/tilt.xdc
synth_design -top h13_top -generic HIGH=$high -include_dirs [list [file normalize generated] [file normalize rtl]] -part xc7a100tcsg324-1
set prefix system_under_test/
source scripts/tilt_paths.tcl
# Only the synchronizer's asynchronous assertion input is asynchronous.
# No data path or downstream reset signal is exempted.
set syncCLR [get_pins -hier -filter {NAME =~ */sys_hold_reg*/CLR}]
if {[llength $syncCLR]!=4} {error "expect four reset synchronizer clear inputs"}
set resetSrc [get_cells {run_reg[3]}]
if {[llength $resetSrc]!=1} {error "wrong reset driver"}
set_false_path -from $resetSrc -to $syncCLR
write_checkpoint $out/synth.dcp
report_utilization -file $out/synth_util.rpt
# Add 50 ps of implementation-only guardband to the three intra-clock
# groups that had less than 25 ps hold slack in R6. No CDC exception,
# generated clock, board clock, MIG IP setting or setup margin is changed.
set guarded [get_clocks {sys_raw px_raw clk_pll_i}]
if {[llength $guarded]!=3} {error "clock guard targets"}
foreach c $guarded {set_clock_uncertainty -hold -from $c -to $c 0.050}
opt_design -directive NoBramPowerOpt
place_design
phys_opt_design -directive ExploreWithHoldFix
route_design -directive Explore
report_timing_summary -delay_type min_max -max_paths 5 -file $out/guarded.rpt
# Also measure against the original timing budget, as in R6.
foreach c $guarded {set_clock_uncertainty -hold -from $c -to $c 0}
write_checkpoint $out/routed.dcp
report_route_status -file $out/route.rpt
report_utilization -file $out/util.rpt
report_utilization -hierarchical -file $out/hierarchy.rpt
report_timing_summary -delay_type min_max -report_unconstrained -max_paths 10 -file $out/timing.rpt
report_drc -file $out/drc.rpt
report_cdc -details -file $out/cdc.rpt
report_clocks -file $out/clocks.rpt
report_clock_interaction -file $out/interaction.rpt
report_io -file $out/io.rpt
report_bus_skew -file $out/skew.rpt
report_exceptions -file $out/exceptions.rpt
report_timing -from [get_cells -hier -filter {NAME =~ */sys_hold_reg*}] -to [get_cells -hier -filter {NAME =~ */sys_resetn_reg}] -delay_type min_max -file $out/reset_timing.rpt
report_methodology -file $out/methodology.rpt
set f [open $out/pins.tsv w]
foreach p [lsort [get_ports]] {puts $f "$p\t[get_property PACKAGE_PIN [get_ports $p]]\t[get_property IOSTANDARD [get_ports $p]]"}
close $f
foreach delay {min max} {
  set slack [get_property SLACK [get_timing_paths -delay_type $delay -max_paths 1]]
  if {$slack eq "" || $slack < 0} {error "timing $delay $slack"}
}
if {[get_property IOSTANDARD [get_ports sys_clk_i]] ne "LVCMOS33"} {error "E3 standard"}
if {[llength [get_drc_violations -quiet -filter {SEVERITY == "Error" || SEVERITY == "Critical Warning"}]]} {error "DRC"}
set cr [open $out/cdc.rpt r]
set findings [read $cr]
close $cr
if {[regexp {CDC-[0-9]+[ \t]+Critical} $findings]} {error "Critical CDC"}
write_bitstream $out/candidate.bit
puts "R12 build complete $out"
close_project
