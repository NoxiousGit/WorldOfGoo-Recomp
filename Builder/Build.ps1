param([string]$RuntimeFrom)
$ErrorActionPreference='Stop'
if($RuntimeFrom){Copy-Item -LiteralPath (Join-Path $RuntimeFrom 'builder09/runtime') -Destination (Join-Path $PSScriptRoot 'builder09') -Recurse -Force}
$taskCompiler=Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
& $taskCompiler /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 /r:System.Windows.Forms.dll /r:System.Drawing.dll ("/out:"+(Join-Path $PSScriptRoot 'builder09/WorldOfGoo-Builder-x64.exe')) (Join-Path $PSScriptRoot 'builder09/Builder.cs')
if($LASTEXITCODE){throw 'Builder compilation failed'}
& (Join-Path $PSScriptRoot 'builder09/runtime/python.exe') -B (Join-Path $PSScriptRoot 'builder09/refresh_manifest.py')
if($LASTEXITCODE){throw 'Manifest generation failed'}
