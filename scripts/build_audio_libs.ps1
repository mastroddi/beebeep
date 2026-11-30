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
# Builds the static audio libraries of the call plugin and of the voice
# notes on Windows x64 with MSVC -- the twin of scripts/build_audio_libs.sh
# (Linux, macOS): the same tarballs, pinned to the same versions and
# SHA-256, the same options. **A version bump touches both scripts.**
#
#   libopus                 the codec, with its optional neural parts (DRED,
#                           OSCE) compiled in -- switched on at run time only
#   libogg                  the container of a voice note
#   webrtc-audio-processing echo cancellation (AEC3), noise suppression and
#                           gain control; abseil-cpp comes with it, static,
#                           through its meson wrap, inside the same archive
#
# into one prefix:
#
#   <output dir>\audio-libs-windows-AMD64\
#     include\
#     lib\opus.lib, ogg.lib, libwebrtc-audio-processing-2.a   /MD (Release)
#     lib\debug\libwebrtc-audio-processing-2.a                /MDd (Debug)
#
# **webrtc twice, opus and ogg once**: a C++ object built /MD refuses to
# link into a /MDd program (LNK2038 on RuntimeLibrary and
# _ITERATOR_DEBUG_LEVEL), and Qt's kit is /MD while a Debug BeeBEEP is
# /MDd; the C pair carries no such check and links into both.
# cmake/BeebeepAudioLibs.cmake takes lib\debug for a Debug build. -NoDebug
# skips the second webrtc (a machine that only makes releases). meson
# writes the archive's name Unix-style even with MSVC; CMake's
# find_library() takes it as it is.
#
# Needs Visual Studio 2022 or its Build Tools (vcvars64.bat found through
# vswhere, its environment imported), CMake and Ninja (on PATH, or the Qt
# kit's under <Qt>\Tools), meson >= 0.63 (python -m pip install --user
# meson: no administrator), and Windows' own curl.exe and tar.exe (which
# opens .tar.xz). No pkg-config. The network the first time: the tarballs
# and abseil's wrap (its source and its patch, checked against the wrap's
# own SHA-256) are kept in <output dir>\downloads and checked again each
# run, so a second run needs none.
#
# Usage (PowerShell, or Git Bash through powershell -File):
#   code\scripts\build_audio_libs.ps1 [-OutputDir DIR] [-NoDebug]
#   default output dir: %USERPROFILE%\Sources\beebeep-audio-libs

[CmdletBinding()]
param(
  [string] $OutputDir = (Join-Path $env:USERPROFILE 'Sources\beebeep-audio-libs'),
  [switch] $NoDebug
)

$ErrorActionPreference = 'Stop'

$OpusVersion = '1.6.1'
$OpusSha256 = '6ffcb593207be92584df15b32466ed64bbec99109f007c82205f0194572411a1'
$OpusUrl = "https://downloads.xiph.org/releases/opus/opus-$OpusVersion.tar.gz"

$OggVersion = '1.3.6'
$OggSha256 = '5c8253428e181840cd20d41f3ca16557a9cc04bad4a3d04cce84808677fa1061'
$OggUrl = "https://downloads.xiph.org/releases/ogg/libogg-$OggVersion.tar.xz"

$ApmVersion = '2.1'
$ApmSha256 = 'ae9302824b2038d394f10213cab05312c564a038434269f11dbf68f511f9f9fe'
$ApmUrl = "https://freedesktop.org/software/pulseaudio/webrtc-audio-processing/webrtc-audio-processing-$ApmVersion.tar.xz"

$MesonMinimum = [version] '0.63'
# Visual Studio 2022's toolset, the one Qt's msvc2022_64 kit is built with.
$ClMinimum = [version] '19.30'
$Jobs = 4
# Written into every folder the script creates: it removes a folder again only when it finds it there.
$Marker = '.built-by-build_audio_libs'

