open_vcd bus.vcd
set b [get_objects /mem9_tb/bu/dut/*]
puts "BUS_SIGNALS [llength $b]"
if {[llength $b]>0} { log_vcd $b }
set c [get_objects /mem9_tb/ca/*]
puts "CACHE_SIGNALS [llength $c]"
if {[llength $c]>0} { log_vcd $c }
run 5 us
close_vcd
run all
quit
