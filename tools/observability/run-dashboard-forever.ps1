# Starts the Windows dashboard. See docs/server/dashboard.md for environment settings and flags.
$ErrorActionPreference = 'Stop'

function Get-Setting($name, $default) {
  $value = [Environment]::GetEnvironmentVariable($name)
  if ([string]::IsNullOrEmpty($value)) { $default } else { $value }
}

$installDir = (Resolve-Path -LiteralPath (Get-Setting 'TBDASH_INSTALL_DIR' $PSScriptRoot)).ProviderPath
$bin = Join-Path $installDir 'tortoise-observability-windows-amd64.exe'
$manualBin = Join-Path $installDir 'tortoise-observability.exe'
if (-not (Test-Path -LiteralPath $bin -PathType Leaf)) {
  if (-not (Test-Path -LiteralPath $manualBin -PathType Leaf)) {
    throw "Dashboard program missing. Looked for '$bin' and '$manualBin'. Set TBDASH_INSTALL_DIR to the install folder."
  }
  $bin = $manualBin
}

$dashArgs = @(
  '-db-host', (Get-Setting 'DB_HOST' '127.0.0.1'),
  '-db-port', (Get-Setting 'DB_PORT' '3306'),
  '-db-user', (Get-Setting 'DB_USER' 'trinity'),
  '-db-pass', (Get-Setting 'DB_PASSWORD' 'trinity'),
  '-db-name', (Get-Setting 'DB_LOGIN' 'auth'),
  '-db-char', (Get-Setting 'DB_CHAR' 'characters'),
  '-db-world', (Get-Setting 'DB_WORLD' 'world'),
  '-http-host', (Get-Setting 'HTTP_HOST' '127.0.0.1'),
  '-http-port', (Get-Setting 'HTTP_PORT' '8095'),
  '-udp-host', (Get-Setting 'UDP_HOST' '127.0.0.1'),
  '-udp-port', (Get-Setting 'UDP_PORT' '9195'),
  '-min-gm-level', (Get-Setting 'MIN_GM_LEVEL' '2'),
  '-data-dir', (Get-Setting 'TBDASH_DATA_DIR' $installDir)
)
$artDir = Get-Setting 'TBDASH_ART_DIR' ''
$installedArt = Join-Path $installDir 'forever-art'
if (-not $artDir -and (Test-Path -LiteralPath (Join-Path $installedArt 'maps') -PathType Container)) {
  $artDir = $installedArt
}
if ($artDir) {
  $dashArgs += '-art-dir', $artDir
}

Push-Location -LiteralPath $installDir
try {
  & $bin @dashArgs @args
} finally {
  Pop-Location
}
exit $LASTEXITCODE