function Log( [string] $message ) { Write-Host "build_audio_libs: $message" }
function Fail( [string] $message ) { throw "build_audio_libs: $message" }

# A program run with its arguments; a non-zero exit stops the script.
function Run( [string] $program, [string[]] $arguments )
{
  & $program @arguments
  if( $LASTEXITCODE -ne 0 ) { Fail "$program $($arguments -join ' ') failed (exit $LASTEXITCODE)" }
}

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
  if( -not $environment['VCToolsInstallDir'] ) { Fail "vcvars64.bat gave no VCToolsInstallDir" }
  foreach( $name in $environment.Keys ) { Set-Item -Path "env:$name" -Value $environment[$name] }
}

# CMake or Ninja: on PATH, else the Qt kit's own under <Qt>\Tools (the Qt installer puts them there, not on PATH).
function Use-QtTool( [string] $tool, [string] $subFolder )
{
  if( Get-Command "$tool.exe" -ErrorAction SilentlyContinue ) { return }
  $roots = @()
  if( $env:BEEBEEP_QT_DIR ) { $roots += Join-Path (Split-Path -Parent (Split-Path -Parent $env:BEEBEEP_QT_DIR)) 'Tools' }
  $roots += 'C:\Qt\Tools' # where the Qt installer puts them by default
  foreach( $root in $roots )
  {
    $folder = Join-Path $root $subFolder
    if( Test-Path (Join-Path $folder "$tool.exe") )
    {
      $env:PATH = "$folder;$env:PATH"
      return
    }
  }
  Fail "$tool.exe not on PATH nor under $($roots -join ', ')"
}

# The real python.exe, or nothing: Windows' own python.exe on PATH may be the Store's placeholder.
function Python-Path
{
  # Windows PowerShell turns a native program's standard error into a stopping error when redirected.
  $ErrorActionPreference = 'Continue'
  foreach( $candidate in @( @('python.exe'), @('py.exe', '-3') ) )
  {
    if( -not (Get-Command $candidate[0] -ErrorAction SilentlyContinue) ) { continue }
    $arguments = @( $candidate | Select-Object -Skip 1 ) + @( '-c', 'import sys; print(sys.executable)' )
    $path = & $candidate[0] @arguments 2>$null
    if( $LASTEXITCODE -eq 0 -and $path -and (Test-Path $path) ) { return $path }
  }
  return $null
}

# meson as a command line: meson.exe on PATH, else the one pip install --user put in the user's
# Scripts folder (not on PATH), else the module through python.
function Meson-Command
{
  $ErrorActionPreference = 'Continue'
  $onPath = Get-Command 'meson.exe' -ErrorAction SilentlyContinue
  if( $onPath ) { return @( $onPath.Source ) }
  $python = Python-Path
  if( -not $python ) { Fail "meson not found, and no Python to install it with: install Python 3 for this user, then python -m pip install --user meson" }
  $scripts = & $python -c "import sysconfig; print(sysconfig.get_path('scripts', 'nt_user'))"
  $userMeson = Join-Path $scripts 'meson.exe'
  if( Test-Path $userMeson ) { return @( $userMeson ) }
  & $python -c 'import mesonbuild' 2>$null
  if( $LASTEXITCODE -eq 0 ) { return @( $python, '-m', 'mesonbuild.mesonmain' ) }
  Fail "meson not found: python -m pip install --user meson"
}

function Check-Versions
{
  $mesonText = & $Meson[0] @( @($Meson | Select-Object -Skip 1) + '--version' )
  if( [version] ($mesonText.Trim() -replace '^(\d+\.\d+(\.\d+)?).*$', '$1') -lt $MesonMinimum ) { Fail "meson $mesonText is older than ${MesonMinimum}: python -m pip install --user --upgrade meson" }
  # cl prints its banner on standard error.
  $banner = (& cmd.exe /c 'cl.exe 2>&1') -join ' '
  if( $banner -notmatch 'Version (\d+\.\d+)\.' ) { Fail "cl.exe gave no version: $banner" }
  if( [version] $Matches[1] -lt $ClMinimum ) { Fail "cl $($Matches[1]) is older than $ClMinimum (Visual Studio 2022)" }
  Log "meson $($mesonText.Trim()), cl $($Matches[1]), $(& cmake.exe --version | Select-Object -First 1), ninja $(& ninja.exe --version)"
}

