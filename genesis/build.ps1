param([string]$Sdk = $env:GDK)
$ErrorActionPreference = "Stop"
$localPython = Join-Path $PSScriptRoot "../.local/py/python.exe"
$arguments = @((Join-Path $PSScriptRoot "build.py"))
if ($Sdk) { $arguments += @("--sdk", $Sdk) }
if (Test-Path -LiteralPath $localPython) { & $localPython @arguments }
elseif (Get-Command py -ErrorAction SilentlyContinue) { & py -3 @arguments }
else { & python @arguments }
if ($LASTEXITCODE) { throw "Build failed with exit code $LASTEXITCODE" }
