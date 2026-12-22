$ErrorActionPreference='Stop'
$Root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..\..')).Path
$env:VITASDK=Join-Path $Root 'work\vitasdk'
$env:Path="$env:VITASDK\bin;$env:Path"
Push-Location $PSScriptRoot
try {
& arm-vita-eabi-gcc -Os main.c "-I$Root\work\libs\include" "-L$Root\work\libs\lib" -o shaccgxm.elf -lvita2d -lpng -ljpeg -lz -lm -lSceDisplay_stub -lSceGxm_stub -lSceShaccCg_stub -lSceSysmodule_stub -lSceIofilemgr_stub -lSceAppMgr_stub -lSceCommonDialog_stub -lSceAppUtil_stub -lScePower_stub -lSceKernelThreadMgr_stub '-Wl,-q,-z,nocopyreloc,--gc-sections'
if($LASTEXITCODE){throw 'elf'}
& vita-elf-create shaccgxm.elf shaccgxm.velf
if($LASTEXITCODE){throw 'velf'}
& vita-make-fself -s -c shaccgxm.velf eboot.bin
if($LASTEXITCODE){throw 'self'}
& vita-mksfoex -s TITLE_ID=SHAD00001 -s APP_VER=01.00 "Shacc GXM Test" param.sfo
if($LASTEXITCODE){throw 'sfo'}
& vita-pack-vpk -s param.sfo -b eboot.bin shaccgxm.vpk
if($LASTEXITCODE){throw 'vpk'}
Get-FileHash eboot.bin,shaccgxm.vpk | Select-Object Path,Hash | Format-List
}finally{Pop-Location}