# Downloads $url (or $fallbackUrl) into the downloads folder unless already there, then checks it
# against $sha256: a mismatch deletes that one file and stops. Returns the file's path.
function Fetch( [string] $url, [string] $sha256, [string] $fileName, [string] $fallbackUrl )
{
  if( -not $fileName ) { $fileName = $url.Substring($url.LastIndexOf('/') + 1) }
  $file = Join-Path $Downloads $fileName
  if( -not (Test-Path $file) )
  {
    Log "downloading $url"
    & $Curl -sSfL -o "$file.part" $url
    if( $LASTEXITCODE -ne 0 -and $fallbackUrl )
    {
      Log "downloading $fallbackUrl"
      & $Curl -sSfL -o "$file.part" $fallbackUrl
    }
    if( $LASTEXITCODE -ne 0 ) { Fail "download of $fileName failed (curl exit $LASTEXITCODE)" }
    Move-Item -LiteralPath "$file.part" $file
  }
  $actual = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
  if( $actual -ne $sha256 )
  {
    Remove-Item -LiteralPath $file -Force
    Fail "SHA-256 mismatch for ${file}: expected $sha256, got $actual"
  }
  return $file
}

# The [wrap-file] keys of a meson wrap.
function Read-Wrap( [string] $wrap )
{
  $keys = @{}
  $inSection = $false
  foreach( $line in (Get-Content -LiteralPath $wrap) )
  {
    if( $line -match '^\s*\[(.+)\]\s*$' ) { $inSection = ($Matches[1] -eq 'wrap-file'); continue }
    if( $inSection -and $line -match '^\s*([A-Za-z_]+)\s*=\s*(.*?)\s*$' ) { $keys[$Matches[1]] = $Matches[2] }
  }
  return $keys
}

# A folder of ours removed: only where the marker says this script made it.
function Remove-Ours( [string] $folder )
{
  if( -not (Test-Path -LiteralPath $folder) ) { return }
  if( -not (Test-Path -LiteralPath (Join-Path $folder $Marker)) ) { Fail "$folder was not made by this script: remove it yourself, or give another -OutputDir" }
  Remove-Item -LiteralPath $folder -Recurse -Force
}

function New-Ours( [string] $folder )
{
  New-Item -ItemType Directory -Force $folder | Out-Null
  Set-Content -LiteralPath (Join-Path $folder $Marker) -Value 'Made by code\scripts\build_audio_libs.ps1, removed by its next run.' -Encoding ascii
}

# Unpacks a checked tarball into its own folder under the work folder and returns the source folder in it.
function Unpack( [string] $tarball, [string] $name )
{
  $folder = Join-Path $Work $name
  New-Item -ItemType Directory -Force $folder | Out-Null
  Run $Tar @( '-xf', $tarball, '-C', $folder )
  return (Get-ChildItem -LiteralPath $folder -Directory | Select-Object -First 1).FullName
}

function Build-WebRtc( [string] $build, [string] $prefix, [string] $runtime )
{
  # --force-fallback-for: abseil always from the wrap, static, never another copy found on the
  # machine. MSVC needs C++20 for webrtc (designated initializers in agc2/, which GCC takes in
  # C++17 as an extension); abseil the same standard, so both halves see one.
  Run $Meson[0] @( @($Meson | Select-Object -Skip 1) + @( 'setup', $build, $ApmSrc,
    "--prefix=$prefix", '--libdir=lib', '--buildtype=release', '--default-library=static',
    "-Db_vscrt=$runtime", '-Dcpp_std=c++20', '-Dabseil-cpp:cpp_std=c++20', '--force-fallback-for=abseil-cpp' ) )
  Run $Meson[0] @( @($Meson | Select-Object -Skip 1) + @( 'compile', '-C', $build, '-j', "$Jobs" ) )
  Run $Meson[0] @( @($Meson | Select-Object -Skip 1) + @( 'install', '-C', $build ) )
}

