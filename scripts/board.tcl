# Volatile JTAG only. No cfgmem, erase, program-Flash or register commands.
set root [file normalize .]
lassign $argv tag run py
set golden $root/rollback/r9f.bit
if {![regexp {^r12[a-z0-9]+$} $tag] || ![regexp {^test[0-9]+$} $run]} {error "bad name"}
set bit $root/out/$tag/candidate.bit
set dst $root/out/$tag/$run
foreach path [list $dst ${dst}_boot ${dst}_boot.log ${dst}_boot.closed] {
    if {[file exists $path]} {error "already attempted"}
}
exec -- $py -E -B scripts/check.py $tag --preflight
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

set bad [catch {
    set flag [expr {$run eq "test2" ? "skip" : "normal"}]
    exec -- $py -E -u -B scripts/entrance.py ${dst}_boot $flag > ${dst}_boot.log 2>@1 &
    load_sram $bit
    for {set i 0} {$i<650 && ![file exists ${dst}_boot.closed]} {incr i} {after 100}
    if {![file exists ${dst}_boot.closed]} {error "Boot listener still active"}
     set monitor [open ${dst}_boot.closed r]
     set boot_result [read $monitor]
     close $monitor
     if {$boot_result ne "pass"} {error "USB startup check failed. See ${dst}_boot.log"}
    puts [exec -- $py -E -u -B scripts/observe.py $dst 2>@1]
} msg]
if {$bad} {
    puts "R12 STOP $msg"
    puts "Restoring R9f"
    load_sram $golden
}
close_hw_target
disconnect_hw_server
close_hw_manager
if {$bad} {exit 1}
exit
