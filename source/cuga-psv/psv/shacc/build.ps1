$ErrorActionPreference='Stop'
$env:VITASDK=(Resolve-Path work/vitasdk).Path
$env:Path="$env:VITASDK\bin;$env:Path"
Push-Location $PSScriptRoot
try {
& arm-vita-eabi-gcc -Os main.c -o shacc.elf -lSceShaccCg_stub -lSceSysmodule_stub -lSceIofilemgr_stub '-Wl,-q,-z,nocopyreloc,--gc-sections'
if($LASTEXITCODE){throw 'elf'}
& vita-elf-create shacc.elf shacc.velf
if($LASTEXITCODE){throw 'velf'}
& vita-make-fself -s -c shacc.velf eboot.bin
if($LASTEXITCODE){throw 'self'}
& vita-mksfoex -s TITLE_ID=SHAC00001 -s APP_VER=01.00 "Shacc Test" param.sfo
if($LASTEXITCODE){throw 'sfo'}
& vita-pack-vpk -s param.sfo -b eboot.bin shacc.vpk
if($LASTEXITCODE){throw 'vpk'}
Get-FileHash eboot.bin,shacc.vpk | Select-Object Path,Hash | Format-List
}finally{Pop-Location}
