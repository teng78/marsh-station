$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
function Invoke-CheckedTool([string]$program,[string[]]$parameters) {
    Write-Host "Starting $program $parameters"
    & $program @parameters
    if ($LASTEXITCODE -ne 0) {throw "$program $parameters failed ($LASTEXITCODE)"}
}
foreach ($s in @('desk9_rv','desk9','spi9','rv_test')) {
    Invoke-CheckedTool 'wsl.exe' @('-e','bash',"scripts/$s.sh")
    if ($s -eq 'desk9') {
        $log=& python -B scripts/desk9_preview.py
        if($LASTEXITCODE -ne 0){throw 'preview'}
        $log | Set-Content -Encoding ascii outputs/desk9/preview.txt
        Write-Host $log
    }
}
foreach ($s in @('rv_verify','memory','check8','boot9_verify','mem9')) {
    Invoke-CheckedTool 'python.exe' @('-B', "scripts/$s.py")
}
$log=& powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/raster9.ps1 --strict-aux out/reference out/viz out/rv out/desk9
if ($LASTEXITCODE -ne 0) {throw "raster9 $log"}
$log | Set-Content -Encoding ascii outputs/raster9.txt
Write-Host $log
Write-Host "PASS R12 regression"
