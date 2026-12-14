[CmdletBinding()]
param(
    [string]$Zig='zig.exe',
    [string]$OutDir,
    [switch]$Test,
    [switch]$Probe,
    [string]$CrtPath,
    [string]$SdkPath="$env:ProgramFiles\NVIDIA Corporation\FrameViewSDK\SDK\Public_Release",
    [switch]$NoGameSource
)
$ErrorActionPreference='Stop'
$compiler=(Get-Command $Zig -ErrorAction Stop).Source
if(!$OutDir){$OutDir=Join-Path $PSScriptRoot 'bin'}
$OutDir=[IO.Path]::GetFullPath($OutDir)
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
$env:ZIG_LOCAL_CACHE_DIR=Join-Path $OutDir '.local'
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $OutDir '.global'
function Confirm-MeterBuild([string]$phase){if($LASTEXITCODE -ne 0){throw "Error during $phase ($LASTEXITCODE)"}}
Push-Location $PSScriptRoot
try{
    $opts=@('cc','-target','x86_64-windows-gnu','-std=c++17','-O2','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-Wno-deprecated-declarations','-Wall','-Wextra','-Wno-missing-field-initializers','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-s')
    $opts+='-Wno-cast-function-type-mismatch'
    $deps=@('-luser32','-lgdi32','-ladvapi32','-lpsapi','-lkernel32')
    if($Probe){
        & $compiler @opts 'probe.cpp' @deps '-o' (Join-Path $OutDir 'probe.exe')
        Confirm-MeterBuild 'probe'
    } else {
        if(!$NoGameSource){
            if(!$CrtPath -and $env:VCToolsInstallDir){$CrtPath=Join-Path $env:VCToolsInstallDir 'lib\x64'}
            if(!$CrtPath){
                $vs=Get-ChildItem -Path "$env:ProgramFiles\Microsoft Visual Studio\*\*\VC\Tools\MSVC\*\lib\x64\libcmt.lib" -ErrorAction SilentlyContinue|Sort-Object -Property FullName -Descending|Select-Object -First 1
                if($vs){$CrtPath=$vs.DirectoryName}
            }
            if(!$CrtPath){throw 'Pass -CrtPath <MSVC x64 library directory>, or use -NoGameSource.'}
            $lib=(Resolve-Path (Join-Path $CrtPath 'libcmt.lib')).Path
            $sdk=(Resolve-Path (Join-Path $SdkPath 'FvSDK_x64.lib')).Path
            $obj=Join-Path $OutDir 'nvidia.obj'
            & $compiler cc -target x86_64-windows-msvc -std=c++17 -O2 -fno-exceptions -fno-rtti -nostdlib -nostdinc -Wno-unused-command-line-argument "-I$SdkPath" -c nvidia.cpp -o $obj
            Confirm-MeterBuild 'FrameView SDK'
            # Link the real x64 MSVC stack-cookie runtime for the vendor import
            # library. Do not also bring in a second implementation of CRT startup.
            $objects=@('amdsecgs.obj','gshandler.obj','gs_cookie.obj','gs_support.obj','gs_report.obj')
            Push-Location $OutDir
            try {
                & $compiler ar x $lib @objects
                Confirm-MeterBuild 'MSVC runtime'
                # The SDK requests uuid.lib via a defaultlib directive. The
                # selected object files have no unresolved GUID references.
                & $compiler ar rcs libuuid.a
                Confirm-MeterBuild 'uuid import'
            }finally{Pop-Location}
            $opts+='-DWITH_FRAMEVIEW'
            $deps+=@($obj,$sdk,"-L$OutDir",'-lshell32','-lole32','-lversion')
            foreach($o in $objects){$deps+=(Join-Path $OutDir $o)}
        }
        if(!(Test-Path -LiteralPath 'meter.ico')){& '.\make-icon.ps1'}
        $name='性能小窗.exe'
        if($Test){
            $opts+='-DMETER_TEST'
            $name='test.exe'
        }
        $rs=Join-Path $OutDir 'app.res'
        & $compiler rc /nologo /fo $rs app.rc
        Confirm-MeterBuild 'resources'
        & $compiler @opts '-Wl,--subsystem,windows' '-municode' 'main.cpp' $rs @deps '-ldwmapi' '-lcomctl32' '-o' (Join-Path $OutDir $name)
        Confirm-MeterBuild 'application'
    }
} finally {Pop-Location}
