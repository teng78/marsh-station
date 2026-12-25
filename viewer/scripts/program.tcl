set root [file normalize [file join [file dirname [info script]] ..]]
set mode R12
set actual [file normalize $root/../out/r12b/candidate.bit]
if {![file isfile $actual]} {error "Missing bit file"}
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
if {![catch {list_property_value PARAM.FREQUENCY [current_hw_target]} available]} {puts "Clock choices $available"}
if {$old_frequency > 2000000} {
    if {[catch {set_property PARAM.FREQUENCY 2000000 [current_hw_target]} msg]} {error "Could not set JTAG $msg"}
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
set rc [catch {
  if {[llength $argv]} {
     set dst [file normalize [file join $root session_[clock seconds]]]
     exec -- [lindex $argv 0] -E -u -B $root/../scripts/entrance.py $dst normal > $dst.log 2>@1 &
  }
  load_sram $actual
  if {[llength $argv]} {
     for {set i 0} {$i<250 && ![file exists $dst.closed]} {incr i} {after 100}
     if {![file exists $dst.closed]} {error "USB startup monitor. Check $dst.log"}
     set monitor [open $dst.closed r]
     set boot_result [read $monitor]
     close $monitor
     if {$boot_result ne "pass"} {error "USB startup check failed. See $dst.log"}
  }
  puts "PASS SRAM $mode"
} msg]
close_hw_target
disconnect_hw_server
close_hw_manager
if {$rc} {puts "STOP $msg";exit 1}
exit
