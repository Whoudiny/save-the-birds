param([string]$CommonRpf, [string]$OutputRoot = $PSScriptRoot)
$ErrorActionPreference = 'Stop'
function Get-BytesHash([byte[]]$Bytes) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($sha.ComputeHash($Bytes))).Replace('-', '') } finally { $sha.Dispose() }
}
function Read-StockBlock([IO.FileStream]$File, [long]$Offset, [int]$Packed, [int]$Expected) {
    $buf = New-Object byte[] $Packed
    $File.Position = $Offset
    $n = 0
    while ($n -lt $Packed) { $read = $File.Read($buf, $n, $Packed - $n); if ($read -eq 0) { throw 'Unexpected end of archive.' }; $n += $read }
    if ($buf[0] -ne 0x78 -or $buf[1] -ne 0xDA) { throw 'Unsupported common.rpf compression header.' }
    # Wrapped zlib stream: skip its 2-byte header and 4-byte checksum.
    $inputStream = [IO.MemoryStream]::new($buf, 2, $Packed - 6, $false)
    $deflate = [IO.Compression.DeflateStream]::new($inputStream, [IO.Compression.CompressionMode]::Decompress)
    $output = [IO.MemoryStream]::new()
    try {
        $chunk = New-Object byte[] 4096
        while (($read = $deflate.Read($chunk, 0, $chunk.Length)) -gt 0) {
            if ($output.Length + $read -gt $Expected) { throw 'Unsupported archive block size.' }
            $output.Write($chunk, 0, $read)
        }
        if ($output.Length -ne $Expected) { throw 'Unexpected decompressed length.' }
        return ,$output.ToArray()
    } finally { $deflate.Dispose(); $inputStream.Dispose(); $output.Dispose() }
}
if (-not $CommonRpf) { $CommonRpf = (Read-Host 'Full path to your game common.rpf').Trim('"') }
if (-not (Test-Path -LiteralPath $CommonRpf -PathType Leaf)) { throw 'common.rpf not found.' }
$f = [IO.File]::Open((Resolve-Path -LiteralPath $CommonRpf).Path, 'Open', 'Read', 'Read')
try {
    if ($f.Length -ne 6642192) { throw 'Unsupported archive size; this release targets game build 1.0.2.1 only.' }
    [byte[]]$stock = (Read-StockBlock $f 0x70000 5106 65536) + (Read-StockBlock $f 0x71400 3020 38546)
} finally { $f.Dispose() }
if ((Get-BytesHash $stock) -ne 'E85E3CB797D46BE1E806E5FF27362697054B6F708680730E53EE7C1D44C069AE') { throw 'Stock XML hash mismatch. No files written.' }
$utf8 = [Text.UTF8Encoding]::new($false, $true)
$raw = $utf8.GetString($stock)
$nl = "`r`n"
$refs = @('STB_BirdCollisionZero','STB_BirdFallScale')
foreach ($name in @('MediumAnimals_Modifiers','SmallAnimals_Modifiers')) {
    $start = $raw.IndexOf('<Name>' + $name + '</Name>', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing expected damage chain.' }
    $stop = $raw.IndexOf('</Modifiers>', $start, [StringComparison]::Ordinal)
    if ($stop -lt 0) { throw 'Missing expected modifier list.' }
    $part = $raw.Substring($start, $stop - $start)
    $anchor = '<Item>SmallMediumBirds_InstantKill</Item>'
    if ([regex]::Matches($part, [regex]::Escape($anchor)).Count -ne 1) { throw 'Unexpected damage chain anchor.' }
    $new = $anchor + (($refs | ForEach-Object { $nl + '        <Item>' + $_ + '</Item>' }) -join '')
    $raw = $raw.Substring(0, $start) + $part.Replace($anchor, $new) + $raw.Substring($stop)
}
$template = @"
    <Item type="CDamageModifierMultiply">
      <Name>MODIFIER_NAME</Name>
      <Condition type="CDamageConditionAnd">
        <Conditions>
          <Item type="CDamageConditionVictimIsBird" />
          <Item type="CDamageConditionFromDamageType">
            <DamageTypes>
              <Item>DAMAGE_TYPE</Item>
            </DamageTypes>
          </Item>
        </Conditions>
      </Condition>
      <NextModifier type="NULL" />
      <TrackUsage value="false" />
      <NextModifierPolicy>AlwaysApply</NextModifierPolicy>
      <ValueType>ArmourOrHealthDamage</ValueType>
      <Value value="MULTIPLIER" />
    </Item>
"@
$template = ($template -replace '\r?\n', $nl) + $nl
$anchor = '  </DamageModifiers>'
if ([regex]::Matches($raw, [regex]::Escape($anchor)).Count -ne 1) { throw 'Unexpected XML structure.' }
$zero = $template.Replace('MODIFIER_NAME', $refs[0]).Replace('DAMAGE_TYPE', 'COLLISION').Replace('MULTIPLIER','0.000000')
$fall = $template.Replace('MODIFIER_NAME', $refs[1]).Replace('DAMAGE_TYPE', 'FALL').Replace('MULTIPLIER','0.350000')
$raw = $raw.Replace($anchor, $zero + $fall + $anchor)
[byte[]]$payload = $utf8.GetBytes($raw)
$hash = 'F1C14E29806635DE1732B00D8105F39DD07D6D246BE55281F607DEFA7F6C7991'
if ((Get-BytesHash $payload) -ne $hash) { throw 'Generated file hash mismatch. No files written.' }
$dest = Join-Path $OutputRoot 'mods\common\data\damage\default_damage_modifiers.meta'
if (Test-Path -LiteralPath $dest) {
    if ((Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash -eq $hash) { Write-Host 'Already generated.'; return }
    throw "Conflicting file exists: $dest. No files overwritten."
}
[IO.Directory]::CreateDirectory((Split-Path $dest)) | Out-Null
$stream = [IO.File]::Open($dest, 'CreateNew', 'Write', 'None')
try { $stream.Write($payload, 0, $payload.Length) } finally { $stream.Dispose() }
Write-Host "Generated verified local damage file: $dest"
