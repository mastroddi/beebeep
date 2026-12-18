# Building BeeBEEP

BeeBEEP is a Qt 6 and C++20 program built with CMake. This file says what
you need and the steps to build it on Linux, Windows, macOS, Android and
iOS.

## What you need on every system

- **Qt 6.12** or newer, with these modules: Core, Gui, Quick,
  QuickControls2, QuickDialogs2, Qml, Network, Bluetooth, Concurrent, Svg,
  Sql and Multimedia, plus Widgets on a computer and DBus on Linux. Qt HTTP
  Server and Qt WebSockets are needed too, unless you turn off
  `BEEBEEP_USE_MINI_APPS`. The Qt Linguist tools are optional: without them
  the build embeds the translation files it finds in `translations`.
  Qt's online installer asks you to sign in with a Qt account, free for
  open-source use. A Qt that comes with a Linux distribution is usually
  older than 6.12, and this tree refuses it.
- **CMake 3.22** or newer and a C++20 compiler. The steps below use Ninja.
- **OpenSSL 3** with its development files. BeeBEEP links `libcrypto`
  itself.
- **Git and a network connection when CMake configures the build.** CMake
  fetches qtkeychain 0.14.0 from GitHub on every system except macOS and
  iOS. On Windows and Linux it also downloads the Noto Color Emoji font,
  about 10 MB, and checks its SHA-256.

- **The audio libraries, optional** (Linux, macOS, Windows and Android):
  libopus, libogg and webrtc-audio-processing, built static from their
  pinned release tarballs into `~/Sources/beebeep-audio-libs`
  (`%USERPROFILE%\Sources\beebeep-audio-libs` on Windows) -- by
  `scripts/build_audio_libs.sh` on Linux and macOS (it needs cmake, ninja,
  meson 0.63 or newer, pkg-config, curl and xz), by
  `scripts\build_audio_libs.ps1` on Windows (see the Windows section). With
  them the build adds the audio library the voice notes record with, and
  its tests; without them CMake says so with a warning and the voice notes
  record with Qt Multimedia. Point CMake at another folder with
  `BEEBEEP_AUDIO_LIBS_DIR`. For Android see the Android section.

The build number comes from `BUILD_NUMBER.txt`, which every release of this
tree carries, and the commit from git. A tree without git, such as a
downloaded source archive, builds too: the commit reads `unknown`.

### Build options

Pass an option to CMake as `-D<name>=<value>`.

| Option | Default | What it does |
|---|---|---|
| `BEEBEEP_USE_LEGACY_BRIDGE` | `ON` | lets BeeBEEP talk to BeeBEEP 5.x peers |
| `BEEBEEP_USE_MINI_APPS` | `ON` | builds the runtime that runs HTML5 mini-app bundles as plugins, and needs Qt HTTP Server and Qt WebSockets |
| `BEEBEEP_AUDIO_LIBS_DIR` | `~/Sources/beebeep-audio-libs/audio-libs-<os>-<arch>` (`%USERPROFILE%` on Windows: `audio-libs-windows-AMD64`; Android: `audio-libs-android-<abi>`; macOS: the architecture `CMAKE_OSX_ARCHITECTURES` names, `universal` for two) | where `scripts/build_audio_libs.sh` or `.ps1` put the audio libraries; also read from the environment variable of the same name |
| `BEEBEEP_REQUIRE_AUDIO_LIBS` | `OFF` | `ON` stops the configure when the audio libraries are missing: what a release build asks |
| `BEEBEEP_SANITIZE` | empty | a comma separated list for `-fsanitize=`: `address`, `undefined` or `thread`; with MSVC only `address`; use a build folder of its own |

### What you get

The build produces `beebeep`, the program with a window, and on a computer
`beebeep-relay`, the node that runs without a window.

## Windows

BeeBEEP builds with the Visual Studio 2022 compiler and the Qt kit built for
it, `msvc2022_64`. Use that compiler: Qt 6.12 supports only MSVC 2022 on
64-bit Windows, and a library built by a newer MSVC cannot be linked by an
older one.

1. Install Qt 6.12 with the kit **MSVC 2022 64-bit** and, under
   **Additional Libraries**, Qt Connectivity (Bluetooth), Qt HTTP Server,
   Qt WebSockets, Qt Multimedia and Qt Image Formats (the WebP reader the
   packages carry). The Qt installer also provides CMake and Ninja, in its
   `Tools` folder.
