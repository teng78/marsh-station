$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath (Join-Path $PSScriptRoot '..')
[void][IO.Directory]::CreateDirectory((Join-Path (Get-Location) 'out'))
$resources = foreach($name in 'az','el','ridges','clouds','glow','ramp','field_font'){
    "/resource:rtl\$name.hex,$name.hex"
}
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /utf8output /codepage:65001 /optimize+ /target:exe /platform:x64 /out:out\RasterTest9.exe @resources /resource:rtl\palette.hex,r9_palette.hex /resource:generated\atlas.bin,atlas.bin viewer\pc\Raster9.cs viewer\pc\RasterTest9.cs
if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
$paths = if($args.Length -eq 0){'out\reference','out\viz'}else{$args}
& .\out\RasterTest9.exe @paths
exit $LASTEXITCODE
