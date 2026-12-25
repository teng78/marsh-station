param([Parameter(Mandatory=$true)][string]$Tag,[string]$Attempt='test1')
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
if ($Tag -cnotmatch '^r12[a-z0-9]+$' -or $Attempt -cnotmatch '^test[0-9]+$') { throw 'Unsafe name' }
foreach ($path in @("out/$Tag/$Attempt", "out/${Tag}_$Attempt.log", "out/$Tag/${Attempt}_boot", "out/$Tag/${Attempt}_boot.log", "out/$Tag/${Attempt}_boot.closed")) {
    if (Test-Path -LiteralPath $path) {throw 'Use a new test number'}
}
$python=(Get-Command python.exe).Source
& $python -E -B scripts/check.py $Tag --preflight
if ($LASTEXITCODE -ne 0) {throw 'Check failed'}
& vivado.bat -mode batch -nojournal -log "out/${Tag}_$Attempt.log" -source scripts/board.tcl -tclargs $Tag $Attempt $python
exit $LASTEXITCODE
