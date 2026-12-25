# Read-only cable and part identification. No configuration changes.
if {![info exists ::env(NEXYS_SERIAL)] || ![regexp {^[A-Za-z0-9]+A$} $::env(NEXYS_SERIAL)]} {
    error "Set NEXYS_SERIAL to the full JTAG target serial, including the A suffix."
}
open_hw_manager
for {set pass 1} {$pass<=8} {incr pass} {
  connect_hw_server -allow_non_jtag
  set targets [get_hw_targets -quiet]
  if {[llength $targets]==1 && [file tail [lindex $targets 0]] eq $::env(NEXYS_SERIAL)} {
    current_hw_target [lindex $targets 0]
    set_property PARAM.FREQUENCY 1000000 [current_hw_target]
    set ok 0
    if {![catch {open_hw_target} why]} {
        after 500
        set parts [get_hw_devices -quiet]
        puts "PROBE $pass $parts"
        if {[llength $parts]==1 && [lindex $parts 0] eq "xc7a100t_0"} {set ok 1}
        close_hw_target
    } else {puts "PROBE $pass $why"}
  } else {puts "Cables $targets";set ok 0}
  disconnect_hw_server
  if {$ok} {puts "FOUND xc7a100t_0"; close_hw_manager; exit}
  after 10000
}
close_hw_manager
exit 1
