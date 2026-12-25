# Only the first synchronizer D is asynchronous. Verify each endpoint.
foreach {port tail} {BTNU {button[0].filter/ff_reg[0]} BTNR {button[1].filter/ff_reg[0]} BTND {button[2].filter/ff_reg[0]} SW2 {button[3].filter/ff_reg[0]} ACL_MISO {sensor/spi/miso_ff_reg[0]}} {
    set pin [get_pins -quiet ${prefix}motion/$tail/D]
    if {[llength $pin]!=1} {error "missing synchronizer $tail"}
    set_false_path -from [get_ports $port] -to $pin
}
