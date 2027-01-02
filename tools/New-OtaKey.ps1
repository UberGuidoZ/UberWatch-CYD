<#
.SYNOPSIS
    Makes the key that signs UberWatch updates over WiFi. Once, for good.

.DESCRIPTION
    A board installs an update over WiFi only when it is signed with this key, so
    whoever has the key can put firmware on every UberWatch board.

    The private half goes in a file in your own folder, outside this repository, and
    from there into a GitHub secret that only the release workflow can read. The
    public half goes in include/ota_pubkey.h, which is safe to publish.

    Run it again and it uses the key that is already there. Nothing is sent anywhere.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tools\New-OtaKey.ps1
#>
[CmdletBinding()]
param(
    [string]$KeyFile = (Join-Path $HOME 'UberWatch-ota-key.pem'),
    [switch]$Replace,
    [switch]$NoClipboard
)
$ErrorActionPreference = 'Stop'
$header = Join-Path (Split-Path -Parent $PSScriptRoot) 'include/ota_pubkey.h'

# openssl comes with Git for Windows, though it is rarely on the path.
$openssl = (Get-Command openssl -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (-not $openssl) {
    $git = (Get-Command git -ErrorAction SilentlyContinue | Select-Object -First 1).Source
    $roots = @($env:ProgramFiles, "$env:LOCALAPPDATA\Programs") | Where-Object { $_ } | ForEach-Object { Join-Path $_ 'Git' }
    if ($git) { $roots = @(Split-Path -Parent (Split-Path -Parent $git)) + $roots }
    $openssl = $roots | ForEach-Object { Join-Path $_ 'usr\bin\openssl.exe'; Join-Path $_ 'mingw64\bin\openssl.exe' } |
        Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $openssl) { throw 'openssl was not found. It comes with Git for Windows: https://git-scm.com/download/win' }

function Get-Point([string]$pem) {
    # The last 65 bytes of the public key in DER: 0x04, then X and Y.
    $der = [IO.Path]::GetTempFileName()
    try {
        & $openssl pkey -in $pem -pubout -outform DER -out $der
        if ($LASTEXITCODE -ne 0) { throw "openssl could not read $pem" }
        $b = [IO.File]::ReadAllBytes($der)
    } finally { Remove-Item $der -Force }
    if ($b.Length -ne 91 -or $b[26] -ne 4) { throw "$pem is not a P-256 key" }
    return $b[26..90]
}

if (Test-Path $KeyFile) {
    Write-Host "Using the key that is already in $KeyFile"
} else {
    & $openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out $KeyFile
    if ($LASTEXITCODE -ne 0) { throw 'openssl could not make a key' }
    Write-Host "Made a new key in $KeyFile"
}
$point = Get-Point $KeyFile

$rows = for ($i = 0; $i -lt 65; $i += 13) { '    ' + (($point[$i..($i + 12)] | ForEach-Object { '0x{0:X2}' -f $_ }) -join ', ') + ',' }
$array = "OTA_PUBKEY_POINT[65] = {`n" + ($rows -join "`n") + "`n};"
$text = [IO.File]::ReadAllText($header)
$crlf = $text.Contains("`r`n")
$text = $text.Replace("`r`n", "`n")
$pattern = 'OTA_PUBKEY_POINT\[65\] = \{[^}]*\};'
if ($text -notmatch $pattern) { throw "$header does not look as expected" }
if ($text -match '(?m)^#define OTA_KEY_SET 1\b' -and -not $text.Contains($array) -and -not $Replace) {
    throw "$header already has a different key. Boards built with it would refuse updates signed with this one. To change it anyway, run again with -Replace."
}
$text = [regex]::Replace($text, $pattern, $array)
$text = [regex]::Replace($text, '(?m)^#define OTA_KEY_SET \d', '#define OTA_KEY_SET 1')
if ($crlf) { $text = $text.Replace("`n", "`r`n") }
[IO.File]::WriteAllText($header, $text, (New-Object Text.UTF8Encoding $false))
Write-Host "The public half is in $header"

$copied = $false
if (-not $NoClipboard) {
    try { Set-Clipboard -Value ([IO.File]::ReadAllText($KeyFile)); $copied = $true } catch { }
}
Write-Host ''
Write-Host 'Two things left:'
Write-Host '  1. Open https://github.com/UberGuidoZ/UberWatch-CYD/settings/secrets/actions/new'
Write-Host '     Name:   OTA_SIGNING_KEY'
if ($copied) { Write-Host '     Secret: paste. The private key is on your clipboard; copy something else afterwards.' }
else         { Write-Host "     Secret: everything in $KeyFile" }
Write-Host "  2. Keep a copy of $KeyFile somewhere safe, such as a password manager."
Write-Host '     Lose it and the boards already out there can only be updated over USB.'
Write-Host '     Never put it in the repository, and never share it.'
