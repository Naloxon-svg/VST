param(
  [Parameter(Mandatory = $true)]
  [ValidateScript({ Test-Path $_ -PathType Container })]
  [string]$PluginBundle
)

$bundle = Get-Item -LiteralPath $PluginBundle
if ($bundle.Extension -ne ".vst3") {
  throw "Expected a .vst3 bundle directory."
}

$module = Get-ChildItem -LiteralPath $bundle.FullName -Recurse -File |
  Where-Object { $_.Name -eq "Hybrid Analog Drum Machine.vst3" -or
    $_.Extension -eq ".vst3" } |
  Select-Object -First 1
if ($null -eq $module) {
  throw "The selected folder does not contain the built VST3 module."
}

$destinationRoot = Join-Path $env:ProgramFiles "Common Files\VST3"
$destination = Join-Path $destinationRoot $bundle.Name
if (Test-Path -LiteralPath $destination) {
  throw "A bundle already exists at $destination. Remove or back it up before installing."
}

New-Item -ItemType Directory -Path $destinationRoot -Force | Out-Null
Copy-Item -LiteralPath $bundle.FullName -Destination $destination -Recurse
Write-Host "Installed to $destination"
