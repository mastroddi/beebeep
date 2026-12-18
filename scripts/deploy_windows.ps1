# ######################################################################
#
# BeeBEEP
#
# Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
#
# Copyright (C) 2010-2026 Marco Mastroddi
# SPDX-License-Identifier: GPL-3.0-only
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
# General Public License for more details. You should have received a
# copy of it along with this program (LICENSE); if not, see
# <https://www.gnu.org/licenses/>.
#
# Author: Marco Mastroddi <https://www.marcomastroddi.com>
#
# ######################################################################
#
# Builds the Windows artifacts from one Release build and the CMake
# install layout (code/CMakeLists.txt's "Install layout" block):
#
#   stage-installer\                       what the installer copies: the
#                                          client without any compiler
#                                          runtime (the installer runs
#                                          vc_redist.x64.exe, beside it)
#   beebeep-<version>-windows-x64-portable.zip
#                                          the same folder with the runtime
#                                          DLLs in it, for whoever cannot
#                                          install: one top folder, BeeBEEP\
#   beebeep-<version>-windows-x64-setup.exe
#                                          with -Installer: scripts\beebeep.iss
#                                          compiled from stage-installer and
#                                          vc_redist.x64.exe
#   beebeep-<version>-windows-x64.msi
#                                          with -Msi: scripts\beebeep.wxs built
#                                          from stage-installer, the runtime
#                                          required, not carried
#   beebeep-relay-<version>-windows-x64.zip
#                                          with -Relay: the headless node,
#                                          its own artifact, one top folder
#                                          BeeBEEP-Relay\
#   beebeep-<version>-symbols-windows.zip
#                                          what reads a crash of this build: every
#                                          PDB of ours. For us, never on a
#                                          download page
#
# Usage (PowerShell, from anywhere):
#   scripts\deploy_windows.ps1 -QtDir C:\Qt\6.12.1\msvc2022_64
#                              [-OpenSslDir DIR] [-BuildDir DIR] [-OutDir DIR]
#                              [-SkipBuild] [-Installer] [-InnoSetupDir DIR] [-Msi] [-WixPath FILE]
#                              [-Relay] [-SkipProof] [-SignThumbprint SHA1] [-UnsignedPlugins]
#                              [-AllowDirty]
#
# Defaults: build\deploy-windows-release (the Release configure, its own
# directory) and build\deploy-windows-packages (the artifacts), both under
# the tree this script is in (its scripts folder's parent, as
# deploy_linux.sh); OpenSSL from C:\Program Files\OpenSSL-Win64, of exactly the
# version $OpenSslVersion names; Inno Setup 7
# where its installer puts it, per user or per machine; WiX Toolset 7 as a
# .NET tool (dotnet tool install --global wix, its Firewall and Util
# extensions added with wix extension add -g), on PATH or in the user's
# .dotnet\tools, its EULA accepted once per machine. Needs Visual
# Studio 2022 or its Build Tools (found through vswhere), CMake and Ninja
# (on PATH, or Qt's own under <Qt>\..\..\Tools). Downloads nothing: the
# redistributable is the Build Tools' own, the version the compiler matches.
# **Needs the audio libraries** (scripts\build_audio_libs.ps1, its default
# folder, or BEEBEEP_AUDIO_LIBS_DIR in the environment): a release without
# them stops at the configure.
#
# **The call and screen share plugins are in every client artifact**,
# plugins\call\ and plugins\screenshare\, each library signed for BeeBEEP's
# loader (<library>.sig, Ed25519) over the bytes the stage carries -- after
# Authenticode, which changes them -- with the key BEEBEEP_PLUGIN_SIGNING_KEY
# names (default %USERPROFILE%\.config\beebeep\plugin-signing-key.pem,
# sdk\sign_plugin.sh's), through OpenSSL's openssl.exe; no key, no
# artifacts: a package whose calls silently do not load is what this
# refuses to make. Each stage and the packed zip are checked against the
# public key compiled into BeeBEEP (src\core\PluginSigningKey.h), and each
# plugin's library exports Qt's two plugin entry points only.
# -UnsignedPlugins: a build proof only, NEVER for distribution -- the
# plugins are left unsigned, every normal installation refuses them (no
# calls, no screen share), and the artifacts go into
# <out>\unsigned-plugins-NOT-FOR-DISTRIBUTION\.
# -AllowDirty: a local trial from uncommitted changes, NEVER for
# distribution. Without it a tree with uncommitted changes is refused: the
# binary would hold code its commit does not (its start line and --version
# say "+dirty").
#
# **Every stage is proved to start before it is packed**: the program runs
# from its stage with a PATH holding Windows' folders only, and every DLL
# it loads must come from the stage or from Windows itself -- a Qt or an
# OpenSSL found elsewhere on this machine fails the script. The installer's
# stage loads the runtime from Windows (the redistributable a machine has,
# or the one the installer will put there); the portable one from itself.
# **Always run from one fixed folder** (<out>\prove, the stage copied in):
# the program listens, and Windows asks about its firewall once per path
# -- so once per machine, answered by whoever deploys, never at every
# build. -SkipProof leaves the proof out (a machine with no desktop).

[CmdletBinding()]
param(
  [string] $QtDir = $env:BEEBEEP_QT_DIR,
  [string] $OpenSslDir = 'C:\Program Files\OpenSSL-Win64',
  [string] $BuildDir,
  [string] $OutDir,
  [switch] $SkipBuild,
  [switch] $Installer,
  [string] $InnoSetupDir,
  [switch] $Msi,
  [string] $WixPath,
  [switch] $Relay,
  [switch] $SkipProof,
  [string] $SignThumbprint,
  [string] $TimestampUrl = 'http://time.certum.pl',
  [switch] $UnsignedPlugins,
  [switch] $AllowDirty
)

