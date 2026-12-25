param([string]$VivadoBin)
$ErrorActionPreference = 'Stop'
if (-not $VivadoBin) {
    $VivadoBin = Split-Path -Parent (Get-Command xvlog.bat -ErrorAction Stop).Source
}
$root = $PSScriptRoot
$sim = Join-Path $root ("out\check_mem9_" + (Get-Date -Format yyyyMMdd_HHmmss))
New-Item -ItemType Directory -Path $sim | Out-Null
Push-Location -LiteralPath $sim
try {
    & (Join-Path $VivadoBin 'xvlog.bat') --sv -i ../../generated ../../h12/rtl/fabric.sv ../../h13/rtl/cache.sv ../../sim/mem9_cache.sv ../../sim/mem9_bus.sv
    if ($LASTEXITCODE -ne 0) {throw "xvlog failed"}
    & (Join-Path $VivadoBin 'xelab.bat') mem9_tb -s memsim -debug all
    if ($LASTEXITCODE -ne 0) {throw "xelab failed"}
    & (Join-Path $VivadoBin 'xsim.bat') memsim -tclbatch ../../mem9_vcd.tcl
    if ($LASTEXITCODE -ne 0) {throw "xsim failed"}
    if (-not (Select-String -LiteralPath 'xsim.log' -SimpleMatch 'PASS MEM9 independent cache and AXI fabric scoreboards' -Quiet)) {throw "No PASS marker"}
    Write-Output "PASS  $sim"
} finally {
    Pop-Location
}
