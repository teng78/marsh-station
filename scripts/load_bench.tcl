set tag [lindex $argv 0]
if {![regexp {^sense[0-9]+$} $tag]} {error "bench"}
set bit [file normalize out/$tag/bench.bit]
proc load_sram {bit} {
    global dev
    puts "SRAM_ONLY $bit"
    set_property PROGRAM.FILE $bit $dev
    program_hw_devices $dev
    after 750
    refresh_hw_device -update_hw_probes false $dev
    if {[get_property REGISTER.IR.BIT5_DONE $dev] ne "1"} {error "FPGA configuration failed"}
    puts "DONE $bit"
}
if {![info exists ::env(NEXYS_SERIAL)] || ![regexp {^[A-Za-z0-9]+A$} $::env(NEXYS_SERIAL)]} {
    error "Set NEXYS_SERIAL to the full JTAG target serial, including the A suffix."
}
open_hw_manager
connect_hw_server -allow_non_jtag
set targets [get_hw_targets -quiet]
if {[llength $targets]!=1 || [file tail [lindex $targets 0]] ne $::env(NEXYS_SERIAL)} {error "Wrong target"}
current_hw_target [lindex $targets 0]
set old_frequency [get_property PARAM.FREQUENCY [current_hw_target]]
puts "JTAG frequency $old_frequency"
if {$old_frequency > 2000000} {
    if {[catch {set_property PARAM.FREQUENCY 2000000 [current_hw_target]} msg]} {error "Could not lower clock $msg"}
}
puts "JTAG selected [get_property PARAM.FREQUENCY [current_hw_target]]"
open_hw_target
after 1800
set devs [get_hw_devices -quiet]
if {[llength $devs]!=1 || [lindex $devs 0] ne "xc7a100t_0"} {error "Wrong JTAG chain"}
set dev [lindex $devs 0]
current_hw_device $dev
refresh_hw_device -update_hw_probes false $dev
set_property PROBES.FILE {} $dev
set_property FULL_PROBES.FILE {} $dev

load_sram $bit
close_hw_target
disconnect_hw_server
close_hw_manager
exit