$ErrorActionPreference = 'Stop'
$CodeDir = Split-Path -Parent $PSScriptRoot
$Version = (Get-Content (Join-Path $CodeDir 'Version.txt') -Raw).Trim()
if( -not $BuildDir ) { $BuildDir = Join-Path $CodeDir 'build\deploy-windows-release' }
if( -not $OutDir ) { $OutDir = Join-Path $CodeDir 'build\deploy-windows-packages' }
if( $UnsignedPlugins ) { $OutDir = Join-Path $OutDir 'unsigned-plugins-NOT-FOR-DISTRIBUTION' }
$PluginSigningKey = $env:BEEBEEP_PLUGIN_SIGNING_KEY
if( -not $PluginSigningKey ) { $PluginSigningKey = Join-Path $env:USERPROFILE '.config\beebeep\plugin-signing-key.pem' }
# Each plugin's folder in a client stage: its library, then what travels with it.
$Plugins = [ordered]@{
  'call' = @( 'beebeep-plugin-call.dll', 'manifest.json', 'licenses\Opus.txt', 'licenses\Ogg.txt', 'licenses\WebRtcAudioProcessing.txt', 'licenses\Abseil.txt' )
  'screenshare' = @( 'beebeep-plugin-screenshare.dll', 'manifest.json' )
}
$PluginEntryPoints = @( 'qt_plugin_instance', 'qt_plugin_query_metadata_v2' )
# A thumbprint copied from the certificate's dialog comes with spaces, and sometimes an invisible mark.
$SignThumbprint = ($SignThumbprint -replace '[^0-9A-Fa-f]', '').ToUpperInvariant()
$SignAttempts = 3
$SignRetrySeconds = 15
# The one OpenSSL the packages ship, the version build_openssl_apple.sh pins for Apple: a newer one
# is taken by changing this line, on purpose, after reading its release notes.
$OpenSslVersion = '3.5.8'
$OpenSslDlls = @( 'libssl-3-x64.dll', 'libcrypto-3-x64.dll' )
$OpenSslCopy = Join-Path $OutDir 'openssl'
# **A beta's installers ask Windows for a memory snapshot of a crash** (LocalDumps): 6.0.0 is decided after the beta.
$BetaBuild = $Version.StartsWith('5.99.')
# **The symbols**: CMake's Release flags plus what keeps a crash readable, the same optimisation. /DEBUG
# alone would turn /OPT:REF and /OPT:ICF off, so they are named; /PDBALTPATH keeps the build folder's
# path out of the binaries. **Deliberately the full PDB**: MSVC has no flag for functions and lines
# alone (/Zd is ignored), and the linker's /PDBSTRIPPED keeps function names without file or line.
$ReleaseCompileFlags = '/O2 /Ob2 /DNDEBUG /Zi'
$ReleaseLinkFlags = '/INCREMENTAL:NO /DEBUG /OPT:REF /OPT:ICF /PDBALTPATH:%_PDB%'

function Log( [string] $message ) { Write-Host "deploy_windows: $message" }
function Fail( [string] $message ) { throw "deploy_windows: $message" }

# **Deliberately before anything is built**: a package names its commit, and from a tree with uncommitted changes the
# binary holds code that commit does not. Only -AllowDirty, for a trial never distributed, goes on.
if( Get-Command git -ErrorAction SilentlyContinue )
{
  & git -C $CodeDir ls-files --error-unmatch -- CMakeLists.txt *> $null
  # The dirty check's pathspec, shared with GenerateVersionInfo.cmake (a generated .qm is left out: the file says why).
  $dirtyPathspec = @( Get-Content (Join-Path $CodeDir 'cmake/DirtyCheckPathspec.txt') | ForEach-Object { $_.Trim() } | Where-Object { $_ -and -not $_.StartsWith( '#' ) } )
  if( $LASTEXITCODE -eq 0 -and (& git -C $CodeDir status --porcelain -- @dirtyPathspec) )
  {
    if( -not $AllowDirty ) { Fail "uncommitted changes in ${CodeDir}: the package would name a commit it is not (commit first, or -AllowDirty for a trial never distributed)" }
    Log "WARNING: uncommitted changes -- a local trial, never for distribution (the binary says +dirty)"
  }
}

# The image formats CMake names (one list for Linux and Windows) and the run-time plugins
# BeeBEEP fails without only when it reaches them -- each must be in a client stage.
function Image-Formats
{
  return (Get-Content (Join-Path $BuildDir 'deploy-image-format-plugins.txt') -Raw).Trim().Split(';', [StringSplitOptions]::RemoveEmptyEntries)
}

function Required-ClientFiles
{
  $files = @(
    'beebeep.exe', 'Qt6Core.dll', 'Qt6Gui.dll', 'Qt6Quick.dll', 'Qt6Network.dll', 'Qt6Sql.dll', 'Qt6Bluetooth.dll',
    'Qt6Multimedia.dll', 'beebeep-keychain.dll', 'libssl-3-x64.dll', 'libcrypto-3-x64.dll', 'qt.conf',
    'plugins\platforms\qwindows.dll',                      # no window without it
    'plugins\platforms\qminimal.dll',                      # no --no-gui without it: a headless BeeBEEP, a console's bot
    'plugins\sqldrivers\qsqlite.dll',                      # no database, no BeeBEEP
    'plugins\tls\qschannelbackend.dll',                    # Qt's TLS
    'plugins\networkinformation\qnetworklistmanager.dll',  # a cable or a Wi-Fi going away goes unnoticed without it
    'plugins\multimedia\ffmpegmediaplugin.dll',            # voice notes
    'Qt6WebView.dll', 'plugins\webview\qtwebview_webview2.dll', # a game inside BeeBEEP: without the backend the first game aborts the process
    'Qt6QuickTemplates2.dll', 'qml\QtQuick\Templates',     # imported by our own QML, not only by the style
    'qml\QtQuick\Controls\FluentWinUI3', 'themes'
  )
  foreach( $format in (Image-Formats) ) { $files += "plugins\imageformats\$format.dll" }
  foreach( $plugin in $Plugins.Keys ) { foreach( $file in $Plugins[$plugin] ) { $files += "plugins\$plugin\$file" } }
  return $files
}

