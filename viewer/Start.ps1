param([switch]$PcOnly)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
if (Get-Process -Name NexysView -ErrorAction SilentlyContinue) {throw 'Close Nexys View before reloading SRAM.'}
if ((Get-FileHash -LiteralPath '../out/r12b/candidate.bit' -Algorithm SHA256).Hash -ne '1dfb5f2f360b1b4c9077033753f5709dd6713ad0fc0cfbc8ee3ec25373869a61') { throw 'Unexpected bitstream' }
$vivado = (Get-Command vivado.bat -ErrorAction Stop).Source
$log = 'sram_' + (Get-Date -Format 'yyyyMMdd_HHmmss') + '.log'
$options = @('-mode','batch','-nojournal','-log',$log,'-source','scripts/program.tcl')
if ($PcOnly) { $options += @('-tclargs',(Get-Command python.exe -ErrorAction Stop).Source) }
& $vivado @options
if ($LASTEXITCODE -ne 0 -or !(Select-String -Path $log -Pattern '^PASS SRAM R12$')) {throw "See $log"}
Start-Process -FilePath (Join-Path $PSScriptRoot 'NexysView.exe') -WorkingDirectory $PSScriptRoot -WindowStyle Normal