2. Install the Visual Studio 2022 Build Tools with the C++ workload:

   ```powershell
   winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
   ```

3. Install OpenSSL 3.5 with its headers and import libraries: the full
   package of the Shining Light Productions Win64 build, not the "Light"
   one. Its default place, `C:\Program Files\OpenSSL-Win64`, is found by
   CMake by itself. Its installer asks where to copy OpenSSL's DLLs: the
   Windows system directory lets the programs you build find them; with
   the `bin` directory instead, add `C:\Program Files\OpenSSL-Win64\bin`
   to `PATH` before you start them (the packages below carry their own
   copy).
4. Install Git for Windows. CMake finds it even when it is not on `PATH`.

Open a `cmd` shell in this folder, the one that holds this file, and run:

```text
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
set PATH=<Qt>\Tools\CMake_64\bin;<Qt>\Tools\Ninja;%PATH%
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_PREFIX_PATH=<Qt>\6.12.1\msvc2022_64 ^
      -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl
cmake --build build
```

Write your Qt folder in place of `<Qt>` (`C:\Qt` where the Qt installer
puts it). The build makes `beebeep.exe`, `beebeep-relay.exe` and the
plugins: the screen share always, the call with the audio libraries
(below).

The programs in `build` do not start by themselves: Qt is not beside them.
Lay each out as a folder with Qt, its plugins and, for BeeBEEP, the
`themes` folder beside it, and start it from there:

```text
cmake --install build --prefix <folder> --component app
<folder>\beebeep.exe --version
cmake --install build --prefix <relay folder> --component relay
```

Name the component: without one, the install also copies the developer
files of the keychain library into the folder.

`--version` prints the version, the build number and the commit
(`unknown` without git). Install after building everything as above: the
install takes the plugins too, and stops on one that was not built.

