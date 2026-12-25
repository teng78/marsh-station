$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /utf8output /optimize+ /target:exe /platform:x64 /out:out\ViewerReplay6.exe /reference:System.Drawing.dll sim\ViewerReplay6.cs
if ($LASTEXITCODE) {throw 'Compilation failed'}
$cfg=Get-Content -LiteralPath 'outputs/board.json' -Raw | ConvertFrom-Json
$base="out/$($cfg.tag)"
$inputs=@("$base/$($cfg.folders.keys)/auto","$base/$($cfg.folders.mouse)/auto")
foreach ($app in 'sort','fib','hello','fire','water','stars') {
    $inputs+="$base/$($cfg.folders.labs)/$($app)_series"
}
& .\out\ViewerReplay6.exe @inputs
exit $LASTEXITCODE
