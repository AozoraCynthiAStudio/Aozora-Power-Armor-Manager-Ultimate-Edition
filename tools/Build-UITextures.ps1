[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$assets = Join-Path $root 'src/as3/aozora/powerarmor/design/assets'
$output = Join-Path $root 'build/artifacts/Textures/Interface/AozoraPowerArmor'
$texconv = (Get-Command texconv -CommandType Application -ErrorAction Stop).Source
$textures = @(
    @{ File = 'frame'; Source = 'power-armor-frame.png'; Width = 1024; Height = 1536 }
    @{ File = 'watermark'; Source = 'preview-rocket-mask.png'; Width = 544; Height = 724 }
    @{ File = 'vault-mark'; Source = 'preview-vault-mask.png'; Width = 512; Height = 512 }
    @{ File = 'target-mascot'; Source = 'target-mascot.png'; Width = 512; Height = 512 }
)

$staging = Join-Path ([IO.Path]::GetTempPath()) ('apmu-textures-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $staging | Out-Null
try {
    foreach ($texture in $textures) {
        $input = Join-Path $staging ($texture.File + '.png')
        Copy-Item -LiteralPath (Join-Path $assets $texture.Source) -Destination $input
        & $texconv -nologo -y -f BC3_UNORM -m 1 -w $texture.Width -h $texture.Height -o $staging $input
        if ($LASTEXITCODE -ne 0) { throw "texconv failed for $($texture.File)" }
    }
    New-Item -ItemType Directory -Force -Path $output | Out-Null
    foreach ($texture in $textures) {
        Copy-Item -LiteralPath (Join-Path $staging ($texture.File + '.dds')) -Destination $output -Force
        # Remove artifacts written to the wrong install directory by 0.2.34/35.
        $obsolete = Join-Path $root ('build/artifacts/Interface/AozoraPowerArmor/' + $texture.File + '.dds')
        if (Test-Path -LiteralPath $obsolete) { Remove-Item -LiteralPath $obsolete }
    }
} finally {
    foreach ($texture in $textures) {
        foreach ($extension in '.png', '.dds') {
            $file = Join-Path $staging ($texture.File + $extension)
            if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
        }
    }
    Remove-Item -LiteralPath $staging
}