The plugins of a build of your own are not signed, and BeeBEEP refuses an
unsigned plugin: no calls and no screen sharing. To try them on your own
computer, allow them in `%ProgramData%\BeeBEEP\beebeep.rc` (a file of the
administrator's: write it from a shell run as administrator):

```ini
[Plugins]
AllowUnsigned=true
```

The audio libraries, if you want them, are built once before the
configure, from PowerShell:

```powershell
python -m pip install --user meson
powershell -ExecutionPolicy Bypass -File scripts\build_audio_libs.ps1
```

then the configure and the build above again. The script needs Python 3
with meson 0.63 or newer (installed for your user only, as above), finds
the compiler through `vswhere` itself, and with it the Build Tools' own
CMake and Ninja (else those on `PATH`, or the Qt installer's `Tools`
folder: `C:\Qt\Tools`, or the one above the kit the environment variable
`BEEBEEP_QT_DIR` names), and uses Windows' own `curl` and `tar`. It takes
about four minutes with four cores and downloads about 14 MB the first
time; later runs need no network. It builds
webrtc-audio-processing twice, for Release (`lib\`) and for Debug
(`lib\debug\`), because MSVC does not link a C++ library built for one
runtime into a program built for the other; `-NoDebug` skips the second
when you only build releases. `-OutputDir` writes somewhere else: then
configure with `-DBEEBEEP_AUDIO_LIBS_DIR=<folder>\audio-libs-windows-AMD64`.

`scripts\deploy_windows.ps1` builds the packages from a Release build of
its own, from PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\deploy_windows.ps1 -QtDir <Qt>\6.12.1\msvc2022_64 -Installer -Msi
```

The packages ship one OpenSSL, the version `$OpenSslVersion` names at the top
of the script: any other in `-OpenSslDir` stops it before the build.

They go into `build\deploy-windows-packages`: a portable zip, a setup
(`-Installer`, with Inno Setup 7 or 6) and an MSI (`-Msi`, with WiX
Toolset 7, a .NET tool: `dotnet tool install --global wix`, then
`wix eula accept wix7` and
`wix extension add -g WixToolset.Firewall.wixext/7.0.0` and the same for
`Util`). The script needs the audio libraries and stops without them.
Every package carries the call and the screen share plugins, signed with
the plugin signing key that `BEEBEEP_PLUGIN_SIGNING_KEY` names (by default
`%USERPROFILE%\.config\beebeep\plugin-signing-key.pem`); without that key it
stops before it builds anything. `-UnsignedPlugins` builds them unsigned,
a build check and **never for distribution**, into a folder named
`unsigned-plugins-NOT-FOR-DISTRIBUTION`, as on Linux. `-SignThumbprint`
names the code signing certificate the programs, the setup and the MSI
are signed with; without it they are not signed.

## macOS

1. Install Qt 6.12 with the `macos` kit and, under **Additional
   Libraries**, Qt Connectivity (Bluetooth), Qt HTTP Server, Qt
   WebSockets, Qt Multimedia and Qt Image Formats. The Qt installer also
   provides CMake and Ninja, in its `Tools` folder. Install Xcode too,
   and open it once, or run `sudo xcodebuild -license accept`: until its
   license is accepted its compiler does not run. Qt 6.12 needs macOS 14.4
   or later, and what you build runs on 14.4 or later.
2. Build OpenSSL as static libraries with the script of this tree:

   ```bash
   scripts/build_openssl_apple.sh /path/to/openssl-apple
   ```

   It downloads OpenSSL 3.5.8, checks its SHA-256, and builds it for macOS
   (arm64 and x86_64) and for iOS, under
   `/path/to/openssl-apple/openssl-3.5.8`, in about three minutes. Without
   an argument it uses `$HOME/Sources/openssl-apple`.
3. In this folder, the one that holds this file, configure and build:

   ```bash
   export PATH=<Qt>/Tools/CMake/CMake.app/Contents/bin:<Qt>/Tools/Ninja:$PATH
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
         -DCMAKE_PREFIX_PATH=<Qt>/6.12.1/macos \
         -DBEEBEEP_OPENSSL_APPLE_DIR=/path/to/openssl-apple/openssl-3.5.8
   cmake --build build
   ```

   Write your Qt folder in place of `<Qt>` (`~/Qt` where the Qt installer
   puts it). The build is for this Mac's architecture; add
   `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` for both, with the audio
   libraries built `--macos-arch universal` (below).

`BEEBEEP_OPENSSL_APPLE_DIR` can also be an environment variable. To use the
OpenSSL of Homebrew instead, pass
`-DOPENSSL_ROOT_DIR=/opt/homebrew/opt/openssl@3`. It suits the Mac you build
on only: a program linked to it does not start on an older system or on an
Intel Mac.

The build makes `build/beebeep.app`, `build/beebeep-relay` and the plugins
in `build/plugins`: the screen share always, the call with the audio
libraries (below). Both programs start from the build folder on the Mac
that built them, which finds Qt where it is installed:

```bash
build/beebeep.app/Contents/MacOS/beebeep --version
open build/beebeep.app
```

`--version` prints the version, the build number and the commit (`unknown`
without git). There is nothing to `cmake --install` on macOS: the package
below lays out the bundle with Qt inside it. The first start asks whether
BeeBEEP may accept incoming connections (the firewall) and find devices on
the local network: allow both, or nobody reaches it. On a Mac where
BeeBEEP was installed before, the first start of a build of your own also
asks for your login keychain password, since the keychain item is the
installed BeeBEEP's, and the start waits for the answer. Allow it, or start
the build with data of its own: `--data-folder=<folder>` and
`--secret-file=<file>`.

A bundle loads its plugins from inside itself and from BeeBEEP's data
folder, never from `build/plugins`. To try the plugins of a build of your
own, copy each folder of `build/plugins` (`call`, `screenshare`) into the
`plugins` folder of the data folder,
`~/Library/Application Support/net.beebeep.beebeep/plugins`. They are not
signed with BeeBEEP's key, and BeeBEEP refuses an unsigned plugin: allow
them on your own computer in `/Library/Application Support/BeeBEEP/beebeep.rc`
(a file of the administrator's: write it with `sudo`):

```ini
[Plugins]
AllowUnsigned=true
```

The audio libraries, if you want them, are built once before the
configure, with the tools Homebrew (https://brew.sh) provides, in the shell
of step 3, where Qt's CMake and Ninja are on `PATH`:

```bash
brew install meson pkg-config xz openssl@3
scripts/build_audio_libs.sh
```

then the configure and the build above again. It takes about a minute on
an M1 and downloads about 11 MB the first time. The libraries are built for
this Mac's architecture; `--macos-arch universal` builds them for both
(arm64 and x86_64, what the package below needs), `--macos-arch x86_64` for
an Intel Mac alone.

`scripts/deploy_macos.sh` builds the packages from a Release build of its
own:

```bash
python3 -m venv /path/to/dmgbuild-venv
/path/to/dmgbuild-venv/bin/pip install --require-hashes -r scripts/dmg_requirements.txt
scripts/deploy_macos.sh --qt <Qt>/6.12.1/macos --openssl-dir /path/to/openssl-apple/openssl-3.5.8 \
                        --dmgbuild /path/to/dmgbuild-venv/bin/dmgbuild
```

The first two lines are needed once: they install dmgbuild, which writes the
disk image's window, in the version the script asks for.

They go into `build/deploy-macos-packages`: a disk image with
`BeeBEEP.app` and the relay's zip, **universal** by default (one image
for every Mac; `--arch arm64` or `--arch x86_64` for one architecture,
with the audio libraries built for the same). The script needs the audio
libraries, Homebrew's `openssl@3` (macOS's own `openssl` cannot sign the
plugins) and a **Developer ID Application** certificate in your keychain:
everything is signed with it, the plugins also with the plugin signing key
that `BEEBEEP_PLUGIN_SIGNING_KEY` names (by default
`~/.config/beebeep/plugin-signing-key.pem`); without that key it stops
before it builds anything, and `--unsigned-plugins` builds them unsigned, a
build check and **never for distribution**, into a folder named
`unsigned-plugins-NOT-FOR-DISTRIBUTION`. Then the image is sent to Apple's
notary service, with an App Store Connect API key (its IDs as `KEY_ID=`
and `ISSUER_ID=` lines in `~/.config/beebeep/notary-api.conf`, the key in
`~/.config/beebeep/AuthKey_<key id>.p8`, owner-only) or a `notarytool`
keychain profile (`--notary-profile`); `--no-notarize` skips it, for a try
on your own Mac only: Gatekeeper refuses such an image on another one.
`scripts/deploy_macos.sh --help` lists every option.

## Linux

Install the development files of OpenSSL and libsecret, which the system's
keyring library needs, and the packages Qt itself asks for on your
distribution. On Debian and Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build git libssl-dev libsecret-1-dev \
     libgl-dev libegl-dev libopengl-dev libglx-dev libxkbcommon-dev libfontconfig-dev \
     libfreetype-dev libglib2.0-dev libdbus-1-dev libxcb-cursor0
```

These are the development packages the release packages are built with;
`libxcb-cursor0` is what Qt asks for to start on X11.

Get Qt 6.12 from the Qt installer or build it yourself. On another
distribution, Qt's own list of what it needs on Linux is "Qt for Linux -
Requirements", https://doc.qt.io/qt-6/linux-requirements.html.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build build --target beebeep beebeep-relay
```

`beebeep` and `beebeep-relay` are in `build`. `build/beebeep --version`
prints the version.

To lay the program out as a folder that can be moved, with Qt beside it,
the `themes` folder and the desktop entry, install it:

```bash
cmake --install build --prefix /path/to/folder --component app
cmake --install build --prefix /path/to/folder --component desktop
```

Name the components: without them, the install also copies the developer
files of the keychain library into the folder. `--component relay` lays
out `beebeep-relay` the same way, in a folder of its own.

`scripts/deploy_linux.sh --qt /path/to/Qt/6.12.1/gcc_64` builds a `tar.gz`,
a `deb` and an AppImage from that layout. It needs `dpkg-deb`,
`dpkg-shlibdeps`, `objdump`, `curl` and `openssl`, and it downloads the
AppImage tools.

**Whoever builds the packages names themselves** as their packager: the
`deb` files' `Maintainer` field and changelog carry it. Give it as
`--maintainer "Name <email>"` or in `BEEBEEP_PACKAGE_MAINTAINER`, the
option winning; without either the script stops before it builds
anything. `scripts/deploy_linux_ubuntu2204.sh` takes the same option and
variable and passes the name on into its namespace. A package you build
is yours, never the author's: the author's own releases set the variable
on his own machine.

Every client package carries the call plugin, `plugins/call/`, and the
screen share plugin, `plugins/screenshare/`, and the script signs both with
the plugin signing key that `BEEBEEP_PLUGIN_SIGNING_KEY` names (by default
`~/.config/beebeep/plugin-signing-key.pem`). Without that key the script
stops before it builds anything, because BeeBEEP refuses an unsigned plugin
and the packages would have no calls and no screen sharing. It checks each
package with `sdk/sign_plugin.sh verify-embedded`, which needs only the
public key inside BeeBEEP; run it yourself on a library to check its
signature. `scripts/deploy_linux_ubuntu2204.sh`, the release recipe, takes
`--signing-key FILE` and mounts that key read-only inside its namespace.

`--unsigned-plugins` builds the packages without signing their plugins.
It is a build check for continuous integration and **never for
distribution**: every normal installation refuses an unsigned plugin, so
those packages have no calls and no screen sharing. They go into a folder
named `unsigned-plugins-NOT-FOR-DISTRIBUTION`.

## Android

1. Install Qt 6.12 with the Android kit for your ABI, for example
   `android_arm64_v8a`.
2. Install a JDK 17 or newer, and the Android SDK with the command-line
   tools, the platform tools, the build tools and the NDK that your Qt kit
   names. The target SDK is 36, the minimum SDK 28 (Qt 6.12's own).
3. Put the prebuilt OpenSSL libraries of the `android_openssl` project in
   `$ANDROID_SDK_ROOT/android_openssl`, or name their folder in
   `ANDROID_OPENSSL_PATH`. Qt Creator's Android settings have a button that
   downloads them. CMake stops if it does not find them.
4. Set `ANDROID_SDK_ROOT` in the shell that runs CMake, then configure with
   the `qt-cmake` of the Android kit and build the package:

   ```bash
   export ANDROID_SDK_ROOT=/path/to/Android/Sdk
   /path/to/Qt/6.12.1/android_arm64_v8a/bin/qt-cmake -S . -B build -G Ninja
   cmake --build build --target apk
   ```

The application id is `net.beebeep.beebeep`.

The audio libraries are optional on Android too. They do not change the
voice notes there, which record with Qt Multimedia. The call plugin is
built with them, but no package carries it yet. Build them once for each
ABI you build, with the NDK 27.2.12479018 that Qt 6.12 is built with:

```bash
export ANDROID_SDK_ROOT=/path/to/Android/Sdk
scripts/build_audio_libs.sh --android arm64-v8a   # or armeabi-v7a, x86_64, x86, all
```

The script finds the NDK in `$ANDROID_NDK_ROOT`, or in
`$ANDROID_SDK_ROOT/ndk/27.2.12479018`, and stops if it finds another
revision. It writes `~/Sources/beebeep-audio-libs/audio-libs-android-<abi>`,
the folder CMake looks in for the ABI of the configure.

## iOS

Build with the Qt kit for iOS, `ios_device` or `ios_simulator_arm64`, and
Xcode with its iOS platform installed (**Xcode** > **Settings** >
**Components**, or `xcodebuild -downloadPlatform iOS`). The OpenSSL
libraries of the macOS section are required here: CMake stops without
`BEEBEEP_OPENSSL_APPLE_DIR`. Qt 6.12 needs iOS 18 or later.

```bash
/path/to/Qt/6.12.1/ios_simulator_arm64/bin/qt-cmake -S . -B build -G Xcode \
      -DBEEBEEP_OPENSSL_APPLE_DIR=/path/to/openssl-apple/openssl-3.5.8
cmake --build build --config Debug --target beebeep
```

The bundle identifier is the CMake variable
`BEEBEEP_APPLE_BUNDLE_IDENTIFIER`, `net.beebeep.beebeep`.

To run on a device, configure with the `ios_device` kit and your own
development team, and let Xcode create the provisioning profile:

```bash
/path/to/Qt/6.12.1/ios_device/bin/qt-cmake -S . -B build-device -G Xcode \
      -DBEEBEEP_OPENSSL_APPLE_DIR=/path/to/openssl-apple/openssl-3.5.8 \
      -DBEEBEEP_IOS_DEVELOPMENT_TEAM=<your team id>
xcodebuild -project build-device/beebeep.xcodeproj -scheme beebeep -configuration Debug \
      -destination id=<device UDID> -allowProvisioningUpdates -allowProvisioningDeviceRegistration build
xcrun devicectl device install app --device <device id> build-device/Debug-iphoneos/beebeep.app
```

Left empty, `BEEBEEP_IOS_DEVELOPMENT_TEAM` (or the environment variable of
the same name) lets Qt take the first team of the accounts in Xcode's
settings. Signing is automatic: the first build needs the phone
connected and named as the destination, so that Xcode registers it with
the team and creates the profile (`cmake --build` names no device, and
fails with "Your team has no devices"); later builds can use
`cmake --build build-device --config Debug --target beebeep`. The app asks for
the Multicast Networking entitlement (`assets/ios/beebeep.entitlements`,
for BeeBEEP's discovery datagrams): enable that capability on your App
ID, or build with a bundle identifier of your own that has it.
`xcrun devicectl list devices` gives the device id, and
`xcrun devicectl device info details --device <device id>` its UDID.

