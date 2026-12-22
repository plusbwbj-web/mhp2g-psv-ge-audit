$ErrorActionPreference='Stop'
$env:VITASDK=(Resolve-Path work/vitasdk).Path
$env:Path="$env:VITASDK\bin;$env:Path"
Push-Location $PSScriptRoot
try {
@"
.section .rodata.probe,"a",%progbits
.balign 4
.global blob
blob:
.space 83886080
.global words
words:
.rept 3120000
.word blob
.endr
"@|Set-Content -Encoding ascii fixture.s
& arm-vita-eabi-gcc -Os probe.c fixture.s '-Wl,-q,-z,nocopyreloc,--gc-sections' -o probe.elf
if($LASTEXITCODE){throw 'elf'}
& vita-elf-create probe.elf probe.velf
if($LASTEXITCODE){throw 'velf'}
& vita-make-fself -s -c probe.velf probe.self
if($LASTEXITCODE){throw 'self'}
Get-FileHash probe.self|% Hash
}finally{Pop-Location}