function Elapsed( [System.Diagnostics.Stopwatch] $clock ) { return '{0:m\:ss}' -f $clock.Elapsed }

# ---------------------------------------------------------------------------

if( $env:PROCESSOR_ARCHITECTURE -ne 'AMD64' ) { Fail "Windows x64 only (this PowerShell reports $env:PROCESSOR_ARCHITECTURE; a 32-bit PowerShell reports x86)" }
$OutputDir = [System.IO.Path]::GetFullPath($OutputDir)
# The same word as CMake's CMAKE_SYSTEM_PROCESSOR, which cmake/BeebeepAudioLibs.cmake's default reads.
$Prefix = Join-Path $OutputDir "audio-libs-windows-$env:PROCESSOR_ARCHITECTURE"
$Downloads = Join-Path $OutputDir 'downloads'
$Work = Join-Path $OutputDir "work-windows-$env:PROCESSOR_ARCHITECTURE"
$Curl = Join-Path $env:SystemRoot 'System32\curl.exe'
$Tar = Join-Path $env:SystemRoot 'System32\tar.exe'
$total = [System.Diagnostics.Stopwatch]::StartNew()

# Every tool found, every download checked and the sources unpacked before anything is removed:
# a failure here leaves a working prefix as it was.
foreach( $tool in @( $Curl, $Tar ) ) { if( -not (Test-Path $tool) ) { Fail "$tool not found (Windows 10 1803 or later has it)" } }
VisualStudio-Environment
Use-QtTool 'cmake' 'CMake_64\bin'
Use-QtTool 'ninja' 'Ninja'
$Meson = @( Meson-Command ) # one element comes back as a bare string
Check-Versions

New-Item -ItemType Directory -Force $Downloads | Out-Null
$opusTarball = Fetch $OpusUrl $OpusSha256
$oggTarball = Fetch $OggUrl $OggSha256
$apmTarball = Fetch $ApmUrl $ApmSha256

Remove-Ours $Work
New-Ours $Work
$opusSrc = Unpack $opusTarball 'opus'
$oggSrc = Unpack $oggTarball 'ogg'
$ApmSrc = Unpack $apmTarball 'apm'
# No export directive in the archive: webrtc's meson.build compiles every object with WEBRTC_ENABLE_SYMBOL_EXPORT, meant
# for its shared build, and the plugin's DLL linking the static one would export webrtc's and abseil's symbols.
$apmMeson = Join-Path $ApmSrc 'meson.build'
(Get-Content -LiteralPath $apmMeson) | Where-Object { $_ -notmatch 'WEBRTC_ENABLE_SYMBOL_EXPORT' } | Set-Content -LiteralPath $apmMeson -Encoding ascii

# abseil's source and meson's patch for it, as the wrap inside the pinned tarball names them,
# kept beside the tarballs and put where meson looks before it downloads.
$wrap = Read-Wrap (Join-Path $ApmSrc 'subprojects\abseil-cpp.wrap')
$abseilSource = Fetch $wrap['source_url'] $wrap['source_hash'] $wrap['source_filename'] $wrap['source_fallback_url']
$abseilPatch = Fetch $wrap['patch_url'] $wrap['patch_hash'] $wrap['patch_filename']
$packageCache = Join-Path $ApmSrc 'subprojects\packagecache'
New-Item -ItemType Directory -Force $packageCache | Out-Null
Copy-Item -LiteralPath $abseilSource, $abseilPatch -Destination $packageCache