# The image readers are exactly CMake's list: nothing a build machine's Qt happens to hold besides.
function Check-ImageFormats( [string] $stage )
{
  $expected = @( Image-Formats | ForEach-Object { "$_.dll" } | Sort-Object )
  $found = @( Get-ChildItem (Join-Path $stage 'plugins\imageformats') -Filter '*.dll' | ForEach-Object { $_.Name } | Sort-Object )
  if( ($found -join ',') -ne ($expected -join ',') ) { Fail "$stage's image readers are $($found -join ', '), not $($expected -join ', ')" }
}

function Check-Stage( [string] $stage, [string[]] $files )
{
  $missing = @( $files | Where-Object { -not (Test-Path (Join-Path $stage $_)) } )
  if( $missing.Count -gt 0 ) { Fail "$stage lacks: $($missing -join ', ')" }
  Log "$stage holds every required file ($($files.Count))"
}

# The Visual Studio environment (cl, the redistributable folder) as a hashtable.
function VisualStudio-Environment
{
  $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
  if( -not (Test-Path $vswhere) ) { Fail "vswhere.exe not found: install Visual Studio 2022 or its Build Tools" }
  $install = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  if( -not $install ) { Fail "no Visual Studio with the C++ x64 tools" }
  $vcvars = Join-Path $install 'VC\Auxiliary\Build\vcvars64.bat'
  $env:PATH = "$(Split-Path -Parent $vswhere);$env:PATH" # vcvars64.bat asks vswhere itself
  $environment = @{}
  foreach( $line in (& cmd.exe /c "`"$vcvars`" >nul && set") )
  {
    $equals = $line.IndexOf('=')
    if( $equals -gt 0 ) { $environment[$line.Substring(0, $equals)] = $line.Substring($equals + 1) }
  }
  if( -not $environment['VCToolsRedistDir'] ) { Fail "vcvars64.bat gave no VCToolsRedistDir" }
  return $environment
}

function Use-Environment( [hashtable] $environment )
{
  foreach( $name in $environment.Keys ) { Set-Item -Path "env:$name" -Value $environment[$name] }
}

# Runs a staged program with Windows' folders alone on PATH and checks where every DLL it loaded came from.
function Prove-Starts( [string] $stage, [string] $program, [string[]] $arguments, [string] $runtimeFrom )
{
  if( $SkipProof ) { Log "$program from $stage not proved to start: -SkipProof"; return }
  $saved = $env:PATH
  $savedQt = @{}
  foreach( $name in @('QT_PLUGIN_PATH', 'QML_IMPORT_PATH', 'QML2_IMPORT_PATH', 'QT_QPA_PLATFORM_PLUGIN_PATH') )
  {
    $savedQt[$name] = [Environment]::GetEnvironmentVariable($name, 'Process')
    [Environment]::SetEnvironmentVariable($name, $null, 'Process')
  }
  $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot;$env:SystemRoot\System32\Wbem"
  $prove = Join-Path $OutDir 'prove'
  if( Test-Path $prove ) { Remove-Item -LiteralPath $prove -Recurse -Force }
  Copy-Item $stage $prove -Recurse
  $data = Join-Path $OutDir "prove-data-$([Guid]::NewGuid().ToString('N'))"
  try
  {
    $process = Start-Process -FilePath (Join-Path $prove $program) -ArgumentList ($arguments + "--data-folder=$data") -PassThru -WindowStyle Minimized
    Start-Sleep -Seconds 8
    if( $process.HasExited ) { Fail "$program from $stage ended at start (exit code $($process.ExitCode))" }
    $modules = @( $process.Modules | ForEach-Object { $_.FileName } )
    Stop-Process -Id $process.Id -Force
    # Stop-Process returns before the process is gone: until then its database is open and its data
    # folder cannot be removed.
    if( -not $process.WaitForExit(15000) ) { Fail "$program from $stage did not end within 15 s of being stopped" }
    $stageFull = (Resolve-Path $prove).Path.TrimEnd('\') + '\'
    $windows = $env:SystemRoot.TrimEnd('\') + '\'
    $foreign = @( $modules | Where-Object { -not $_.StartsWith($stageFull, 'OrdinalIgnoreCase') -and -not $_.StartsWith($windows, 'OrdinalIgnoreCase') } )
    if( $foreign.Count -gt 0 ) { Fail "$program from $stage loaded from outside it: $($foreign -join ', ')" }
    $runtime = @( $modules | Where-Object { (Split-Path -Leaf $_) -ieq 'vcruntime140.dll' } )
    if( $runtime.Count -eq 0 ) { Fail "$program loaded no vcruntime140.dll" }
    $fromStage = $runtime[0].StartsWith($stageFull, 'OrdinalIgnoreCase')
    if( ($runtimeFrom -eq 'stage') -ne $fromStage ) { Fail "$program took the runtime from $($runtime[0]), expected from the $runtimeFrom" }
    Log "$program starts from $stage with a bare PATH: $($modules.Count) modules, the stage's or Windows', the runtime from the $runtimeFrom"
  }
  finally
  {
    $env:PATH = $saved
    foreach( $name in $savedQt.Keys ) { [Environment]::SetEnvironmentVariable($name, $savedQt[$name], 'Process') }
    if( Test-Path $data ) { Remove-Item -LiteralPath $data -Recurse -Force }
  }
}

# **The one place signing is described**: what this build compiled (the two programs and qtkeychain's
# DLL) and OpenSSL's two DLLs before anything is packed, the installer with its uninstaller (ISCC
# runs the same command), and the MSI. Qt's DLLs come signed by The Qt Company and the runtime by Microsoft.
# **Deliberately OpenSSL's are signed with ours**: its Windows installer ships them unsigned, and a
# machine that admits programs by publisher would refuse BeeBEEP for want of one DLL -- so they are
# copied out of their installed folder (never touched) and signed there. With no thumbprint (no
# certificate on this machine) the artifacts stay unsigned and the script says so.
#
# **The key is never a file**: a cloud signing service (SimplySign Desktop, connected) presents it as a
# smart card and its certificate in the user's store; disconnected, the certificate is not there. So it
# is looked for before the build, not discovered missing at its end.
function Check-SignCertificate
{
  if( -not $SignThumbprint ) { Log "the artifacts will not be signed: no -SignThumbprint"; return }
  $certificate = Get-Item -LiteralPath "Cert:\CurrentUser\My\$SignThumbprint" -ErrorAction SilentlyContinue
  if( -not $certificate ) { Fail "no certificate $SignThumbprint in the user's store (Cert:\CurrentUser\My): is the signing service connected?" }
  if( -not $certificate.HasPrivateKey ) { Fail "the certificate $SignThumbprint is in the user's store without its key: is the signing service connected?" }
  $days = [math]::Floor(($certificate.NotAfter - (Get-Date)).TotalDays)
  if( $days -lt 0 ) { Fail "the certificate $SignThumbprint expired on $($certificate.NotAfter)" }
  Log "signing as '$($certificate.Subject)', valid until $($certificate.NotAfter) ($days days)"
  if( $days -lt 30 ) { Log "WARNING: the signing certificate expires in $days days: renew it" }
}

function Signtool-Path
{
  $signtool = Get-Command signtool.exe -ErrorAction SilentlyContinue
  if( -not $signtool ) { Fail "signtool.exe not found (the Windows SDK, on PATH after vcvars64.bat)" }
  return $signtool.Source
}

# **Deliberately a name and a link in every signature** (/d, /du): for an MSI, UAC's "Program name"
# is the signature's description, and without one it shows the file's name in the installer cache
# (a random "3a7f2.msi"), at the install and at the uninstall. One rule for every file signed: the
# setup and its uninstaller are named "BeeBEEP" too. No spaces in either: Inno's sign-tool line
# below joins these options with spaces.
function Sign-Options
{
  return @('sign', '/sha1', $SignThumbprint, '/fd', 'sha256', '/tr', $TimestampUrl, '/td', 'sha256',
           '/d', 'BeeBEEP', '/du', 'https://www.beebeep.net')
}

# A timestamp server that does not answer is the usual failure: the whole call again, after a pause
# (signing a signed file replaces its signature).
function Sign-Files( [string[]] $files )
{
  if( -not $SignThumbprint ) { Log "not signed: no -SignThumbprint"; return }
  for( $attempt = 1; ; $attempt++ )
  {
    & (Signtool-Path) @(Sign-Options) $files
    if( $LASTEXITCODE -eq 0 ) { break }
    if( $attempt -ge $SignAttempts ) { Fail "signtool failed ($LASTEXITCODE), $attempt attempts" }
    Log "signtool failed ($LASTEXITCODE), attempt $attempt of ${SignAttempts}: again in $SignRetrySeconds s"
    Start-Sleep -Seconds $SignRetrySeconds
  }
  foreach( $file in $files ) { Check-Signed $file }
  Log "signed: $($files.Count) file(s)"
}

# A signature is proved, not assumed: valid, made with this certificate, timestamped -- without a
# timestamp it would end with the certificate.
function Check-Signed( [string] $file )
{
  if( -not $SignThumbprint ) { return }
  $signature = Get-AuthenticodeSignature -LiteralPath $file
  if( $signature.Status -ne 'Valid' ) { Fail "$file's signature is $($signature.Status): $($signature.StatusMessage)" }
  if( $signature.SignerCertificate.Thumbprint -ne $SignThumbprint ) { Fail "$file is signed by '$($signature.SignerCertificate.Subject)', not by $SignThumbprint" }
  if( -not $signature.TimeStamperCertificate ) { Fail "$file's signature has no timestamp" }
}

# Every stage is checked to hold the signed copies, not an older build's.
function Check-StageSigned( [string] $stage )
{
  $names = @('beebeep.exe', 'beebeep-relay.exe', 'beebeep-keychain.dll') + $OpenSslDlls
  foreach( $plugin in $Plugins.Keys ) { $names += "plugins\$plugin\$($Plugins[$plugin][0])" }
  foreach( $name in $names )
  {
    $file = Join-Path $stage $name
    if( Test-Path $file ) { Check-Signed $file }
  }
}

# **The plugins' own signatures, BeeBEEP's loader's** (not Windows'): sdk\sign_plugin.sh's commands,
# through OpenSSL's openssl.exe.
function OpenSsl-Tool
{
  $openssl = Join-Path $OpenSslDir 'bin\openssl.exe'
  if( -not (Test-Path $openssl) ) { Fail "$openssl not found (-OpenSslDir): the plugins can be neither signed nor checked" }
  return $openssl
}

# Before anything is built: without the key the artifacts could carry neither calls nor screen sharing.
function Check-PluginSigningKey
{
  if( $UnsignedPlugins ) { Log "-UnsignedPlugins: a build proof, NEVER for distribution -- every normal installation refuses the unsigned plugins"; return }
  if( -not (Test-Path -LiteralPath $PluginSigningKey) ) { Fail "the plugins cannot be signed: no key at $PluginSigningKey (BEEBEEP_PLUGIN_SIGNING_KEY names another; -UnsignedPlugins for a build proof)" }
  Log "the plugins will be signed with $PluginSigningKey"
}

# **Deliberately the header's key, not the private key's**: a key that does not match the one compiled
# into BeeBEEP would verify against itself while every BeeBEEP refused the plugins.
function Embedded-PublicKey
{
  $header = Join-Path $CodeDir 'src\core\PluginSigningKey.h'
  $block = [regex]::Match((Get-Content -LiteralPath $header -Raw), 'c_pluginSigningPublicKey[^{]*\{([^}]*)\}').Groups[1].Value
  $bytes = @( [regex]::Matches($block, '0x([0-9a-fA-F]{2})') | ForEach-Object { [Convert]::ToByte($_.Groups[1].Value, 16) } )
  if( $bytes.Count -ne 32 ) { Fail "could not read a 32-byte public key from $header" }
  # An Ed25519 SubjectPublicKeyInfo: 12 bytes of header, then the raw key (RFC 8410).
  $der = Join-Path $OutDir 'plugin-public-key.der'
  [IO.File]::WriteAllBytes($der, [byte[]](@(0x30, 0x2a, 0x30, 0x05, 0x06, 0x03, 0x2b, 0x65, 0x70, 0x03, 0x21, 0x00) + $bytes))
  return $der
}

function Plugin-Library( [string] $stage, [string] $plugin )
{
  return Join-Path $stage "plugins\$plugin\$($Plugins[$plugin][0])"
}

# What a library exports, by name (dumpbin, on PATH after vcvars64.bat).
function Exported-Names( [string] $library )
{
  $names = @()
  foreach( $line in (& dumpbin.exe /nologo /exports $library) )
  {
    if( $line -match '^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+(\S+)' ) { $names += $Matches[1] }
  }
  if( $LASTEXITCODE -ne 0 ) { Fail "dumpbin could not read $library ($LASTEXITCODE)" }
  return $names
}

# Each plugin complete in a tree; its signature valid against BeeBEEP's key (none with
# -UnsignedPlugins); its library exporting Qt's two plugin entry points and nothing else -- a library
# that exports the audio libraries' symbols carries them as a DLL's interface (C4251) for nobody.
function Check-Plugins( [string] $tree )
{
  $publicKey = Embedded-PublicKey
  foreach( $plugin in $Plugins.Keys )
  {
    foreach( $file in $Plugins[$plugin] )
    {
      if( -not (Test-Path (Join-Path $tree "plugins\$plugin\$file")) ) { Fail "the $plugin plugin's $file is missing from $tree" }
    }
    $library = Plugin-Library $tree $plugin
    if( $UnsignedPlugins )
    {
      if( Test-Path -LiteralPath "$library.sig" ) { Fail "an -UnsignedPlugins tree holds a signature: $library.sig" }
    }
    else
    {
      & (OpenSsl-Tool) pkeyutl -verify -pubin -keyform DER -inkey $publicKey -rawin -in $library -sigfile "$library.sig" | Out-Null
      if( $LASTEXITCODE -ne 0 ) { Fail "the $plugin plugin in $tree does not verify against BeeBEEP's plugin key" }
    }
    $exports = @( Exported-Names $library | Sort-Object )
    if( ($exports -join ',') -ne (($PluginEntryPoints | Sort-Object) -join ',') ) { Fail "$library exports $($exports.Count) names, not Qt's plugin entry points only: $(($exports | Select-Object -First 5) -join ', ') ..." }
  }
  Log "the plugins checked in $tree ($(if( $UnsignedPlugins ) { 'unsigned' } else { 'signed' }), Qt's entry points only)"
}

# Signs each plugin's library as staged -- after Authenticode, so over the bytes the artifacts carry --
# then checks the stage.
function Sign-Plugins( [string] $stage )
{
  if( -not $UnsignedPlugins )
  {
    foreach( $plugin in $Plugins.Keys )
    {
      $library = Plugin-Library $stage $plugin
      & (OpenSsl-Tool) pkeyutl -sign -inkey $PluginSigningKey -rawin -in $library -out "$library.sig"
      if( $LASTEXITCODE -ne 0 ) { Fail "openssl could not sign $library ($LASTEXITCODE)" }
    }
  }
  Check-Plugins $stage
}

# The plugins as the zip carries them, under its one top folder: unpacked again and checked.
function Check-PackedPlugins( [string] $zip, [string] $top )
{
  $unpacked = Join-Path $OutDir 'check-zip'
  if( Test-Path $unpacked ) { Remove-Item -LiteralPath $unpacked -Recurse -Force }
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  $archive = [IO.Compression.ZipFile]::OpenRead($zip)
  try
  {
    $outside = @( $archive.Entries | Where-Object { -not $_.FullName.StartsWith("$top/") } )
    if( $outside.Count -gt 0 ) { Fail "$zip holds $($outside.Count) entries outside its top folder $top\, the first $($outside[0].FullName)" }
    foreach( $entry in ($archive.Entries | Where-Object { $_.FullName -match "^$top/plugins/(call|screenshare)/.+[^/]$" }) )
    {
      $target = Join-Path $unpacked $entry.FullName.Substring($top.Length + 1)
      New-Item -ItemType Directory -Force (Split-Path -Parent $target) | Out-Null
      [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $target)
    }
  }
  finally { $archive.Dispose() }
  Check-Plugins $unpacked
  Remove-Item -LiteralPath $unpacked -Recurse -Force
}

function InnoSetup-Compiler
{
  # Inno Setup 7 first; beebeep.iss uses nothing 7 added, so a machine still on 6 builds the same installer.
  $folders = @( $InnoSetupDir )
  foreach( $major in @('7', '6') )
  {
    $folders += @( (Join-Path $env:ProgramFiles "Inno Setup $major"), (Join-Path ${env:ProgramFiles(x86)} "Inno Setup $major"), (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup $major") )
  }
  foreach( $folder in ($folders | Where-Object { $_ }) )
  {
    $iscc = Join-Path $folder 'ISCC.exe'
    if( Test-Path $iscc ) { Log "installer compiler: $iscc"; return $iscc }
  }
  Fail "ISCC.exe not found: install Inno Setup 7 or 6 (winget install --id JRSoftware.InnoSetup -e) or name its folder with -InnoSetupDir"
}

function Build-Installer( [string] $stage, [string] $redist )
{
  $arguments = @( '/Qp', "/DAppVersion=$Version", "/DStageDir=$stage", "/DRedistFile=$redist", "/O$OutDir" )
  if( $BetaBuild ) { $arguments += '/DBetaDumps=1' }
  if( $SignThumbprint )
  {
    # ISCC's sign tool: $q is a quote, $f the file it signs (the setup, then its uninstaller).
    $arguments += '/DSignTool=beebeep'
    $arguments += "/Sbeebeep=`$q$(Signtool-Path)`$q $((Sign-Options) -join ' ') `$f"
  }
  else { Log "installer not signed: no -SignThumbprint" }
  & (InnoSetup-Compiler) @arguments (Join-Path $PSScriptRoot 'beebeep.iss')
  if( $LASTEXITCODE -ne 0 ) { Fail "ISCC failed ($LASTEXITCODE)" }
  $setup = Join-Path $OutDir "beebeep-$Version-windows-x64-setup.exe"
  if( -not (Test-Path $setup) ) { Fail "ISCC made no $setup" }
  Check-Signed $setup
  Log "packed $setup ($([math]::Round((Get-Item $setup).Length / 1MB, 1)) MiB)"
}

function Wix-Tool
{
  $candidates = @( $WixPath, (Get-Command wix.exe -ErrorAction SilentlyContinue | ForEach-Object { $_.Source }), (Join-Path $env:USERPROFILE '.dotnet\tools\wix.exe') )
  $wix = $candidates | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
  if( -not $wix ) { Fail "wix.exe not found: install WiX Toolset 7 (dotnet tool install --global wix) or name it with -WixPath" }
  # A .NET installed per user is found only through DOTNET_ROOT.
  $userDotnet = Join-Path $env:LOCALAPPDATA 'Microsoft\dotnet'
  if( -not $env:DOTNET_ROOT -and -not (Test-Path (Join-Path $env:ProgramFiles 'dotnet\dotnet.exe')) -and (Test-Path (Join-Path $userDotnet 'dotnet.exe')) ) { $env:DOTNET_ROOT = $userDotnet }
  Log "MSI builder: $wix ($(& $wix --version))"
  return $wix
}

# The oldest runtime BeeBEEP runs on: the one the compiler ships, as its msvcp140.dll's version.
function Runtime-Version( [hashtable] $environment )
{
  $crt = Get-ChildItem (Join-Path $environment['VCToolsRedistDir'] 'x64') -Directory -Filter 'Microsoft.VC*.CRT' | Select-Object -First 1
  if( -not $crt ) { Fail "no Microsoft.VC*.CRT folder under $($environment['VCToolsRedistDir'])x64" }
  return (Get-Item (Join-Path $crt.FullName 'msvcp140.dll')).VersionInfo.FileVersion
}

function Build-Msi( [string] $stage, [hashtable] $environment )
{
  $wix = Wix-Tool
  $msi = Join-Path $OutDir "beebeep-$Version-windows-x64.msi"
  $runtime = Runtime-Version $environment
  $betaDefine = if( $BetaBuild ) { @( '-d', 'BetaDumps=1' ) } else { @() }
  & $wix build -arch x64 -ext WixToolset.Firewall.wixext -ext WixToolset.Util.wixext -pdbtype none @betaDefine `
    -d "AppVersion=$Version" -d "RuntimeMinVersion=$runtime" -d "IconFile=$(Join-Path $CodeDir 'assets\icons\generated\windows\beebeep.ico')" `
    -bindpath "Stage=$stage" -o $msi (Join-Path $PSScriptRoot 'beebeep.wxs')
  if( $LASTEXITCODE -ne 0 ) { Fail "wix build failed ($LASTEXITCODE)" }
  # Windows Installer's own consistency checks (ICE), every one but two that do not apply:
  # **ICE57** takes the shortcuts' HKMU key paths for per-user data, though ALLUSERS=1 makes them
  # the machine's; **ICE61** is the upgrade of the same version, on purpose (a rebuilt beta).
  & $wix msi validate -sice ICE57 -sice ICE61 $msi
  if( $LASTEXITCODE -ne 0 ) { Fail "the MSI fails Windows Installer's checks ($LASTEXITCODE)" }
  if( $SignThumbprint ) { Sign-Files @( $msi ) } else { Log "MSI not signed: no -SignThumbprint" }
  Log "packed $msi ($([math]::Round((Get-Item $msi).Length / 1MB, 1)) MiB, the runtime $runtime or newer required)"
}

function Install-Component( [string] $component, [string] $stage )
{
  if( Test-Path $stage ) { Remove-Item -LiteralPath $stage -Recurse -Force }
  # windeployqt follows the program's dependencies through PATH, and stops at one it cannot
  # open: qtkeychain's and OpenSSL's folders, for this step only.
  $saved = $env:PATH
  $env:PATH = "$(Join-Path $BuildDir '_deps\qtkeychain-build');$(Join-Path $OpenSslDir 'bin');$env:PATH"
  try { & cmake --install $BuildDir --component $component --prefix $stage }
  finally { $env:PATH = $saved }
  if( $LASTEXITCODE -ne 0 ) { Fail "cmake --install --component $component failed" }
  foreach( $dll in $OpenSslDlls ) { Copy-Item (Join-Path $OpenSslCopy $dll) $stage -Force }
}

# **Deliberately refused, never warned**: the two DLLs are whatever was last installed on this
# machine, and the packages carry them under our signature. So the version is read from each file
# before the build, not discovered at its end.
function Check-OpenSsl
{
  foreach( $dll in $OpenSslDlls )
  {
    $source = Join-Path $OpenSslDir "bin\$dll"
    if( -not (Test-Path -LiteralPath $source) ) { Fail "$source not found (-OpenSslDir)" }
    $found = "$((Get-Item -LiteralPath $source).VersionInfo.FileVersion)".Trim()
    if( $found -ne $OpenSslVersion ) { Fail "$source is OpenSSL '$found', the packages ship $OpenSslVersion ($`OpenSslVersion in this script)" }
    Log "OpenSSL $found`: $source"
  }
}

# OpenSSL's DLLs out of their installed folder, into one of ours, where they are signed.
function Copy-OpenSsl
{
  if( Test-Path $OpenSslCopy ) { Remove-Item -LiteralPath $OpenSslCopy -Recurse -Force }
  New-Item -ItemType Directory -Force $OpenSslCopy | Out-Null
  foreach( $dll in $OpenSslDlls )
  {
    Copy-Item (Join-Path $OpenSslDir "bin\$dll") $OpenSslCopy
  }
}

function Add-Runtime( [string] $stage, [hashtable] $environment )
{
  $crt = Get-ChildItem (Join-Path $environment['VCToolsRedistDir'] 'x64') -Directory -Filter 'Microsoft.VC*.CRT' | Select-Object -First 1
  if( -not $crt ) { Fail "no Microsoft.VC*.CRT folder under $($environment['VCToolsRedistDir'])x64" }
  Copy-Item (Join-Path $crt.FullName '*.dll') $stage
}

# The GUID a binary names for its PDB, and the name it gives it (dumpbin, on PATH after vcvars64.bat).
function Binary-PdbIdentity( [string] $binary )
{
  foreach( $line in (& dumpbin.exe /nologo /headers $binary) )
  {
    if( $line -match 'Format: RSDS, \{([0-9A-Fa-f-]+)\}, \d+, (.+?)\s*$' ) { return @{ Guid = $Matches[1].ToUpperInvariant(); Name = $Matches[2] } }
  }
  Fail "$binary names no PDB: was it linked without /DEBUG?"
}

# The GUID inside a PDB: the multi-stream file's directory gives the pages of stream 1, the PDB's own
# header (version, signature, age, GUID). No tool on a build machine reads it.
function Pdb-Guid( [string] $pdb )
{
  $file = [IO.File]::OpenRead($pdb)
  try
  {
    $reader = New-Object IO.BinaryReader($file)
    if( [Text.Encoding]::ASCII.GetString($reader.ReadBytes(24)) -ne 'Microsoft C/C++ MSF 7.00' ) { Fail "$pdb is not a PDB" }
    $file.Position = 32
    $pageSize = [int64]$reader.ReadUInt32()
    $file.Position = 44
    $directorySize = [int64]$reader.ReadUInt32()
    $file.Position = 52
    $blockMapPage = [int64]$reader.ReadUInt32()
    $directoryPages = [int64][math]::Ceiling($directorySize / $pageSize)
    $file.Position = $blockMapPage * $pageSize
    $pages = @( for( $i = 0; $i -lt $directoryPages; $i++ ) { [int64]$reader.ReadUInt32() } )
    $bytes = New-Object IO.MemoryStream
    foreach( $page in $pages )
    {
      $file.Position = $page * $pageSize
      $buffer = $reader.ReadBytes([int]$pageSize)
      $bytes.Write($buffer, 0, $buffer.Length)
    }
    $directory = $bytes.ToArray()
    $streams = [BitConverter]::ToUInt32($directory, 0)
    $firstStreamSize = [int64][BitConverter]::ToUInt32($directory, 4)
    $firstStreamPages = [int64][math]::Ceiling($firstStreamSize / $pageSize)
    $file.Position = ([int64][BitConverter]::ToUInt32($directory, [int](4 + 4 * $streams + 4 * $firstStreamPages))) * $pageSize + 12
    return ([Guid]::new($reader.ReadBytes(16))).ToString().ToUpperInvariant()
  }
  finally { $file.Dispose() }
}

# One binary's PDB into the symbols' folder, proved to be that binary's: a PDB of another build reads
# nothing, and nobody would find out before the crash it was kept for.
function Add-Symbol( [string] $binary, [string] $pdb, [string] $folder )
{
  if( -not (Test-Path -LiteralPath $pdb) ) { Fail "no PDB for ${binary}: $pdb" }
  $identity = Binary-PdbIdentity $binary
  $guid = Pdb-Guid $pdb
  if( $guid -ne $identity.Guid ) { Fail "$pdb is $guid, $binary names $($identity.Guid): not the same build" }
  if( $identity.Name -match '[\\/]' ) { Fail "$binary carries the path $($identity.Name): /PDBALTPATH did not apply" }
  $target = Join-Path $folder (Split-Path -Leaf $pdb)
  if( Test-Path -LiteralPath $target ) { Fail "two PDBs named $(Split-Path -Leaf $pdb)" }
  Copy-Item -LiteralPath $pdb $target
}

# **One archive per build, for us**: a build already out cannot get its symbols afterwards. A folder of
# PDBs, as a debugger's symbol path takes it. **Only ours**: Qt's come from its installer's debug
# information files for this very version.
function Write-Symbols( [string] $stage )
{
  $name = "beebeep-$Version-symbols-windows"
  $folder = Join-Path $OutDir $name
  $zip = Join-Path $OutDir "$name.zip"
  if( Test-Path $folder ) { Remove-Item -LiteralPath $folder -Recurse -Force }
  if( Test-Path $zip ) { Remove-Item -LiteralPath $zip -Force }
  New-Item -ItemType Directory -Force $folder | Out-Null

  Add-Symbol (Join-Path $stage 'beebeep.exe') (Join-Path $BuildDir 'beebeep.pdb') $folder
  Add-Symbol (Join-Path $BuildDir 'beebeep-relay.exe') (Join-Path $BuildDir 'beebeep-relay.pdb') $folder
  Add-Symbol (Join-Path $stage 'beebeep-keychain.dll') (Join-Path $BuildDir '_deps\qtkeychain-build\beebeep-keychain.pdb') $folder
  foreach( $plugin in $Plugins.Keys )
  {
    $library = $Plugins[$plugin][0]
    Add-Symbol (Plugin-Library $stage $plugin) (Join-Path $BuildDir "plugins\$plugin\$([IO.Path]::ChangeExtension($library, 'pdb'))") $folder
  }

  Add-Type -AssemblyName System.IO.Compression.FileSystem
  [IO.Compression.ZipFile]::CreateFromDirectory($folder, $zip, [IO.Compression.CompressionLevel]::Optimal, $true)
  Remove-Item -LiteralPath $folder -Recurse -Force
  Log "packed $zip ($([math]::Round((Get-Item $zip).Length / 1MB, 1)) MiB)"
}

# **One top folder, $top, never the stage's own name**: Extract all gives a
# folder that says what it holds, its inside is one item to find, and the
# name carries no version -- the next zip unpacked over the old one lands
# in the same folder, beside what a portable copy keeps there. Entries are
# written one by one with '/' (Compress-Archive in PowerShell 5.1 writes
# '\', which other unzip tools read as part of a file name).
function Zip-Stage( [string] $stage, [string] $zip, [string] $top )
{
  if( Test-Path $zip ) { Remove-Item -LiteralPath $zip -Force }
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  $root = (Resolve-Path -LiteralPath $stage).Path.TrimEnd('\') + '\'
  $archive = [IO.Compression.ZipFile]::Open($zip, [IO.Compression.ZipArchiveMode]::Create)
  try
  {
    foreach( $file in (Get-ChildItem -LiteralPath $stage -Recurse -File) )
    {
      $name = "$top/" + $file.FullName.Substring($root.Length).Replace('\', '/')
      [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $name, [IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
  }
  finally { $archive.Dispose() }
  Log "packed $zip ($([math]::Round((Get-Item $zip).Length / 1MB, 1)) MiB, one top folder $top\)"
}

# ---------------------------------------------------------------------------

if( -not $QtDir -or -not (Test-Path (Join-Path $QtDir 'bin\windeployqt.exe')) ) { Fail "-QtDir must name a Qt 6.12 msvc2022_64 folder (it holds bin\windeployqt.exe)" }
$environment = VisualStudio-Environment
Use-Environment $environment
$qtTools = Join-Path (Split-Path -Parent (Split-Path -Parent $QtDir)) 'Tools'
foreach( $tool in @('cmake', 'ninja') )
{
  if( -not (Get-Command "$tool.exe" -ErrorAction SilentlyContinue) )
  {
    $found = Get-ChildItem $qtTools -Recurse -Filter "$tool.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if( -not $found ) { Fail "$tool.exe not on PATH nor under $qtTools" }
    $env:PATH = "$($found.DirectoryName);$env:PATH"
  }
}
New-Item -ItemType Directory -Force $OutDir | Out-Null
Check-SignCertificate
Check-PluginSigningKey
Check-OpenSsl

if( -not $SkipBuild )
{
  Log "configuring a Release build in $BuildDir"
  & cmake -S $CodeDir -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$QtDir" -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl "-DOPENSSL_ROOT_DIR=$OpenSslDir" -DBEEBEEP_REQUIRE_AUDIO_LIBS=ON `
    "-DCMAKE_C_FLAGS_RELEASE=$ReleaseCompileFlags" "-DCMAKE_CXX_FLAGS_RELEASE=$ReleaseCompileFlags" `
    "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=$ReleaseLinkFlags" "-DCMAKE_SHARED_LINKER_FLAGS_RELEASE=$ReleaseLinkFlags" "-DCMAKE_MODULE_LINKER_FLAGS_RELEASE=$ReleaseLinkFlags"
  if( $LASTEXITCODE -ne 0 ) { Fail "configure failed" }
  Log "building beebeep, beebeep-relay and the plugins"
  & cmake --build $BuildDir --target beebeep beebeep-relay @( $Plugins.Keys | ForEach-Object { "beebeep-plugin-$_" } )
  if( $LASTEXITCODE -ne 0 ) { Fail "build failed" }
}

Copy-OpenSsl
$toSign = @( (Join-Path $BuildDir 'beebeep.exe'), (Join-Path $BuildDir 'beebeep-relay.exe'), (Join-Path $BuildDir '_deps\qtkeychain-build\beebeep-keychain.dll') )
$toSign += @( $OpenSslDlls | ForEach-Object { Join-Path $OpenSslCopy $_ } )
$toSign += @( $Plugins.Keys | ForEach-Object { Plugin-Library $BuildDir $_ } )
Sign-Files $toSign

# The installer's stage: no runtime; the redistributable beside it for the installer.
$installerStage = Join-Path $OutDir 'stage-installer'
Install-Component 'app' $installerStage
Sign-Plugins $installerStage
Check-Stage $installerStage (Required-ClientFiles)
Check-StageSigned $installerStage
Check-ImageFormats $installerStage
Write-Symbols $installerStage
$runtimeInStage = @( Get-ChildItem $installerStage -Filter 'vcruntime*.dll' )
if( $runtimeInStage.Count -gt 0 ) { Fail "the installer's stage holds a runtime DLL: it would undo the redistributable" }
$redist = Join-Path $OutDir 'vc_redist.x64.exe'
Copy-Item (Join-Path $environment['VCToolsRedistDir'] 'vc_redist.x64.exe') $redist
Prove-Starts $installerStage 'beebeep.exe' @() 'system'
if( $Installer ) { Build-Installer $installerStage $redist }
if( $Msi ) { Build-Msi $installerStage $environment }

# The portable zip: the same, the runtime in it.
$portableStage = Join-Path $OutDir 'stage-portable'
if( Test-Path $portableStage ) { Remove-Item -LiteralPath $portableStage -Recurse -Force }
Copy-Item $installerStage $portableStage -Recurse
Add-Runtime $portableStage $environment
Check-Plugins $portableStage
Prove-Starts $portableStage 'beebeep.exe' @() 'stage'
$portableZip = Join-Path $OutDir "beebeep-$Version-windows-x64-portable.zip"
Zip-Stage $portableStage $portableZip 'BeeBEEP'
Check-PackedPlugins $portableZip 'BeeBEEP'

if( $Relay )
{
  $relayStage = Join-Path $OutDir 'stage-relay'
  Install-Component 'relay' $relayStage
  Add-Runtime $relayStage $environment
  Check-Stage $relayStage @('beebeep-relay.exe', 'Qt6Core.dll', 'Qt6Network.dll', 'Qt6Sql.dll', 'beebeep-keychain.dll', 'libssl-3-x64.dll', 'libcrypto-3-x64.dll', 'qt.conf', 'plugins\sqldrivers\qsqlite.dll', 'plugins\tls\qschannelbackend.dll')
  Check-StageSigned $relayStage
  Set-Content -Path (Join-Path $relayStage 'README.txt') -Encoding ascii -Value @(
    "BeeBEEP relay $Version -- the headless BeeBEEP node (beebeep-relay --help).",
    "Qt 6.12, OpenSSL and the Microsoft C++ runtime come with it in this folder.",
    "Windows Firewall: allow inbound TCP and UDP for beebeep-relay.exe on the networks it serves",
    "(an administrator: New-NetFirewallRule -DisplayName ""BeeBEEP relay"" -Direction Inbound -Action Allow -Program <this folder>\beebeep-relay.exe)."
  )
  Prove-Starts $relayStage 'beebeep-relay.exe' @() 'stage'
  Zip-Stage $relayStage (Join-Path $OutDir "beebeep-relay-$Version-windows-x64.zip") 'BeeBEEP-Relay'
}

Log "done: $OutDir"
