$ErrorActionPreference='Stop'
$d='work/cuga-psv/psv'
$p="$d/perf"
foreach($file in 'psv_media.cpp','vita_renderer.hpp'){Copy-Item "$d/fp215/$file" "$p/$file" -Force}
$env:VITASDK=(Resolve-Path 'work/vitasdk').Path
$env:Path="$env:VITASDK\bin;$env:Path"
& arm-vita-eabi-g++ -std=c++20 -O2 -ffp-contract=off -ffunction-sections -fdata-sections -Wno-psabi -Iwork/cuga-psv/include "-I$d/fp215" -Iwork/cuga-psv/profiles/mhp2g/host -Ioutputs/BridgeLab/include -Ioutputs/BridgeLab/host -Ioutputs/BridgeLab/third_party -Ioutputs/BridgeCheck -Iwork/cuga-full/include -Iwork/cuga-full/profiles/mhp2g/host -Iwork/libs/include -c "$p/measured.cpp" -o "$p/meter.o"
if($LASTEXITCODE){exit 1}
& arm-vita-eabi-size D:/psv-AR-fp/fp215/boot_media.o "$p/meter.o"
Get-FileHash "$p/meter.o"|ForEach-Object Hash
