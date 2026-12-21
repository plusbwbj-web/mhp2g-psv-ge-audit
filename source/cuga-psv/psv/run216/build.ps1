param([Parameter(Mandatory)][string]$SDK,[string]$Deps,[string]$BuildDir="./build",[string]$Version="1.20",[string]$AppVersion="01.20",[switch]$SkipDeploy)
$ErrorActionPreference="Stop"
if(!$SkipDeploy -or $Version -ne "2.16R" -or [IO.Path]::GetFullPath($BuildDir) -ne "C:\Users\24879\Documents\Codex\2026-12-18\psv-psv\work\cuga-psv\psv\ar7\b216"){throw "private only"}
$env:FP_LINK="1"
$env:VITASDK=(Resolve-Path $SDK).Path
$env:Path="$env:VITASDK\bin;$env:Path"
if(!$Deps){$Deps="$env:VITASDK\arm-vita-eabi"}
$Deps=(Resolve-Path $Deps).Path
$lab=(Resolve-Path (Join-Path "C:\Users\24879\Documents\Codex\2026-12-18\psv-psv\outputs\BridgeCheck" "..\BridgeLab")).Path
$outputs=(Resolve-Path (Join-Path "C:\Users\24879\Documents\Codex\2026-12-18\psv-psv\outputs\BridgeCheck" "..")).Path
$cuga=(Resolve-Path "C:\Users\24879\Documents\Codex\2026-12-18\psv-psv\work\cuga-full").Path
$psvhost=(Resolve-Path "C:\Users\24879\Documents\Codex\2026-12-18\psv-psv\work\cuga-psv\psv\run216").Path
$base=(New-Item -ItemType Directory -Force $BuildDir).FullName

function Invoke-ARM([string[]]$Arguments) {
    $previous=$ErrorActionPreference
    $ErrorActionPreference='Continue'
    $output=& arm-vita-eabi-g++ @Arguments 2>&1
    $code=$LASTEXITCODE
    $ErrorActionPreference=$previous
    if($code -ne 0){
        $output | ForEach-Object { Write-Host $_ }
        throw "arm-vita-eabi-g++ failed with code $code"
    }
}

$includes=@("-I$(Join-Path $lab 'include')","-I$(Join-Path $lab 'host')","-I$(Join-Path $lab 'third_party')","-I$(Join-Path $outputs 'BridgeCheck')","-I$(Join-Path $cuga 'include')","-I$(Join-Path $cuga 'profiles\mhp2g\host')","-I$psvhost","-I$(Join-Path $Deps 'include')")
$up=(Resolve-Path work/cuga-psv).Path
$includes=@("-I$up/include","-I$psvhost","-I$up/profiles/mhp2g/host")+$includes
$objects=@()

function Compile-Object([string]$Source,[string]$Object,[string[]]$Extra=@()) {
    $path=Join-Path $base $Object
    if($env:FP_LINK -eq "1" -and (Test-Path $path)){ $script:objects += $path; return }
    Invoke-ARM (@('-std=c++20','-O2','-ffp-contract=off','-ffunction-sections','-fdata-sections','-Wno-psabi') + $includes + $Extra + @('-c',$Source,'-o',$path))
    $script:objects += $path
    Write-Host "ARM OK $Object"
}