Remove-Ours $Prefix
New-Ours $Prefix

$clock = [System.Diagnostics.Stopwatch]::StartNew()
Log "== libopus $OpusVersion"
Run cmake.exe @( '-S', $opusSrc, '-B', (Join-Path $Work 'opus-build'), '-G', 'Ninja',
  '-DCMAKE_BUILD_TYPE=Release',
  '-DCMAKE_C_COMPILER=cl',
  "-DCMAKE_INSTALL_PREFIX=$Prefix",
  '-DCMAKE_INSTALL_LIBDIR=lib',
  '-DBUILD_SHARED_LIBS=OFF',
  '-DOPUS_BUILD_SHARED_LIBRARY=OFF',
  '-DOPUS_BUILD_TESTING=OFF',
  '-DOPUS_BUILD_PROGRAMS=OFF',
  '-DOPUS_DRED=ON',
  '-DOPUS_OSCE=ON' )
Run cmake.exe @( '--build', (Join-Path $Work 'opus-build'), '-j', "$Jobs" )
Run cmake.exe @( '--install', (Join-Path $Work 'opus-build') )
Log "libopus: $(Elapsed $clock)"

$clock.Restart()
Log "== libogg $OggVersion"
Run cmake.exe @( '-S', $oggSrc, '-B', (Join-Path $Work 'ogg-build'), '-G', 'Ninja',
  '-DCMAKE_BUILD_TYPE=Release',
  '-DCMAKE_C_COMPILER=cl',
  "-DCMAKE_INSTALL_PREFIX=$Prefix",
  '-DCMAKE_INSTALL_LIBDIR=lib',
  '-DBUILD_SHARED_LIBS=OFF',
  '-DINSTALL_DOCS=OFF',
  '-DBUILD_TESTING=OFF' )
Run cmake.exe @( '--build', (Join-Path $Work 'ogg-build'), '-j', "$Jobs" )
Run cmake.exe @( '--install', (Join-Path $Work 'ogg-build') )
Log "libogg: $(Elapsed $clock)"

$clock.Restart()
Log "== webrtc-audio-processing $ApmVersion, /MD"
Build-WebRtc (Join-Path $Work 'apm-build') $Prefix 'md'
Log "webrtc-audio-processing /MD: $(Elapsed $clock)"

if( -not $NoDebug )
{
  # Installed beside the work folder, then only the archive taken: the headers are the same.
  $clock.Restart()
  Log "== webrtc-audio-processing $ApmVersion, /MDd"
  $debugPrefix = Join-Path $Work 'apm-install-debug'
  Build-WebRtc (Join-Path $Work 'apm-build-debug') $debugPrefix 'mdd'
  New-Item -ItemType Directory -Force (Join-Path $Prefix 'lib\debug') | Out-Null
  Copy-Item -LiteralPath (Join-Path $debugPrefix 'lib\libwebrtc-audio-processing-2.a') -Destination (Join-Path $Prefix 'lib\debug')
  Log "webrtc-audio-processing /MDd: $(Elapsed $clock)"
}

Write-Host ''
Log "built into $Prefix in $(Elapsed $total):"
Get-ChildItem -LiteralPath (Join-Path $Prefix 'lib'), (Join-Path $Prefix 'lib\debug') -File -ErrorAction SilentlyContinue |
  Where-Object { $_.Extension -in '.lib', '.a' } |
  ForEach-Object { Write-Host ('  {0,8:N0} KiB  {1}' -f ($_.Length / 1KB), $_.FullName.Substring($Prefix.Length + 1)) }
if( $OutputDir -ne [System.IO.Path]::GetFullPath((Join-Path $env:USERPROFILE 'Sources\beebeep-audio-libs')) )
{
  Log "configure BeeBEEP with -DBEEBEEP_AUDIO_LIBS_DIR=$($Prefix -replace '\\', '/')"
}
else
{
  Log "a configure of BeeBEEP finds them there by default"
}
