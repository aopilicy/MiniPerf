[CmdletBinding()]
param([string]$Zig='zig.exe',[switch]$ThisComputer,[string]$OutDir)
$ErrorActionPreference='Stop'
$cc=(Get-Command $Zig -ErrorAction Stop).Source
if(!$OutDir){$OutDir=Join-Path $PSScriptRoot '..\bin'}
$OutDir=[IO.Path]::GetFullPath($OutDir)
New-Item -Path $OutDir -ItemType Directory -Force | Out-Null
$env:ZIG_LOCAL_CACHE_DIR=Join-Path $OutDir '.local'
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $OutDir '.global'
$checks=@('frames-unit','present-events','game-target')
if($ThisComputer){$checks+='unit'}
foreach($test in $checks){
    $file=Join-Path $PSScriptRoot "$test.cpp"
    $out=Join-Path $OutDir "$test.exe"
    & $cc cc -target x86_64-windows-gnu -std=c++17 -O2 -fno-exceptions -fno-rtti -s $file -luser32 -lgdi32 -lpsapi -ladvapi32 -o $out
    if($LASTEXITCODE){throw "Build failed for $test"}
    & $out
    if($LASTEXITCODE){throw "Failed $test"}
}