Compile-Object (Join-Path $up 'src/guest_memory.cpp') 'guest_memory.o'
Compile-Object (Join-Path $lab 'tests\perf_stubs.cpp') 'perf_stubs.o'
Compile-Object (Join-Path $lab 'tests\savedata_tests.cpp') 'savedata_tests.o' @('-DBRIDGE_FAULT_TEST','-Dmain=bridge_test_save_main')
Compile-Object (Join-Path $lab 'tests\iso_image_tests.cpp') 'iso_image_tests.o' @('-Dmain=bridge_test_iso_main')
Compile-Object (Join-Path $lab 'tests\guest_pcm_tests.cpp') 'guest_pcm_tests.o' @('-Dmain=bridge_test_pcm_main')
Compile-Object (Join-Path $lab 'tests\interpolation_tests.cpp') 'interpolation_tests.o' @('-Dmain=bridge_test_interp_main')
Compile-Object (Join-Path $lab 'tests\ge_state_tests.cpp') 'ge_state_tests.o' @('-Dmain=bridge_test_ge_main')
Compile-Object (Join-Path $lab 'tests\texture_decode_tests.cpp') 'texture_decode_tests.o' @('-Dmain=bridge_test_texture_main')
Compile-Object (Join-Path $up 'profiles/mhp2g/host/gpu/ge_state.cpp') 'ge_state.o'
Compile-Object (Join-Path $lab 'host\gpu\texture_decode.cpp') 'texture_decode.o'
Compile-Object (Join-Path $lab 'host\gpu\frame_interpolation.cpp') 'frame_interpolation.o'
Compile-Object (Join-Path $lab 'host\gpu\frame_pacing.cpp') 'frame_pacing.o'
Compile-Object (Join-Path $lab 'host\audio\guest_pcm.cpp') 'guest_pcm.o'
Compile-Object (Join-Path $lab 'host\kernel\iso_image.cpp') 'iso_image.o'
Compile-Object (Join-Path $lab 'host\save_data\aes128.cpp') 'aes128.o'
Compile-Object (Join-Path $lab 'host\save_data\param_sfo.cpp') 'param_sfo.o'
Compile-Object (Join-Path $lab 'host\save_data\savedata_crypto.cpp') 'savedata_crypto.o'
Compile-Object (Join-Path $lab 'host\save_data\savedata_store.cpp') 'savedata_store.o'
Compile-Object (Join-Path $lab 'host\save_data\save_transfer.cpp') 'save_transfer.o' @('-DBRIDGE_FAULT_TEST')
Compile-Object (Join-Path $lab 'host\platform\file_tree.cpp') 'file_tree.o'
Compile-Object (Join-Path $lab 'host\platform\utf8_path.cpp') 'utf8_path.o'
Compile-Object (Join-Path $lab 'third_party\tiny_aes\aes.c') 'aes.o' @('-x','c++')
Compile-Object (Join-Path $psvhost 'main.cpp') 'main.o'
Compile-Object (Join-Path "C:\Users\24879\Documents\Codex\2026-12-18\psv-psv\outputs\BridgeCheck" 'gxm_probe.cpp') 'gxm_probe.o'
Compile-Object (Join-Path "C:\Users\24879\Documents\Codex\2026-12-18\psv-psv\outputs\BridgeCheck" 'triangles.cpp') 'triangles.o'

foreach($unit in 'decoder','deflate','elf32','interpreter','nid_registry','program_analysis','runtime','sha256'){
    if($unit -eq "runtime"){Compile-Object "$up/psv/runtime_psv.cpp" "runtime.o"}else{Compile-Object "$up/src/$unit.cpp" "$unit.o"}
}
Compile-Object (Join-Path "C:\Users\24879\Documents\Codex\2026-12-18\psv-psv\outputs\BridgeCheck" 'dispatch.cpp') 'dispatch.o'
Compile-Object "C:\Users\24879\Documents\Codex\2026-12-18\psv-psv\work\port\entry.cpp" 'entry.o'

