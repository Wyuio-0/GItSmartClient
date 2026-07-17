# Generate latest.json for the download page.
# Called by publish_web.bat. Kept ASCII-only to avoid cmd/GBK codepage issues.
param(
  [Parameter(Mandatory = $true)][string]$Version,
  [Parameter(Mandatory = $true)][string]$WebRoot,
  [Parameter(Mandatory = $true)][string]$DlDir,
  [Parameter(Mandatory = $true)][string]$FileName,
  [string]$Build  = "",
  [string]$Source = ""
)
$ErrorActionPreference = "Stop"

$pkg = Join-Path $DlDir $FileName
if (-not (Test-Path $pkg)) { throw "installer not found: $pkg" }

$size  = (Get-Item $pkg).Length
$date  = (Get-Date).ToString('yyyy-MM-dd')
$notes = "Automated build and release via Jenkins (build $Build)."

$obj = [ordered]@{
  version = $Version
  file    = "downloads/$FileName"
  size    = $size
  date    = $date
  notes   = $notes
  source  = $Source
}

$json = $obj | ConvertTo-Json -Compress
$out  = Join-Path $WebRoot 'latest.json'
# UTF-8 without BOM, so browsers parse the JSON cleanly.
[System.IO.File]::WriteAllText($out, $json, (New-Object System.Text.UTF8Encoding($false)))
Write-Host "latest.json written: $out"