# MHP2G boot host. Imports come from the generated registry; the 67 main AOT
# units are deliberately stubbed so the runtime's interpreter executes them.
Compile-Object (Join-Path $cuga 'profiles\mhp2g\host\kernel\kernel.cpp') 'cuga_kernel.o'
Compile-Object (Join-Path $cuga 'profiles\mhp2g\host\hle\hle_common.cpp') 'cuga_hle_common.o' @('-include',(Join-Path $psvhost 'compat.hpp'))
Compile-Object (Join-Path $cuga 'profiles\mhp2g\host\hle\hle_threadman.cpp') 'cuga_hle_threadman.o' @('-include',(Join-Path $psvhost 'compat.hpp'))
Compile-Object (Join-Path $cuga 'profiles\mhp2g\host\hle\hle_sysmem.cpp') 'cuga_hle_sysmem.o' @('-include',(Join-Path $psvhost 'compat.hpp'))
Compile-Object (Join-Path $cuga 'profiles\mhp2g\host\hle\hle_io.cpp') 'cuga_hle_io.o' @('-include',(Join-Path $psvhost 'compat.hpp'))
Compile-Object (Join-Path $psvhost 'rtc.cpp') 'cuga_hle_system.o' @('-include',(Join-Path $psvhost 'compat.hpp'))
Compile-Object (Join-Path $cuga 'profiles\mhp2g\host\hle\hle_savedata.cpp') 'cuga_hle_savedata.o' @('-include',(Join-Path $psvhost 'compat.hpp'))
Compile-Object (Join-Path $cuga 'profiles\mhp2g\host\hle\hle_font.cpp') 'cuga_hle_font.o' @('-include',(Join-Path $psvhost 'compat.hpp'))
Compile-Object (Join-Path $cuga 'profiles\mhp2g\host\fonts\game_font.cpp') 'cuga_game_font.o' @('-include',(Join-Path $psvhost 'compat.hpp'),'-I',(Join-Path $cuga 'profiles\mhp2g\third_party'))
Compile-Object (Join-Path $psvhost 'boot_font_support.cpp') 'boot_font_support.o'
Compile-Object (Join-Path $psvhost 'host_stubs.cpp') 'boot_host_stubs.o'
Compile-Object (Join-Path $psvhost 'nid_table.cpp') 'boot_nid_table.o'
Compile-Object "$up/psv/static_aot.cpp" 'static_aot.o'
Compile-Object (Join-Path $psvhost 'psv_media.cpp') 'boot_media.o'
Compile-Object (Join-Path $psvhost 'boot_probe.cpp') 'boot_probe.o'
Compile-Object "$up/psv/private/imports.cpp" 'import_registry.o'
Compile-Object (Join-Path $cuga 'profiles/mhp2g/host/audio/sas_core.cpp') 'sas_core.o'
Compile-Object (Join-Path $psvhost 'atrac_pcm.cpp') 'atrac_pcm.o' @('-include',(Join-Path $psvhost 'compat.hpp'))
if($env:FP_COMPILE -eq '1'){return}
$pcm=(Resolve-Path (Join-Path $up '../pcgame/62d40c01.pcm')).Path
Push-Location $base
try {
    & arm-vita-eabi-g++ @objects "@$up/psv/private-off/libs.rsp" "-L$Deps/lib" "-Wl,-q,-z,nocopyreloc,--gc-sections" -o bridge.elf -lvita2d -lpng -ljpeg -lz -lm -lSceAudio_stub -lSceDisplay_stub -lSceGxm_stub -lSceSysmodule_stub -lSceCtrl_stub -lScePgf_stub -lScePvf_stub -lSceCommonDialog_stub -lSceAppMgr_stub -lSceAppUtil_stub -lSceIofilemgr_stub -lScePower_stub -lSceKernelThreadMgr_stub
    if($LASTEXITCODE -ne 0){throw "Link failed with code $LASTEXITCODE"}
    & arm-vita-eabi-strip -g bridge.elf
    if($LASTEXITCODE -ne 0){throw "strip failed"}
    $relocs=arm-vita-eabi-readelf -r bridge.elf | Select-String 'R_ARM_THM_MOV'
    if(!$relocs){throw "Missing ARM Thumb relocations; rebuild with -Wl,-q"}
    & vita-elf-create bridge.elf bridge.velf
    if($LASTEXITCODE -ne 0){throw "vita-elf-create failed"}
    $elf=[IO.File]::ReadAllBytes((Resolve-Path bridge.velf).Path)
    $bytes=0
    $count=[BitConverter]::ToUInt16($elf,44)
    $offset=[BitConverter]::ToUInt32($elf,28)
    $entry=[BitConverter]::ToUInt16($elf,42)
    for($i=0;$i -lt $count;$i++){
        $reloc=$offset+$i*$entry
        if([BitConverter]::ToUInt32($elf,$reloc) -eq 0x60000000){$bytes+=[BitConverter]::ToUInt32($elf,$reloc+16)}
    }
    if($bytes -lt 1024){throw "Vita relocation table missing or unexpectedly small"}
    Write-Host "Vita relocation bytes: $bytes"
    & vita-make-fself -s -c bridge.velf eboot.bin
    if($LASTEXITCODE -ne 0){throw "vita-make-fself failed"}
    & vita-mksfoex -s TITLE_ID=BRCG00001 -s APP_VER=$AppVersion "Bridge Check" param.sfo
    if($LASTEXITCODE -ne 0){throw "vita-mksfoex failed"}
    Copy-Item (Join-Path $lab 'LICENSE') LICENSE -Force
    $vpk="BridgeCheck-$Version.vpk"
    & vita-pack-vpk -s param.sfo -b eboot.bin -a LICENSE=LICENSE -a "$pcm=62d40c01.pcm" $vpk
    if($LASTEXITCODE -ne 0){throw "vita-pack-vpk failed"}
    Get-FileHash $vpk
} finally {Pop-Location}


