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

cmake_minimum_required(VERSION 3.22)

# -----------------------------------------------------------------------------
# Build type default
# -----------------------------------------------------------------------------
# Single-config generators (Ninja, Makefiles) need CMAKE_BUILD_TYPE set to
# something or it stays an empty string -- which silently builds with no
# optimization/debug flags at all, and (the actual symptom that surfaced
# this) is reported to IDEs as a configuration literally named "" rather
# than "Debug"/"Release", so a Qt Creator kit expecting to find a "Debug"
# configuration fails with "No Debug CMake configuration found". Multi-config
# generators (Visual Studio, Xcode) use CMAKE_CONFIGURATION_TYPES instead and
# must not have this forced on them.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type" FORCE)
endif()

# -----------------------------------------------------------------------------
# Version handling
# -----------------------------------------------------------------------------
set(VERSION_FILE "${CMAKE_CURRENT_SOURCE_DIR}/Version.txt")
if(EXISTS "${VERSION_FILE}")
  file(READ "${VERSION_FILE}" BEEBEEP_VERSION_RAW)
  string(STRIP "${BEEBEEP_VERSION_RAW}" BEEBEEP_VERSION)
  # Read at configure time: a change of version configures again, or an
  # incremental build would go on stamping the old one.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${VERSION_FILE}")
else()
  message(FATAL_ERROR "Version.txt not found!")
endif()

# The oldest macOS, before project(): it takes part in the compiler's configuration.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/AppleDeploymentTarget.cmake")

project(beebeep
  VERSION ${BEEBEEP_VERSION}
  DESCRIPTION "Offline-first P2P Messenger"
  LANGUAGES CXX C
)

# Objective-C++ for the few Apple APIs with no C interface (PowerSaveProbe_apple.mm).
if(APPLE)
  enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Generates compile_commands.json, which every clangd-based tool (IDE
# language servers included) needs to know this project's actual include
# paths and flags -- without it, they parse every file with zero Qt
# awareness, producing exactly the kind of bogus "QObject not found"
# diagnostics that turn out to mean nothing.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# -----------------------------------------------------------------------------
# Sanitizers (development builds only)
# -----------------------------------------------------------------------------
# BEEBEEP_SANITIZE is a comma-separated list handed to -fsanitize=, e.g.
# "address,undefined" (ASan + LeakSanitizer + UBSan) or "thread" (TSan,
# which cannot be combined with address). Applied to every target, fetched
# dependencies included, so it belongs in a separate build directory
# configured with -DBEEBEEP_SANITIZE=..., never in the everyday one.
# MSVC supports only "address" (no LeakSanitizer, no UBSan/TSan) and rejects
# /RTC1, which CMake puts in every Debug configuration, so it is stripped
# there.
set(BEEBEEP_SANITIZE "" CACHE STRING "Comma-separated sanitizers for a development build: address, undefined, thread (MSVC: address only)")
if(BEEBEEP_SANITIZE)
  if(BEEBEEP_SANITIZE MATCHES "thread" AND BEEBEEP_SANITIZE MATCHES "address")
    message(FATAL_ERROR "BEEBEEP_SANITIZE: thread and address cannot be combined")
  endif()
  if(MSVC)
    if(NOT BEEBEEP_SANITIZE STREQUAL "address")
      message(FATAL_ERROR "BEEBEEP_SANITIZE: MSVC supports only \"address\", got \"${BEEBEEP_SANITIZE}\"")
    endif()
    foreach(flags_var CMAKE_C_FLAGS_DEBUG CMAKE_CXX_FLAGS_DEBUG)
      string(REGEX REPLACE "/RTC[1csu]+" "" ${flags_var} "${${flags_var}}")
    endforeach()
    add_compile_options(/fsanitize=address)
    add_link_options(/INCREMENTAL:NO)
  else()
    add_compile_options(-fsanitize=${BEEBEEP_SANITIZE} -fno-omit-frame-pointer)
    add_link_options(-fsanitize=${BEEBEEP_SANITIZE})
  endif()
  message(STATUS "Sanitizers enabled: ${BEEBEEP_SANITIZE}")
endif()

# -----------------------------------------------------------------------------
# Qt Components Setup
# -----------------------------------------------------------------------------
# Minimum Qt version, one for every platform (no per-platform Qt versions,
# no `#if QT_VERSION` guards in the sources). Qt 6.12 is the LTS the project
# targets, and the first LTS carrying QFontDatabase's application emoji font
# API (6.9) and QSortFilterProxyModel::beginFilterChange() (6.10) the sources
# rely on; 6.12.1 at least, since 6.12.0's PipeWire audio backend crashes at
# the first QMediaDevices call where libpipewire has no client configuration.
# A project adding this one as a subdirectory reuses this variable.
set(BEEBEEP_QT_MIN_VERSION 6.12.1)

# Core Qt libraries required across all platforms
set(QT_COMPONENTS
  Core
  Gui
  Quick
  QuickControls2
  QuickDialogs2
  QuickEffectsPrivate
  QuickPrivate
  QuickTemplates2Private
  Qml
  Network
  Bluetooth
  Concurrent
  Svg
  Sql
  Multimedia
)

if(UNIX AND NOT APPLE AND NOT ANDROID)
  list(APPEND QT_COMPONENTS DBus)
endif()

# Widgets -- desktop only. Pulled in solely for QSystemTrayIcon/QMenu
# (SystemTrayController): QSystemTrayIcon has always lived in Qt Widgets,
# never Quick/Qml, and mobile OSes have no such concept at all. Nothing else
# in this project uses Widgets -- every actual screen stays QML.
if(NOT ANDROID AND NOT IOS)
  list(APPEND QT_COMPONENTS Widgets)
endif()

# The mini-app runtime: a loopback web server and the plugin bridge over a
# WebSocket. ON builds it into core (Qt HTTP Server and Qt WebSockets needed:
# they link Core and Network only); OFF compiles every mini-app piece out and
# drops both links -- a relay-only package's choice, the loader and the
# runtime being the GUI executable's alone. The build with this OFF must stay
# green, as the legacy bridge's.
option(BEEBEEP_USE_MINI_APPS "Run HTML5 mini-app bundles as plugins (Qt HTTP Server, Qt WebSockets)" ON)
if(BEEBEEP_USE_MINI_APPS)
  list(APPEND QT_COMPONENTS HttpServer WebSockets)
endif()

# The private Qt modules used are chosen: Qt's configure warning about each says nothing to an outside builder.
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 ${BEEBEEP_QT_MIN_VERSION} REQUIRED COMPONENTS ${QT_COMPONENTS})

# The web view a mini-app's page is shown in, inside the GUI executable only
# (the system's view on Android, iOS, macOS and Windows; Qt WebEngine's on
# Linux, an add-on the package may not carry -- MiniAppViewBackend). A Qt
# install without the module builds without it: the page then goes to the
# system browser.
set(BEEBEEP_HAS_WEBVIEW OFF)
if(BEEBEEP_USE_MINI_APPS)
  find_package(Qt6 ${BEEBEEP_QT_MIN_VERSION} QUIET OPTIONAL_COMPONENTS WebView)
  if(TARGET Qt6::WebView)
    set(BEEBEEP_HAS_WEBVIEW ON)
  endif()
endif()

# Doxygen docs are only generated on Linux desktop -- keeping them off
# Windows/macOS/mobile avoids having to get that toolchain configured on
# every other platform for no benefit.
if(UNIX AND NOT APPLE AND NOT ANDROID)
  set(BEEBEEP_LINUX_DESKTOP ON)
else()
  set(BEEBEEP_LINUX_DESKTOP OFF)
endif()

# lrelease runs on every desktop build that finds Qt's LinguistTools: Linux,
# macOS and Windows alike, so whichever machine a translation is edited on
# compiles it. Optional: a Qt install without the tools still builds,
# embedding the committed .qm files.
# Host build tool (separated for cross-compilation safety).
if(NOT ANDROID AND NOT IOS)
  find_package(Qt6 ${BEEBEEP_QT_MIN_VERSION} QUIET OPTIONAL_COMPONENTS LinguistTools)
endif()

qt_policy(SET QTP0002 NEW)
qt_policy(SET QTP0004 NEW)

# -----------------------------------------------------------------------------
# Legacy bridge (talk to BeeBEEP 5.x peers during the migration)
# -----------------------------------------------------------------------------
# Everything bridge-only lives under src/legacy/, and every bridge-only line
# elsewhere sits inside #ifdef BEEBEEP_USE_LEGACY_BRIDGE, so the whole bridge
# can be deleted at its sunset. The build with this OFF must stay green at
# all times.
option(BEEBEEP_USE_LEGACY_BRIDGE "Talk to old BeeBEEP 5.x (Qt5) peers over their text protocol" ON)

# -----------------------------------------------------------------------------
# qtkeychain (OS keyring/credential-store backend for QtKeychainSecretStore)
# -----------------------------------------------------------------------------
# One small API over Secret Service/libsecret/KWallet (Linux), Credential
# Manager (Windows), Keystore (Android). Pinned to an exact tag, never a
# moving branch. BUILD_WITH_QT6 must be forced before qtkeychain's own
# CMakeLists.txt runs (it defaults to building against Qt5).
#
# **Deliberately not on macOS/iOS**: AppleKeychainSecretStore calls
# Security.framework directly there, since qtkeychain's Apple backend hangs
# any process without a Cocoa run loop. The version stays empty on Apple,
# which also keeps QtKeychain out of About.
#
# **Deliberately staying on 0.14.0, patched rather than bumped**: 0.14.0's
# Android backend casts Qt's JNI `Context` straight to `jobject`, which no
# longer compiles against Qt 6.12's type-safe JNI wrappers. The upstream fix
# only lands in 0.17.0, which brings a real, still-open regression instead
# (github.com/frankosterfeld/qtkeychain issues #303/#304): backend
# auto-detection calls a blocking `networkWallet()` D-Bus probe on every
# `ReadPasswordJob`/`WritePasswordJob`, freezing for ~25s on Linux/KWallet
# whenever kwalletd already has an unlock dialog open. 0.17.0 also changes
# the Windows Credential Manager key naming scheme (a documented breaking
# change for anything stored under 0.14.0). None of that is worth trading
# for the one Android cast fix, so the cast is patched on top of 0.14.0
# instead -- see cmake/patches/qtkeychain-0.14.0-android-jni-context-cast.patch,
# applied through cmake/ApplyPatchOnce.cmake so a reconfigure of an
# already-patched tree does not fail.
set(BEEBEEP_QTKEYCHAIN_VERSION "")
include(FetchContent)

if(NOT APPLE)
  set(BUILD_WITH_QT6 ON CACHE BOOL "" FORCE)
  set(BUILD_TEST_APPLICATION OFF CACHE BOOL "" FORCE)
  set(BUILD_TRANSLATIONS OFF CACHE BOOL "" FORCE)

  # The version is also shown in About (ThirdPartyComponents, see
  # BEEBEEP_QTKEYCHAIN_VERSION below).
  set(BEEBEEP_QTKEYCHAIN_VERSION "0.14.0")

  # The patch script gets git's full path rather than finding "git" on PATH:
  # on Windows Git for Windows is often not on PATH at all (only in Git Bash),
  # while FindGit still locates it.
  find_package(Git REQUIRED)
  FetchContent_Declare(qtkeychain
    GIT_REPOSITORY https://github.com/frankosterfeld/qtkeychain.git
    GIT_TAG v${BEEBEEP_QTKEYCHAIN_VERSION}
    PATCH_COMMAND ${CMAKE_COMMAND}
      -DGIT_EXECUTABLE=${GIT_EXECUTABLE}
      -DPATCH_FILE=${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/qtkeychain-0.14.0-android-jni-context-cast.patch
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyPatchOnce.cmake
  )
  FetchContent_MakeAvailable(qtkeychain)

  # qtkeychain only exports its install-tree include path
  # ($<INSTALL_INTERFACE:...>), not a build-tree one -- correct for how it
  # expects to be consumed (find_package() against an installed copy), but
  # this project consumes it in-tree via FetchContent instead, so the
  # consumer has to add the two build-tree locations by hand: keychain.h
  # lives at the fetched source root, qkeychain_export.h is generated into
  # the fetched target's own binary dir.
  set(QTKEYCHAIN_INCLUDE_DIRS ${qtkeychain_SOURCE_DIR} ${qtkeychain_BINARY_DIR})

  # **Renamed on Windows**: windeployqt takes any DLL named Qt6* for one of
  # Qt's own modules and reads it from Qt's folder, where qtkeychain's is
  # not -- the deploy stops. Linked through the target, nothing else knows
  # the file's name.
  if(WIN32)
    set_target_properties(qt6keychain PROPERTIES OUTPUT_NAME "beebeep-keychain")
  endif()
endif()

# zlib itself, for BoundedInflate: qUncompress() cannot bound what it inflates.
# Linux, Android, macOS and iOS ship it, the same libz Qt links there. Windows
# has none of its own: there, the zlib Qt bundles in Qt6Core.dll (prefixed
# z_inflate etc., headers in include/QtZlib). **Deliberately a private Qt
# module**: it is the zlib Qt itself carries, so one zlib in the process,
# nothing to download or deploy, updated with Qt. REQUIRED: a Qt built with
# -system-zlib has no such module, and configure stops saying so.
if(WIN32)
  find_package(Qt6 REQUIRED COMPONENTS ZlibPrivate)
  add_library(beebeep_zlib INTERFACE)
  target_link_libraries(beebeep_zlib INTERFACE Qt6::ZlibPrivate)
  add_library(ZLIB::ZLIB ALIAS beebeep_zlib)
else()
  find_package(ZLIB REQUIRED)
endif()

# -----------------------------------------------------------------------------
# Version.h generation
# -----------------------------------------------------------------------------
# Runs on every build (not just at configure time) so BEEBEEP_BUILD_NUMBER
# -- the git commit count, this project's equivalent of a Subversion-style
# per-checkout revision number -- stays accurate without a full reconfigure.
# See cmake/GenerateVersionInfo.cmake.
add_custom_target(generate_version_header ALL
  COMMAND ${CMAKE_COMMAND}
    -DSRC_TEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/src/Version.h.in
    -DDST_HEADER=${CMAKE_CURRENT_BINARY_DIR}/Version.h
    -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DPROJECT_VERSION=${PROJECT_VERSION}
    -DPROJECT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    -DPROJECT_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    -DPROJECT_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateVersionInfo.cmake
  BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/Version.h
  COMMENT "Generating Version.h (build number from git)"
  VERBATIM
)

# -----------------------------------------------------------------------------
# Core Sources Definition
# -----------------------------------------------------------------------------
# Everything under src/core (and src/legacy below) is built once, as the
# static library `core` (target defined further down), and linked by beebeep
# and by every test executable.
set(CORE_SOURCES
  src/core/ChatArchive.h
  src/core/ChatArchiveContent.h
  src/core/ChatArchiveContent.cpp
  src/core/ChatArchiveImportItem.h
  src/core/ChatArchiveImportResult.h
  src/core/ChatArchiveLink.h
  src/core/ChatArchiveLink.cpp
  src/core/ChatArchiveLinkedChat.h
  src/core/ChatArchiveMarkup.h
  src/core/ChatArchiveMedia.h
  src/core/ChatArchiveService.h
  src/core/ChatArchiveService.cpp
  src/core/ChatDraft.h
  src/core/ChatDraft.cpp
  src/core/ChatMention.h
  src/core/ChatMentionScanner.h
  src/core/ChatMentionScanner.cpp
  src/core/ChatTextSearch.h
  src/core/ChatTextSearch.cpp
  src/core/TextFold.h
  src/core/TextFold.cpp
  src/core/NameSearch.h
  src/core/NameSearch.cpp
  src/core/ChatWebAddress.h
  src/core/ChatWebAddress.cpp
  src/core/ChatHistorySearch.h
  src/core/ChatHistorySearch.cpp
  src/core/ChatHistorySearchInput.h
  src/core/ChatMessage.h
  src/core/ChatMessage.cpp
  src/core/AnnouncerKey.h
  src/core/AnnouncerKey.cpp
  src/core/ChatMessagePublicSender.h
  src/core/ChatMessagePublicSender.cpp
  src/core/ChatMessageAttachment.h
  src/core/ChatMessagePayload.h
  src/core/ChatMessagePayload.cpp
  src/core/ChatMessageReadPayload.h
  src/core/ChatMessageReadPayload.cpp
  src/core/ChatMessageReadRequestPayload.h
  src/core/ChatMessageReadRequestPayload.cpp
  src/core/ChatMessageReceiptPayload.h
  src/core/ChatMessageReceiptPayload.cpp
  src/core/ChatMessageReaction.h
  src/core/ChatMessageReactionPayload.h
  src/core/ChatMessageReactionPayload.cpp
  src/core/ChatMessageEditPayload.h
  src/core/ChatMessageEditPayload.cpp
  src/core/ChatMessageDeletePayload.h
  src/core/ChatMessageDeletePayload.cpp
  src/core/ChatMessageChangeAckPayload.h
  src/core/ChatMessageChangeAckPayload.cpp
  src/core/MessageChangeConfig.h
  src/core/MessageChangeConfigStore.h
  src/core/MessageChangeConfigStore.cpp
  src/core/SmartMessageChange.h
  src/core/SmartMessageChange.cpp
  src/core/ChatPoll.h
  src/core/ChatPoll.cpp
  src/core/ChatPollVote.h
  src/core/ChatPollBallot.h
  src/core/ChatPollBallot.cpp
  src/core/ChatPollElector.h
  src/core/ChatPollElector.cpp
  src/core/ChatPollBlock.h
  src/core/ChatPollBlock.cpp
  src/core/ChatTextFormat.h
  src/core/ChatTextFormat.cpp
  src/core/WireText.h
  src/core/WireText.cpp
  src/core/WireString.h
  src/core/WireString.cpp
  src/core/RelayReplayCounter.h
  src/core/RelayReplayCounter.cpp
  src/core/RelayReplayWindow.h
  src/core/RelayReplayWindow.cpp
  src/core/WireFlags.h
  src/core/WireList.h
  src/core/WireList.cpp
  src/core/PreferencesExchange.h
  src/core/PreferencesExchange.cpp
  src/core/DefaultChatPreview.h
  src/core/DefaultChatPreview.cpp
  src/core/SmartDefaultChatPlacement.h
  src/core/SmartDefaultChatPlacement.cpp
  src/core/ChatPollVotePayload.h
  src/core/ChatPollVotePayload.cpp
  src/core/ChatPollClosePayload.h
  src/core/ChatPollClosePayload.cpp
  src/core/SmartPollRules.h
  src/core/SmartPollRules.cpp
  src/core/ColorPalette.h
  src/core/ColorPalette.cpp
  src/core/CommandLineArguments.h
  src/core/CommandLineOptions.h
  src/core/CommandLineOptions.cpp
  src/core/CommitStamp.h
  src/core/CommitStamp.cpp
  src/core/Connection.h
  src/core/Connection.cpp
  src/core/LinkMessageGate.h
  src/core/LinkMessageGate.cpp
  src/core/SmartNewestPace.h
  src/core/SmartNewestPace.cpp
  src/core/PresenceStatus.h
  src/core/PeerPresence.h
  src/core/PresenceStatusPayload.h
  src/core/PresenceStatusPayload.cpp
  src/core/CorePresence.cpp
  src/core/ConnectionSocket.h
  src/core/ConnectionSocket.cpp
  src/core/FrameLimits.h
  src/core/FrameLimits.cpp
  src/core/FrameCompression.h
  src/core/FrameCompression.cpp
  src/core/BoundedInflate.h
  src/core/BoundedInflate.cpp
  src/core/SmartFrameCompression.h
  src/core/SmartFrameCompression.cpp
  src/core/BeepFileCheck.h
  src/core/BeepFileCheck.cpp
  src/core/BeepSoundNames.h
  src/core/CoreBeepSound.cpp
  src/core/BackupChunkSeal.h
  src/core/BackupChunkSeal.cpp
  src/core/BackupCopies.h
  src/core/BackupCopies.cpp
  src/core/BackupExport.h
  src/core/BackupExport.cpp
  src/core/BackupExportResult.h
  src/core/BackupRestore.h
  src/core/BackupRestore.cpp
  src/core/BackupRestoreResult.h
  src/core/BackupRestoreAtStart.h
  src/core/BackupRestoreAtStart.cpp
  src/core/PasswordFile.h
  src/core/PasswordFile.cpp
  src/core/BackupTarget.h
  src/core/BackupTarget.cpp
  src/core/SecretPortability.h
  src/core/SecretPortability.cpp
  src/core/BackupEntryKind.h
  src/core/BackupFileFailure.h
  src/core/BackupFileFormat.h
  src/core/BackupFileFormat.cpp
  src/core/BackupFileReader.h
  src/core/BackupFileReader.cpp
  src/core/BackupFileWriter.h
  src/core/BackupFileWriter.cpp
  src/core/BackupInfoPayload.h
  src/core/BackupInfoPayload.cpp
  src/core/BackupSecretsPayload.h
  src/core/BackupSecretsPayload.cpp
  src/core/BackupSettingsPayload.h
  src/core/BackupSettingsPayload.cpp
  src/core/LinkFrameSeal.h
  src/core/LinkFrameSeal.cpp
  src/core/ConnectionSocketConfig.h
  src/core/ConnectionSocketConfigStore.h
  src/core/ConnectionSocketConfigStore.cpp
  src/core/HelloPayload.h
  src/core/HelloPayload.cpp
  src/core/IdentityInUseKind.h
  src/core/ProcessRunId.h
  src/core/ProcessRunId.cpp
  src/core/LinkRetireProtocol.h
  src/core/LinkRetireProtocol.cpp
  src/core/PeerCheckProtocol.h
  src/core/PeerCheckProtocol.cpp
  src/core/BluetoothLinkInterface.h
  src/core/BluetoothConnectionSocketConfig.h
  src/core/BluetoothConnectionSocket.h
  src/core/BluetoothConnectionSocket.cpp
  src/core/BluetoothHelloPayload.h
  src/core/BluetoothHelloPayload.cpp
  src/core/LinkHelloPayload.h
  src/core/LinkHelloPayload.cpp
  src/core/LinkConfirmationKey.h
  src/core/LinkConfirmationKey.cpp
  src/core/LinkHandshake.h
  src/core/LinkHandshake.cpp
  src/core/BluetoothHelloStampGuard.h
  src/core/BluetoothHelloStampGuard.cpp
  src/core/HandshakeFrame.h
  src/core/HandshakeFrame.cpp
  src/core/BluetoothConnection.h
  src/core/BluetoothConnection.cpp
  src/core/BluetoothSearchProblem.h
  src/core/SearchAskedBy.h
  src/core/BluetoothSearchProblemWords.h
  src/core/BluetoothSearchProblemWords.cpp
  src/core/BluetoothLinkObserverInterface.h
  src/core/BluetoothPeripheralBackendInterface.h
  src/core/BluetoothCentralBackendInterface.h
  src/core/BluetoothWriteProof.h
  src/core/BluetoothWriteProof.cpp
  src/core/BluetoothGattWriter.h
  src/core/BluetoothGattWriter.cpp
  src/core/BluetoothGattServiceInterface.h
  src/core/BluetoothGattService.h
  src/core/BluetoothGattService.cpp
  src/core/BluetoothGattWriteQueue.h
  src/core/BluetoothGattWriteQueue.cpp
  src/core/BluetoothNotifyPacer.h
  src/core/BluetoothNotifyPacer.cpp
  src/core/BluetoothLocalDeviceInterface.h
  src/core/BluetoothLocalDevice.h
  src/core/BluetoothLocalDevice.cpp
  src/core/BluetoothAdapterWatch.h
  src/core/BluetoothAdapterWatch.cpp
  src/core/BluetoothAdvertiser.h
  src/core/BluetoothAdvertiser.cpp
  src/core/BluetoothDiscoverer.h
  src/core/BluetoothDiscoverer.cpp
  src/core/BluetoothMtuSourceInterface.h
  src/core/BlueZMtuSource.h
  src/core/BlueZMtuSource.cpp
  src/core/BlueZAdvertisements.h
  src/core/BlueZAdvertisements.cpp
  src/core/BluetoothManager.h
  src/core/BluetoothManager.cpp
  src/core/Core.h
  src/core/Core.cpp
  src/core/CoreUser.cpp
  src/core/CoreSetAside.cpp
  src/core/CoreUpdate.cpp
  src/core/CoreGroup.cpp
  src/core/CoreConnection.cpp
  src/core/CoreChat.cpp
  src/core/CoreMessageChange.cpp
  src/core/CorePoll.cpp
  src/core/CoreFileTransfer.cpp
  src/core/CoreBootstrap.h
  src/core/CoreBootstrap.cpp
  src/core/CoreServices.h
  src/core/CoreServices.cpp
  src/core/CoreState.h
  src/core/CoreStateApp.h
  src/core/CoreStateApp.cpp
  src/core/CoreStateChats.h
  src/core/CoreStateChats.cpp
  src/core/CoreStatePlugins.h
  src/core/CoreStatePlugins.cpp
  src/core/CoreStateNetwork.h
  src/core/CoreStateNetwork.cpp
  src/core/CoreStatePreviewSource.h
  src/core/CoreStatePreviewSource.cpp
  src/core/CoreStateSettings.h
  src/core/CoreStateSettings.cpp
  src/core/CoreStateUsers.h
  src/core/CoreStateUsers.cpp
  src/core/CoreThread.h
  src/core/CoreThread.cpp
  src/core/CoreThreadWait.h
  src/core/CoreThreadWait.cpp
  src/core/ThreadHandOff.h
  src/core/HandedFutureWatcher.h
  src/core/UserFacts.h
  src/core/ChatArchiveRules.h
  src/core/ChatFactsSource.h
  src/core/CoreChatFactsSource.h
  src/core/CoreChatFactsSource.cpp
  src/core/CoreStateChatFactsSource.h
  src/core/CoreStateChatFactsSource.cpp
  src/core/ChatPreviewSource.h
  src/core/CoreChatPreviewSource.h
  src/core/CoreChatPreviewSource.cpp
  src/core/CorePublication.h
  src/core/CorePublisher.h
  src/core/CorePublisher.cpp
  src/core/CorePublisherApp.cpp
  src/core/CorePublisherChats.cpp
  src/core/CorePublisherPlugins.cpp
  src/core/CorePublisherNetwork.cpp
  src/core/CorePublisherSettings.cpp
  src/core/CorePublisherUsers.cpp
  src/core/CoreLease.cpp
  src/core/CoreLanFromBluetooth.cpp
  src/core/CoreBluetooth.cpp
  src/core/CoreMesh.cpp
  src/core/CoreTypes.h
  src/core/TrustSource.h
  src/core/DatabaseInterface.h
  src/core/DatabaseOpenFailure.h
  src/core/DatabaseOpenFailureWords.h
  src/core/DatabaseOpenFailureWords.cpp
  src/core/DatabaseCipher.h
  src/core/DatabaseCipher.cpp
  src/core/DatabaseSealContext.h
  src/core/DatabaseSealContext.cpp
  src/core/DatabaseConnection.h
  src/core/DatabaseConnection.cpp
  src/core/DeleteMeasure.h
  src/core/DeleteMeasure.cpp
  src/core/DeleteTaskLog.h
  src/core/DeleteTaskLog.cpp
  src/core/DatabaseSavepoint.h
  src/core/DatabaseSavepoint.cpp
  src/core/DatabaseMain.h
  src/core/DatabaseMain.cpp
  src/core/DatabaseTaskRunner.h
  src/core/DatabaseWrite.h
  src/core/DatabaseTaskRunner.cpp
  src/core/PendingUserSaves.h
  src/core/PendingUserSaves.cpp
  src/core/DatabaseCache.h
  src/core/DatabaseCache.cpp
  src/core/DiskSync.h
  src/core/DiskSync.cpp
  src/core/DiskSpace.h
  src/core/DiskSpace.cpp
  src/core/ChatMessageSaveOutcome.h
  src/core/ChatForwardItem.h
  src/core/AttachmentForwardSource.h
  src/core/ForwardedAttachmentOrigin.h
  src/core/SmartForwardSource.h
  src/core/SmartForwardSource.cpp
  src/core/ChatMessageReadMark.h
  src/core/UnreadCounts.h
  src/core/ChatMessageReceiptReason.h
  src/core/ChatMessageReceiptSummary.h
  src/core/ChatMessageReceiptUpdate.h
  src/core/GivenUpOwedAct.h
  src/core/ChatMessageWithdrawalReason.h
  src/core/DatabaseHeldOperation.h
  src/core/DatabaseFlushResult.h
  src/core/FileTransferHold.h
  src/core/FileTransferState.h
  src/core/FileTransferRecord.h
  src/core/FileTransferLookupBatcher.h
  src/core/FileTransferLookupBatcher.cpp
  src/core/FileTransferRequestPayload.h
  src/core/FileTransferRequestPayload.cpp
  src/core/FileChunkPayload.h
  src/core/FileChunkPayload.cpp
  src/core/FileChunkAckPayload.h
  src/core/FileChunkAckPayload.cpp
  src/core/FileTransferControlPayload.h
  src/core/FileTransferControlPayload.cpp
  src/core/FileTransferPreparationResult.h
  src/core/FileTransferPreparationWords.h
  src/core/FileTransferPreparationWords.cpp
  src/core/FileTransferPreparer.h
  src/core/FileTransferPreparer.cpp
  src/core/FileMimeType.h
  src/core/FileMimeType.cpp
  src/core/SendSourceCheck.h
  src/core/SendSourceCheck.cpp
  src/core/WindowsDroppedEnding.h
  src/core/WindowsDroppedEnding.cpp
  src/core/FileTransferDestination.h
  src/core/FileTransferDestination.cpp
  src/core/FileTransferIOWorker.h
  src/core/FileTransferIOWorker.cpp
  src/core/Group.h
  src/core/Group.cpp
  src/core/GroupManager.h
  src/core/GroupManager.cpp
  src/core/ConsoleCloseReason.h
  src/core/ConsoleConfig.h
  src/core/ConsoleConfigStore.h
  src/core/ConsoleConfigStore.cpp
  src/core/ConsoleCloseReasonWords.h
  src/core/ConsoleCloseReasonWords.cpp
  src/core/GroupRefusal.h
  src/core/GroupRefusalWords.h
  src/core/GroupRefusalWords.cpp
  src/core/GroupPayload.h
  src/core/GroupPayload.cpp
  src/core/GroupDigest.h
  src/core/GroupDigest.cpp
  src/core/GroupDigestPayload.h
  src/core/GroupDigestPayload.cpp
  src/core/GroupNotMemberPayload.h
  src/core/GroupNotMemberPayload.cpp
  src/core/GroupRequestPayload.h
  src/core/GroupRequestPayload.cpp
  src/core/LinkStaticKeyInterface.h
  src/core/E2ELinkStaticKey.h
  src/core/E2ELinkStaticKey.cpp
  src/core/LinkIdentityProof.h
  src/core/LinkIdentityProof.cpp
  src/core/HkdfSha256.h
  src/core/HkdfSha256.cpp
  src/core/Argon2id.h
  src/core/Argon2id.cpp
  src/core/Argon2idFailure.h
  src/core/Pbkdf2Sha256.h
  src/core/Pbkdf2Sha256.cpp
  src/core/X25519Utils.h
  src/core/X25519Utils.cpp
  src/core/NoisePattern.h
  src/core/NoiseCipherState.h
  src/core/NoiseCipherState.cpp
  src/core/NoiseSymmetricState.h
  src/core/NoiseSymmetricState.cpp
  src/core/NoiseHandshake.h
  src/core/NoiseHandshake.cpp
  src/core/Ed25519Utils.h
  src/core/Ed25519Utils.cpp
  src/core/SigningIdentity.h
  src/core/SigningIdentity.cpp
  src/core/SigningLabels.h
  src/core/IdentityBinding.h
  src/core/IdentityBinding.cpp
  src/core/SignedPayloadLayout.h
  src/core/SignedPayloadLayout.cpp
  src/core/E2EIdentityKeyExchange.h
  src/core/E2EIdentityKeyExchange.cpp
  src/core/E2EIdentityStore.h
  src/core/E2EIdentityStore.cpp
  src/core/EncryptedFileSecretStore.h
  src/core/EncryptedFileSecretStore.cpp
  src/core/MasterSecretFile.h
  src/core/MasterSecretFile.cpp
  src/core/LocalIdentity.h
  src/core/WindowsAccountFacts.h
  src/core/LocalIdentity.cpp
  src/core/DirectoryNames.h
  src/core/DirectoryNamesAsker.h
  src/core/DirectoryNamesAsker.cpp
  src/core/DisplayNameRule.h
  src/core/DisplayNameRule.cpp
  src/core/LocalDisplayName.h
  src/core/LocalDisplayName.cpp
  src/core/LegacyIdentityFacts.h
  src/core/LocalIdentityResolution.h
  src/core/LocalIdentityStore.h
  src/core/LocalIdentityStore.cpp
  src/core/SeparateIdentity.h
  src/core/SeparateIdentity.cpp
  src/core/SecretStoreInterface.h
  src/core/NoKeyringSecretStore.h
  src/core/NoKeyringSecretStore.cpp
  src/core/QSettingsSecretStore.h
  src/core/QSettingsSecretStore.cpp
  src/core/SettingsPortability.h
  src/core/SettingsPortability.cpp
  src/core/MasterSecretStore.h
  src/core/MasterSecretStore.cpp
  src/core/KeychainMasterSecret.h
  src/core/KeychainMasterSecret.cpp
  src/core/MasterSecretPayload.h
  src/core/MasterSecretPayload.cpp
  src/core/DefaultFolderIdentityKeeper.h
  src/core/DefaultFolderIdentityKeeper.cpp
  src/core/DatabasePasswordStore.h
  src/core/DatabasePasswordStore.cpp
  src/core/NetworkPasswordStore.h
  src/core/NetworkPasswordStore.cpp
  src/core/DataFolderPath.h
  src/core/DataFolderPath.cpp
  src/core/SignInFolders.h
  src/core/SignInFolders.cpp
  src/core/RemoteFileName.h
  src/core/RemoteFileName.cpp
  src/core/RemovalFromList.h
  src/core/RunMarker.h
  src/core/RunMarker.cpp
  src/core/BoundedThreadStop.h
  src/core/ThreadsLeftRunning.h
  src/core/ThreadsLeftRunning.cpp
  src/core/ProcessEnd.h
  src/core/ProcessEnd.cpp
  src/core/MainThreadStage.h
  src/core/MainThreadStage.cpp
  src/core/MainThreadBacktrace.h
  src/core/MainThreadBacktrace.cpp
  src/core/RunMarkerFacts.h
  src/core/RunnableFileType.h
  src/core/RunnableFileType.cpp
  src/core/HttpsAddress.h
  src/core/HttpsAddress.cpp
  src/core/WindowsDeviceName.h
  src/core/DataFolderMove.h
  src/core/DataFolderMove.cpp
  src/core/FolderAccess.h
  src/core/FolderAccess.cpp
  src/core/PortableMode.h
  src/core/PortableMode.cpp
  src/core/PrivateFolder.h
  src/core/PrivateFolder.cpp
  src/core/RcPolicy.h
  src/core/RcPolicy.cpp
  src/core/RcKey.h
  src/core/RcParameterSection.h
  src/core/RcParameterLayer.h
  src/core/RcParameterLayer.cpp
  src/core/FileTransferPolicy.h
  src/core/FileTransferPolicyWords.h
  src/core/FileTransferPolicyWords.cpp
  src/core/FileTransferPolicy.cpp
  src/core/ExecutableFolder.h
  src/core/ExecutableFolder.cpp
  src/core/RcFile.h
  src/core/RcFile.cpp
  src/core/RcFileLine.h
  src/core/RcKeys.h
  src/core/RcKeys.cpp
  src/core/LegacyRcKey.h
  src/core/LegacyRcKeys.h
  src/core/LegacyRcKeys.cpp
  src/core/BeeHostsFile.h
  src/core/BeeHostsFile.cpp
  src/core/HostsPolicy.h
  src/core/ListedHostsPolicy.h
  src/core/ListedHostsPolicy.cpp
  src/core/LocalUserStore.h
  src/core/LocalUserStore.cpp
  src/core/Log.h
  src/core/Log.cpp
  src/core/LogDayExcerpt.h
  src/core/LogDayExcerpt.cpp
  src/core/LogText.h
  src/core/LogText.cpp
  src/core/PanicLogCategories.h
  src/core/PanicLogCategories.cpp
  src/core/SetAside.h
  src/core/SetAside.cpp
  src/core/SetAsideEntry.h
  src/core/SetAsideReason.h
  src/core/Message.h
  src/core/Message.cpp
  src/core/Notification.h
  src/core/Notification.cpp
  src/core/InboxMessageManager.h
  src/core/InboxMessageManager.cpp
  src/core/OutboxEntry.h
  src/core/OutboxMessageManager.h
  src/core/OutboxMessageManager.cpp
  src/core/ConsoleCommandManager.h
  src/core/CommandManager.h
  src/core/CommandArgumentType.h
  src/core/CommandValueShape.h
  src/core/CommandReplyCode.h
  src/core/CommandReplyCodeWords.h
  src/core/CommandReplyCodeWords.cpp
  src/core/ConsoleScope.h
  src/core/ConsoleEvent.h
  src/core/ConsoleEventWords.h
  src/core/ConsoleEventWords.cpp
  src/core/ConsoleScopeWords.h
  src/core/ConsoleScopeWords.cpp
  src/core/ConsoleFileRoot.h
  src/core/ConsoleFileRoot.cpp
  src/core/ConsoleFileRootRefusal.h
  src/core/ConsoleFileRootRules.h
  src/core/ConsoleFileRootRules.cpp
  src/core/ConsoleFolderState.h
  src/core/ConsoleFolderSetting.h
  src/core/ConsoleFolderSetting.cpp
  src/core/ConsolePasswordFile.h
  src/core/ConsolePasswordFile.cpp
  src/core/ConsoleAuthPause.h
  src/core/ConsoleAuthPause.cpp
  src/core/ConsoleServerConfig.h
  src/core/ConsoleSocketPlace.h
  src/core/ConsoleSocketPlace.cpp
  src/core/LocalSocketPath.h
  src/core/LocalSocketPath.cpp
  src/core/ConsoleServer.h
  src/core/ConsoleGuiInterface.h
  src/core/ConsoleGuiAnswerRoute.h
  src/core/ConsoleGuiAnswerRoute.cpp
  src/core/ConsoleServer.cpp
  src/core/ConsoleFacts.h
  src/core/ConsoleFacts.cpp
  src/core/Random.h
  src/core/BluetoothBeaconId.h
  src/core/BluetoothBeaconId.cpp
  src/core/BluetoothMeshFraming.h
  src/core/BluetoothMeshFraming.cpp
  src/core/BluetoothBeaconMap.h
  src/core/BluetoothBeaconMap.cpp
  src/core/SmartBluetoothReadQueue.h
  src/core/SmartBluetoothReadQueue.cpp
  src/core/SmartBluetoothDutyCycle.h
  src/core/SmartBluetoothDutyCycle.cpp
  src/core/SmartBluetoothScanWatchdog.h
  src/core/SmartBluetoothScanWatchdog.cpp
  src/core/SmartBluetoothMeshLinks.h
  src/core/SmartBluetoothMeshLinks.cpp
  src/core/SmartPresenceSlots.h
  src/core/SmartPresenceSlots.cpp
  src/core/SmartMeshRoute.h
  src/core/SmartMeshRoute.cpp
  src/core/SmartMeshBeep.h
  src/core/SmartMeshBeep.cpp
  src/core/BluetoothRecognition.h
  src/core/BluetoothRecognition.cpp
  src/core/BluetoothLinkStart.h
  src/core/BluetoothRecognisedBy.h
  src/core/BluetoothRecognisedByWords.h
  src/core/BluetoothRecognisedByWords.cpp
  src/core/BluetoothDefaults.h
  src/core/NetworkAddress.h
  src/core/NetworkAddress.cpp
  src/core/KnownAddress.h
  src/core/FirstKeyToConfirm.h
  src/core/KnownAddressRetention.h
  src/core/KnownAddressRetention.cpp
  src/core/MessageRetention.h
  src/core/MessageRetention.cpp
  src/core/MessageRetentionClock.h
  src/core/MessageRetentionClock.cpp
  src/core/MessageRetentionSweep.h
  src/core/MessageRetentionCursor.h
  src/core/MessageRetentionBatch.h
  src/core/KeepMessagesHold.h
  src/core/KeepMessagesHold.cpp
  src/core/KeepMessagesStore.h
  src/core/KeepMessagesStore.cpp
  src/core/CoreMessageRetention.cpp
  src/core/WrittenAddress.h
  src/core/WrittenAddress.cpp
  src/core/HostEndpoint.h
  src/core/HostEndpoint.cpp
  src/core/AddedAddresses.h
  src/core/AddedAddresses.cpp
  src/core/AddedAddressRow.h
  src/core/AddedAddressRow.cpp
  src/core/AddressFieldReader.h
  src/core/AddressFieldReader.cpp
  src/core/HostToContact.h
  src/core/HostToContact.cpp
  src/core/BlockedUser.h
  src/core/NetworkDiscoveryProtocol.h
  src/core/NetworkDiscoveryProtocol.cpp
  src/core/DiscoveryDatagramKind.h
  src/core/DiscoveryDatagramRefusal.h
  src/core/NetworkStartProblem.h
  src/core/NetworkStartProblemWords.h
  src/core/NetworkStartProblemWords.cpp
  src/core/NetworkPasswordKeys.h
  src/core/NetworkPasswordKeys.cpp
  src/core/HelloSeal.h
  src/core/HelloSeal.cpp
  src/core/DiscoveryDatagramKey.h
  src/core/DiscoveryDatagramKey.cpp
  src/core/NodeClass.h
  src/core/LinkCapability.h
  src/core/LanEndpoint.h
  src/core/LanEndpointsPayload.h
  src/core/LanEndpointsPayload.cpp
  src/core/AnnounceBindingEntry.h
  src/core/AnnounceBindingPayload.h
  src/core/AnnounceBindingPayload.cpp
  src/core/AnnounceBindingTable.h
  src/core/AnnounceBindingTable.cpp
  src/core/OwnAnnounceScope.h
  src/core/SmartLanFromBluetooth.h
  src/core/SmartLanFromBluetooth.cpp
  src/core/SmartAttachmentQuality.h
  src/core/SmartAttachmentQuality.cpp
  src/core/SmartVoiceNoteRate.h
  src/core/SmartVoiceNoteRate.cpp
  src/core/LanFromBluetoothOutcome.h
  src/core/OwnLanAddresses.h
  src/core/OwnLanAddresses.cpp
  src/core/CircleRefusal.h
  src/core/CircleRefusalWords.h
  src/core/CircleRefusalWords.cpp
  src/core/PresetMessage.h
  src/core/PresetMessage.cpp
  src/core/PresetMessageList.h
  src/core/PresetMessageList.cpp
  src/core/NameCollator.h
  src/core/NameCollator.cpp
  src/core/PresetMessageRefusal.h
  src/core/PresetMessageRefusalWords.h
  src/core/PresetMessageRefusalWords.cpp
  src/core/CircleName.h
  src/core/CircleName.cpp
  src/core/CircleList.h
  src/core/CircleList.cpp
  src/core/CircleSight.h
  src/core/CircleSight.cpp
  src/core/GroupSightRule.h
  src/core/GroupSightRule.cpp
  src/core/OfficeSwitches.h
  src/core/OfficeSwitches.cpp
  src/core/OfficeOffer.h
  src/core/OfficeOffer.cpp
  src/core/CircleToken.h
  src/core/CircleToken.cpp
  src/core/CircleLinkToken.h
  src/core/CircleLinkToken.cpp
  src/core/CircleSubjectToken.h
  src/core/CircleSubjectToken.cpp
  src/core/SightDeclarationPayload.h
  src/core/LinkDeclaration.h
  src/core/LiveLinkWord.h
  src/core/KeptLinkWord.h
  src/core/SightDeclarationPayload.cpp
  src/core/CirclesHeard.h
  src/core/CirclesHeard.cpp
  src/core/FarSightTable.h
  src/core/FarSightTable.cpp
  src/core/OutOfSightRedials.h
  src/core/OutOfSightRedials.cpp
  src/core/PendingSightTable.h
  src/core/SightPeer.h
  src/core/PendingSightTable.cpp
  src/core/CirclesPolicy.h
  src/core/PublicAnnouncementsPolicy.h
  src/core/AnnouncePayload.h
  src/core/AnnouncePayload.cpp
  src/core/IdentityCardPayload.h
  src/core/IdentityCardPayload.cpp
  src/core/IdentityCardRequestPayload.h
  src/core/IdentityCardRequestPayload.cpp
  src/core/IdentityCardsPayload.h
  src/core/IdentityCardsPayload.cpp
  src/core/GroupAspectSigning.h
  src/core/GroupAspectSigning.cpp
  src/core/GroupTrailingAspect.h
  src/core/GroupInvitation.h
  src/core/GroupInvitationRecord.h
  src/core/GroupInvitationRecord.cpp
  src/core/GroupInvitationAnswer.h
  src/core/GroupInvitationAnswer.cpp
  src/core/GroupAcceptance.h
  src/core/GroupAcceptance.cpp
  src/core/GroupsConfig.h
  src/core/GroupMemberNames.h
  src/core/GroupMemberNames.cpp
  src/core/GroupRules.h
  src/core/GroupRules.cpp
  src/core/GroupsConfigStore.h
  src/core/GroupsConfigStore.cpp
  src/core/ByePayload.h
  src/core/ByePayload.cpp
  src/core/AnnounceCounter.h
  src/core/AnnounceCounter.cpp
  src/core/CompactEnvelopeKind.h
  src/core/CompactContentKind.h
  src/core/CompactShortId.h
  src/core/CompactShortId.cpp
  src/core/CompactPairKeys.h
  src/core/RelayEnvelopeKeys.h
  src/core/RelayEnvelopeKeys.cpp
  src/core/CompactPairKeys.cpp
  src/core/CompactMessageUuid.h
  src/core/CompactMessageUuid.cpp
  src/core/CompactMessageIdCounter.h
  src/core/CompactMessageIdCounter.cpp
  src/core/CompactTextPayload.h
  src/core/CompactTextPayload.cpp
  src/core/CompactBeepPayload.h
  src/core/CompactBeepPayload.cpp
  src/core/CompactAckPayload.h
  src/core/CompactAckPayload.cpp
  src/core/CompactPresencePayload.h
  src/core/CompactPresencePayload.cpp
  src/core/CompactLinkPresencePayload.h
  src/core/CompactLinkPresencePayload.cpp
  src/core/CompactSealedPayload.h
  src/core/CompactSealedPayload.cpp
  src/core/CompactSignedPayload.h
  src/core/CompactSignedPayload.cpp
  src/core/CompactPublicPayload.h
  src/core/CompactPublicPayload.cpp
  src/core/CompactAnnouncementPayload.h
  src/core/CompactAnnouncementPayload.cpp
  src/core/CompactTaggedPayload.h
  src/core/CompactTaggedPayload.cpp
  src/core/CompactFragmentPayload.h
  src/core/CompactFragmentPayload.cpp
  src/core/CompactReassembler.h
  src/core/CompactReassembler.cpp
  src/core/CompactTimeSlot.h
  src/core/CompactTimeSlot.cpp
  src/core/CompactPaddedSeal.h
  src/core/CompactPaddedSeal.cpp
  src/core/CompactPairKeysCache.h
  src/core/CompactPairKeysCache.cpp
  src/core/CompactInbox.h
  src/core/CompactInbox.cpp
  src/core/CompactOutbox.h
  src/core/CompactOutbox.cpp
  src/core/CompactAckQueue.h
  src/core/CompactAckQueue.cpp
  src/core/CompactMeshRouter.h
  src/core/CompactMeshRouter.cpp
  src/core/CompactPacketStore.h
  src/core/CompactPacketStore.cpp
  src/core/CompactSquareHavePayload.h
  src/core/CompactSquareHavePayload.cpp
  src/core/ByteTokenBucket.h
  src/core/ByteTokenBucket.cpp
  src/core/MeshSeenFilter.h
  src/core/MeshSeenFilter.cpp
  src/core/MeshConfig.h
  src/core/MeshConfigStore.h
  src/core/MeshConfigStore.cpp
  src/core/MeshStats.h
  src/core/MeshStats.cpp
  src/core/MeshStatsJson.h
  src/core/MeshStatsJson.cpp
  src/core/WakeConfig.h
  src/core/WakeConfigStore.h
  src/core/WakeConfigStore.cpp
  src/core/DiagnosticsConfig.h
  src/core/DiagnosticsConfigStore.h
  src/core/DiagnosticsConfigStore.cpp
  src/core/AnnounceConfig.h
  src/core/AnnounceConfigStore.h
  src/core/AnnounceConfigStore.cpp
  src/core/LocalAnnounce.h
  src/core/SmartAnnounceSchedule.h
  src/core/SmartAnnounceSchedule.cpp
  src/core/SmartAnnounceIdSchedule.h
  src/core/SmartAnnounceIdSchedule.cpp
  src/core/AnnounceId.h
  src/core/AnnounceId.cpp
  src/core/DiscoveryPeerMemory.h
  src/core/DiscoveryPeerMemory.cpp
  src/core/HeardAnnounce.h
  src/core/LeaseClaim.h
  src/core/LeaseClaim.cpp
  src/core/ReachabilityLeaseTable.h
  src/core/ReachabilityLeaseTable.cpp
  src/core/PresenceAnnouncer.h
  src/core/PresenceAnnouncer.cpp
  src/core/NetworkBroadcaster.h
  src/core/NetworkBroadcaster.cpp
  src/core/UnicastWriteResult.h
  src/core/NetworkMulticaster.h
  src/core/NetworkMulticaster.cpp
  src/core/EffortLevel.h
  src/core/EffortLevel.cpp
  src/core/KeepaliveClock.h
  src/core/KeepaliveClock.cpp
  src/core/KeepaliveConfig.h
  src/core/KeepaliveConfigStore.h
  src/core/KeepaliveConfigStore.cpp
  src/core/KeepaliveSchedule.h
  src/core/KeepaliveSchedule.cpp
  src/core/PingPong.h
  src/core/PingPong.cpp
  src/core/DialReason.h
  src/core/DialReason.cpp
  src/core/LinkByeReason.h
  src/core/LinkByeReason.cpp
  src/core/BuildKind.h
  src/core/LinkEncryptionRule.h
  src/core/LinkEncryptionRule.cpp
  src/core/DialOutcome.h
  src/core/DialOutcome.cpp
  src/core/DialEndFacts.h
  src/core/DialEndClassification.h
  src/core/DialEndClassification.cpp
  src/core/DatabaseConfig.h
  src/core/DatabaseConfigStore.h
  src/core/DatabaseConfigStore.cpp
  src/core/DefaultChatConfig.h
  src/core/DefaultChatConfigStore.h
  src/core/DefaultChatConfigStore.cpp
  src/core/DefaultChatName.h
  src/core/DefaultChatName.cpp
  src/core/DefaultChatRefusal.h
  src/core/DialConfig.h
  src/core/DialConfigStore.h
  src/core/DialConfigStore.cpp
  src/core/NetworkLimitsConfig.h
  src/core/NetworkLimitsConfigStore.h
  src/core/NetworkLimitsConfigStore.cpp
  src/core/OpenFileLimit.h
  src/core/OpenFileLimit.cpp
  src/core/PrefixReachabilityMemory.h
  src/core/PrefixReachabilityMemory.cpp
  src/core/SmartAutoAccept.h
  src/core/SmartAutoAccept.cpp
  src/core/BluetoothTurnedOff.h
  src/core/SmartGamesSwitch.h
  src/core/SmartGamesSwitch.cpp
  src/core/SmartDefaultChatCap.h
  src/core/SmartDefaultChatCap.cpp
  src/core/SmartDefaultChatPace.h
  src/core/SmartDefaultChatPace.cpp
  src/core/SmartStrangerChatPace.h
  src/core/SmartStrangerChatPace.cpp
  src/core/SmartNewIdentityPace.h
  src/core/SmartNewIdentityPace.cpp
  src/core/StrangerChatConfig.h
  src/core/StrangerChatConfigStore.h
  src/core/StrangerChatConfigStore.cpp
  src/core/SmartGossipAudience.h
  src/core/SmartGossipAudience.cpp
  src/core/SmartHeardUnreached.h
  src/core/SmartHeardUnreached.cpp
  src/core/SmartHelloRefusals.h
  src/core/SmartHelloRefusals.cpp
  src/core/SecretBytes.h
  src/core/SmartOtherPasswordHosts.h
  src/core/SmartOtherPasswordHosts.cpp
  src/core/DiscoveryWriteCounts.h
  src/core/SmartLocalNetworkReach.h
  src/core/SmartLocalNetworkReach.cpp
  src/core/SmartPasswordProtection.h
  src/core/SmartPasswordProtection.cpp
  src/core/SmartNewcomerDials.h
  src/core/SmartNewcomerDials.cpp
  src/core/SmartLegacyBeep.h
  src/core/SmartLegacyBeep.cpp
  src/core/SmartUnreachedAnswer.h
  src/core/SmartUnreachedAnswer.cpp
  src/core/SmartAnswerBudget.h
  src/core/SmartAnswerBudget.cpp
  src/core/SmartHostAddressChoice.h
  src/core/SmartHostAddressChoice.cpp
  src/core/SearchRunProgress.h
  src/core/SearchProgress.h
  src/core/SmartSearchProgress.h
  src/core/SmartSearchProgress.cpp
  src/core/SmartUnicastAnnounce.h
  src/core/SmartUnicastAnnounce.cpp
  src/core/SmartWaitingReason.h
  src/core/SmartWaitingReason.cpp
  src/core/SmartKeyChangeHold.h
  src/core/SmartKeyChangeHold.cpp
  src/core/SmartWaitingLine.h
  src/core/SmartWaitingLine.cpp
  src/core/WaitingLine.h
  src/core/WaitingReason.h
  src/core/WaitingRecipient.h
  src/core/WaitingMessages.h
  src/core/SmartDialer.h
  src/core/SmartDialer.cpp
  src/core/SmartSilenceJudge.h
  src/core/SmartSilenceJudge.cpp
  src/core/SmartPeerCheck.h
  src/core/SmartPeerCheck.cpp
  src/core/OutboxConfig.h
  src/core/ActiveDayCalendar.h
  src/core/ActiveDayCalendar.cpp
  src/core/BootClock.h
  src/core/BootClock.cpp
  src/core/ClockGuard.h
  src/core/ClockGuard.cpp
  src/core/LastWriterStamp.h
  src/core/LastWriterStamp.cpp
  src/core/SmartChatMessagePlacement.h
  src/core/SmartChatMessagePlacement.cpp
  src/core/SmartIdentityJudge.h
  src/core/SmartIdentityJudge.cpp
  src/core/SmartMemberCardRequests.h
  src/core/SmartMemberCardRequests.cpp
  src/core/SmartOutbox.h
  src/core/SmartOutbox.cpp
  src/core/SmartSendClass.h
  src/core/SmartSendClass.cpp
  src/core/LinkSendQueue.h
  src/core/LinkSendQueue.cpp
  src/core/GossipEntry.h
  src/core/GossipConfig.h
  src/core/GossipConfigStore.h
  src/core/GossipConfigStore.cpp
  src/core/GossipPayload.h
  src/core/GossipPayload.cpp
  src/core/PeerListDigestPayload.h
  src/core/PeerListDigestPayload.cpp
  src/core/RelayEnvelopePayload.h
  src/core/RelayEnvelopePayload.cpp
  src/core/RelayRoutingTable.h
  src/core/GossipHintTable.cpp
  src/core/RelayRoutingTable.cpp
  src/core/RelayRefusalPayload.h
  src/core/RelayRefusalPayload.cpp
  src/core/UnknownTypeNoticePayload.h
  src/core/UnknownTypeNoticePayload.cpp
  src/core/UnknownTypeLedger.h
  src/core/UnknownTypeLedger.cpp
  src/core/DeliveryClass.h
  src/core/PluginCapability.h
  src/core/PluginDataFraming.h
  src/core/PluginDataFraming.cpp
  src/core/PluginSessionControlPayload.h
  src/core/PluginSessionControlPayload.cpp
  src/core/PluginDataPayload.h
  src/core/PluginDataPayload.cpp
  src/core/PluginMode.h
  src/core/PluginManifest.h
  src/core/PluginParticipant.h
  src/core/PluginParticipantPath.h
  src/core/PluginSessionOption.h
  src/core/SendPriority.h
  src/core/SharedImageRefusal.h
  src/core/PluginSessionState.h
  src/core/PluginInterface.h
  src/core/PluginSessionInterface.h
  src/core/PluginHostInterface.h
  src/core/PluginGuiLink.h
  src/core/PluginSession.h
  src/core/PluginSession.cpp
  src/core/PluginOutboxEntry.h
  src/core/PluginOutboxEntry.cpp
  src/core/PluginConfig.h
  src/core/PluginConfigStore.h
  src/core/PluginConfigStore.cpp
  src/core/PluginSessionRuntime.h
  src/core/PluginHostSessionEndpoint.h
  src/core/PluginHostSessionEndpoint.cpp
  src/core/PluginHost.h
  src/core/PluginHost.cpp
  src/core/PluginInvitation.h
  src/core/PluginInvitation.cpp
  src/core/PluginInvitationAnswer.h
  src/core/PluginInvitationAnswer.cpp
  src/core/PluginMissedAttempt.h
  src/core/PluginMissedAttempt.cpp
  src/core/PluginInviteRecord.h
  src/core/PluginInviteRecord.cpp
  src/core/SmartPluginInvitePolicy.h
  src/core/PluginInviteCandidate.h
  src/core/PluginInviteOutcome.h
  src/core/PluginInvokeResult.h
  src/core/PluginSessionStateWatch.h
  src/core/PluginSessionStateWatch.cpp
  src/core/SmartPluginInvitePolicy.cpp
  src/core/EchoTestPlugin.h
  src/core/EchoTestPlugin.cpp
  src/core/EchoTestPluginSession.h
  src/core/EchoTestPluginSession.cpp
  src/core/EchoTestLiveProbe.h
  src/core/EchoTestLiveProbe.cpp
  src/core/LiveChannel.h
  src/core/LiveChannelFrameReceiver.h
  src/core/LiveChannelReceiverSlot.h
  src/core/LiveChannelReceiverSlot.cpp
  src/core/LiveChannelPairRecord.h
  src/core/LiveChannelPath.h
  src/core/LiveChannelFrame.h
  src/core/LiveChannelFrame.cpp
  src/core/LiveChannelReplayWindow.h
  src/core/LiveChannelReplayWindow.cpp
  src/core/LiveChannelSendKey.h
  src/core/LiveChannelSendKey.cpp
  src/core/LiveChannelSecretKeys.h
  src/core/LiveChannelSecretKeys.cpp
  src/core/LiveChannelReceiveKey.h
  src/core/LiveChannelReceiveKey.cpp
  src/core/LiveChannelPeer.h
  src/core/LiveChannelTransportInterface.h
  src/core/UdpLiveChannelTransport.h
  src/core/UdpLiveChannelTransport.cpp
  src/core/SmartLiveChannelPath.h
  src/core/SmartLiveChannelPath.cpp
  src/core/UdpLiveChannelWorker.h
  src/core/UdpLiveChannelWorker.cpp
  src/core/UdpLiveChannel.h
  src/core/UdpLiveChannel.cpp
  src/core/PluginPolicy.h
  src/core/PluginLoadNotice.h
  src/core/TranslatableText.h
  src/core/TranslatableText.cpp
  src/core/PluginManifestFile.h
  src/core/PluginManifestFile.cpp
  src/core/PluginId.h
  src/core/PluginId.cpp
  src/core/MiniAppInfo.h
  src/core/PluginSigningKey.h
  src/core/PluginTranslationSource.h
  src/core/PluginTranslator.h
  src/core/PluginTranslator.cpp
  src/core/PluginCopyFolder.h
  src/core/PluginCopyFolder.cpp
  src/core/PluginLoader.h
  src/core/PluginLoader.cpp
  src/core/PluginBridgeToken.h
  src/core/PluginBridgeToken.cpp
  src/core/PluginBridgeWords.h
  src/core/PluginBridgeWords.cpp
  src/core/PluginBridgeConnection.h
  src/core/PluginBridgeConnection.cpp
  src/core/PluginBridgeStreamConnection.h
  src/core/PluginBridgeStreamConnection.cpp
  src/core/PluginBridgeServer.h
  src/core/PluginBridgeServer.cpp
  src/core/ExternalAppLauncherInterface.h
  src/core/ProcessExternalAppLauncher.h
  src/core/ProcessExternalAppLauncher.cpp
  src/core/BridgeSessionEndpoint.h
  src/core/BridgeSessionEndpoint.cpp
  src/core/ExternalPluginEndpoint.h
  src/core/ExternalPluginEndpoint.cpp
  src/core/ExternalPlugin.h
  src/core/ExternalPlugin.cpp
  src/core/PeerLink.h
  src/core/PeerLink.cpp
  src/core/PeerLinkTable.h
  src/core/PeerLinkTable.cpp
  src/core/PeerWarnOnce.h
  src/core/PeerWarnOnce.cpp
  src/core/RedundantLinkSelector.h
  src/core/RedundantLinkSelector.cpp
  src/core/RelayEnvelopeDeduplicator.h
  src/core/RelayEnvelopeDeduplicator.cpp
  src/core/RelayEnvelopeHold.h
  src/core/RelayDrop.h
  src/core/RelayEnvelopeHold.cpp
  src/core/RelayEnvelopeTracker.h
  src/core/RelayEnvelopeTracker.cpp
  src/core/RelayRateLimiter.h
  src/core/RelayRateLimiter.cpp
  src/core/NetworkDefaults.h
  src/core/LanguageStore.h
  src/core/LanguageStore.cpp
  src/core/ListenPortStore.h
  src/core/ListenPortStore.cpp
  src/core/PinnedMessageStore.h
  src/core/PinnedMessageStore.cpp
  src/core/MutedChatStore.h
  src/core/MutedChatStore.cpp
  src/core/ArchivedChatStore.h
  src/core/ArchivedChatStore.cpp
  src/core/PngImage.h
  src/core/PngImage.cpp
  src/core/ChatLastReaction.h
  src/core/ChatActivity.h
  src/core/TypingIndicatorPayload.h
  src/core/TypingIndicatorPayload.cpp
  src/core/TextRules.h
  src/core/TextRules.cpp
  src/core/BirthDateRules.h
  src/core/BirthDateRules.cpp
  src/core/ProfileSharing.h
  src/core/ProfileSharing.cpp
  src/core/NetworkManager.h
  src/core/NetworkManager.cpp
  src/core/NetworkMonitor.h
  src/core/NetworkMonitor.cpp
  src/core/MessageTypeTraffic.h
  src/core/NetworkStatsSnapshot.h
  src/core/NetworkStats.h
  src/core/NetworkStats.cpp
  src/core/NetworkStatsJson.h
  src/core/NetworkStatsJson.cpp
  src/core/CrashPlatformFacts.h
  src/core/CrashSnapshot.h
  src/core/CrashSnapshot.cpp
  src/core/DeliberateCrash.h
  src/core/DeliberateCrash.cpp
  src/core/WindowsFaultEvent.h
  src/core/WindowsFaultEvent.cpp
  src/core/CrashReportEntry.h
  src/core/CrashReportStore.h
  src/core/CrashReportStore.cpp
  src/core/SupportFacts.h
  src/core/SupportFacts.cpp
  src/core/SupportFile.h
  src/core/SupportFile.cpp
  src/core/SupportRedaction.h
  src/core/SupportRedaction.cpp
  src/core/ZipWriter.h
  src/core/ZipWriter.cpp
  src/core/NetworkCategory.h
  src/core/SearchDistance.h
  src/core/SearchMechanisms.h
  src/core/LocalNetworks.h
  src/core/LocalNetworks.cpp
  src/core/JoinedNetwork.h
  src/core/LocalNetworkProbeInterface.h
  src/core/LocalNetworkProbe.h
  src/core/FirewallFacts.h
  src/core/FirewallFacts.cpp
  src/core/FirewallProbeInterface.h
  src/core/SmartFirewallJudge.h
  src/core/SmartFirewallJudge.cpp
  src/core/SmartCatalogueCheck.h
  src/core/SmartCatalogueCheck.cpp
  src/core/SmartUpdateNotice.h
  src/core/SmartUpdateNotice.cpp
  src/core/ReleaseFile.h
  src/core/ReleaseFile.cpp
  src/core/SystemProxyFactory.h
  src/core/SystemProxyFactory.cpp
  src/core/CatalogueEntry.h
  src/core/CatalogueFile.h
  src/core/CatalogueIconStore.h
  src/core/CatalogueIconStore.cpp
  src/core/CatalogueFile.cpp
  src/core/CatalogueCheckFacts.h
  src/core/CataloguePolicy.h
  src/core/CatalogueReader.h
  src/core/CatalogueReader.cpp
  src/core/ManifestFields.h
  src/core/ManifestFields.cpp
  src/core/SiteRequest.h
  src/core/SiteRequest.cpp
  src/core/UpdateChecker.h
  src/core/UpdateChecker.cpp
  src/core/UpdateCheckFacts.h
  src/core/UpdateCheckFacts.cpp
  src/core/DeviceName.h
  src/core/DeviceName.cpp
  src/core/InstallationPackage.h
  src/core/InstallationPackage.cpp
  src/core/UpdateConfig.h
  src/core/UpdateConfigStore.h
  src/core/UpdateConfigStore.cpp
  src/core/UpdatePolicy.h
  src/core/UpdateTrust.h
  src/core/UpdateOfflineKey.h
  src/core/UpdateFileSigner.h
  src/core/UpdateFileSignatures.h
  src/core/UpdateFileSignatures.cpp
  src/core/SmartUpdateTrust.h
  src/core/SmartUpdateTrust.cpp
  src/core/FirewallWatcher.h
  src/core/FirewallWatcher.cpp
  src/core/PresetFirewallProbe.h
  src/core/PresetFirewallProbe.cpp
  src/core/PowerSaveProbeInterface.h
  src/core/PowerSaveProbe.h
  src/core/BonjourTxtRecord.h
  src/core/BonjourTxtRecord.cpp
  src/core/BonjourObserverInterface.h
  src/core/BonjourBackendInterface.h
  src/core/BonjourBackend.h
  src/core/BonjourDiscoverer.h
  src/core/BonjourDiscoverer.cpp
  src/core/LinuxProcNetParser.h
  src/core/LinuxProcNetParser.cpp
  src/core/RouterHardwareAddress.h
  src/core/RouterHardwareAddress.cpp
  src/core/NetworkListManagerAnswer.h
  src/core/NetworkListManagerRules.h
  src/core/NetworkListManagerRules.cpp
  src/core/LocalNetworksConfig.h
  src/core/LocalNetworksConfigStore.h
  src/core/LocalNetworksConfigStore.cpp
  src/core/NetworkFingerprint.h
  src/core/NetworkFingerprint.cpp
  src/core/NetworkInterfaceFilter.h
  src/core/NetworkInterfaceFilter.cpp
  src/core/InterfaceVerdictLog.h
  src/core/InterfaceVerdictLog.cpp
  src/core/NetworkServer.h
  src/core/NetworkServer.cpp
  src/core/ExclusivePortListener.h
  src/core/ServiceHost.h
  src/core/ServiceHost.cpp
  src/core/SecurityManager.h
  src/core/SecurityManager.cpp
  src/core/AesGcm.h
  src/core/AesGcm.cpp
  src/core/SettingsFilePath.h
  src/core/SettingsFilePath.cpp
  src/core/ShutdownSignalHandler.h
  src/core/ShutdownSignalHandler.cpp
  src/core/BrokenPipeSignal.h
  src/core/BrokenPipeSignal.cpp
  src/core/SingleInstanceGuard.h
  src/core/SingleInstanceGuard.cpp
  src/core/SystemPowerWatcher.h
  src/core/SystemPowerWatcher.cpp
  src/core/GuiStallWatchdog.h
  src/core/GuiStallWatchdog.cpp
  src/core/TickManager.h
  src/core/TickManager.cpp
  src/core/TranslationLoader.h
  src/core/TranslationLoader.cpp
  src/core/User.h
  src/core/User.cpp
  src/core/UserList.h
  src/core/UserList.cpp
  src/core/UserMedia.h
  src/core/UserMedia.cpp
  src/core/UserAvatar.h
  src/core/UserAvatar.cpp
  src/core/UserAvatarPayload.h
  src/core/UserAvatarPayload.cpp
  src/core/UserAvatarRequestPayload.h
  src/core/UserAvatarRequestPayload.cpp
  src/core/UserManager.h
  src/core/UserManager.cpp
  src/core/UserPreferences.h
  src/core/UserPreferencesPayload.h
  src/core/UserPreferencesPayload.cpp
  src/core/UserProfile.h
  src/core/UserProfile.cpp
  src/core/UserIdentityPayload.h
  src/core/UserIdentityPayload.cpp
  src/core/UserIdentityRequestPayload.h
  src/core/UserIdentityRequestPayload.cpp
  src/core/ConnectionTestWayBack.h
  src/core/ConnectionTestWayBack.cpp
  src/core/ConnectionTestRequestPayload.h
  src/core/ConnectionTestRequestPayload.cpp
  src/core/ConnectionTestReplyPayload.h
  src/core/ConnectionTestReplyPayload.cpp
  src/core/ConnectionTestStep.h
  src/core/ConnectionTestStep.cpp
  src/core/ConnectionTestFacts.h
  src/core/SmartConnectionTestDiagnosis.h
  src/core/SmartConnectionTestDiagnosis.cpp
  src/core/ConnectionTestConfig.h
  src/core/ConnectionTestConfigStore.h
  src/core/ConnectionTestConfigStore.cpp
  src/core/ConnectionTestRunner.h
  src/core/ConnectionTestRunner.cpp
  src/core/CoreAddedAddresses.cpp
  src/core/CoreConnectionTest.cpp
  src/core/UserProfilePayload.h
  src/core/UserProfilePayload.cpp
  src/core/UserProfileRequestPayload.h
  src/core/UserProfileRequestPayload.cpp
  src/core/UserRole.h
  src/core/UserSystemInfo.h
  src/core/UserSystemInfo.cpp
  src/core/VNumberManager.h
  src/core/VNumberManager.cpp
  src/core/VNumberSet.h
  src/core/VNumberSet.cpp
  src/core/VaultKind.h
)

# The OS keyring backend behind SecretStoreResolver: Keychain Services
# directly on macOS/iOS, qtkeychain elsewhere.
if(APPLE)
  list(APPEND CORE_SOURCES
    src/core/AppleKeychainSecretStore.h
    src/core/AppleKeychainSecretStore.cpp
  )
else()
  list(APPEND CORE_SOURCES
    src/core/QtKeychainSecretStore.h
    src/core/QtKeychainSecretStore.cpp
  )
endif()

# LocalIdentity::tryDeriveFromOsAccount() has one implementation file per
# platform (selected here, never both), so a given platform's detection can
# be improved later without touching LocalIdentity.h or any other platform's file.
if(WIN32)
  list(APPEND CORE_SOURCES src/core/LocalIdentity_win.cpp)
else()
  list(APPEND CORE_SOURCES src/core/LocalIdentity_unix.cpp)
endif()

# SystemEventWindow: the hidden top-level window receiving Windows' OS
# lifecycle broadcasts; QtDispatcherWindowGuard: keeps Qt's own dispatcher
# windows alive through a taskkill's WM_CLOSE. Windows only.
if(WIN32)
  list(APPEND CORE_SOURCES
    src/core/SystemEventWindow.h
    src/core/SystemEventWindow.cpp
    src/core/QtDispatcherWindowGuard.h
    src/core/QtDispatcherWindowGuard.cpp
  )
endif()

# InstallationPackage::detect(): Windows reads its installers' marks (the
# registry, Windows Installer), Android asks the PackageManager; the common
# file holds the deciders and every other platform's detect().
if(ANDROID)
  list(APPEND CORE_SOURCES src/core/InstallationPackage_android.cpp)
elseif(WIN32)
  list(APPEND CORE_SOURCES src/core/InstallationPackage_win.cpp src/core/WindowsRegistryKey.h src/core/WindowsRegistryKey_win.cpp)
endif()

# DeviceName::detect(): Android asks its settings, every other system its host name (the common file).
if(ANDROID)
  list(APPEND CORE_SOURCES src/core/DeviceName_android.cpp)
endif()

# NetworkMonitor: Android watches its default network through its own Java
# class (assets/android/src), every other platform QNetworkInformation.
if(ANDROID)
  list(APPEND CORE_SOURCES src/core/NetworkMonitor_android.cpp)
else()
  list(APPEND CORE_SOURCES src/core/NetworkMonitor_qt.cpp)
endif()

# Same one-file-per-platform split for LocalNetworkProbe. ANDROID also
# defines UNIX and iOS also defines APPLE, so both are checked first.
# LinuxProcNetParser, used only by the Linux probe, and RouterHardwareAddress,
# used only by the macOS one, are still listed above for every platform: both
# are pure parsing, and the core tests run them on every platform.
if(ANDROID OR IOS)
  list(APPEND CORE_SOURCES src/core/LocalNetworkProbe_other.cpp)
elseif(WIN32)
  list(APPEND CORE_SOURCES src/core/LocalNetworkProbe_win.cpp)
elseif(APPLE)
  list(APPEND CORE_SOURCES src/core/LocalNetworkProbe_mac.cpp src/core/SystemConfigurationState.h src/core/SystemConfigurationState_mac.cpp)
elseif(UNIX)
  list(APPEND CORE_SOURCES src/core/LocalNetworkProbe_linux.cpp)
else()
  list(APPEND CORE_SOURCES src/core/LocalNetworkProbe_other.cpp)
endif()

# ConsoleFileRoot: on Windows the system names where a path leads
# (GetFinalPathNameByHandleW), since Qt's canonical path keeps a junction;
# QFileInfo::canonicalFilePath() everywhere else.
if(WIN32)
  list(APPEND CORE_SOURCES src/core/ConsoleFileRoot_win.cpp)
else()
  list(APPEND CORE_SOURCES src/core/ConsoleFileRoot_other.cpp)
endif()

# ConsoleSocketPlace: on Windows the console's pipe is created first by us,
# since a pipe's security descriptor is its first instance's.
if(WIN32)
  list(APPEND CORE_SOURCES src/core/FirstPipeInstance.h src/core/FirstPipeInstance_win.cpp
                           src/core/WindowsUserSid.h src/core/WindowsUserSid_win.cpp
                           src/core/WindowsAccessJudge.h src/core/WindowsAccessJudge_win.cpp)
endif()

# DownloadOriginMark: the Zone.Identifier stream on Windows, nothing elsewhere.
if(WIN32)
  list(APPEND CORE_SOURCES src/core/DownloadOriginMark.h src/core/DownloadOriginMark_win.cpp
    src/core/WindowsLongPath.h src/core/WindowsLongPath_win.cpp)
else()
  list(APPEND CORE_SOURCES src/core/DownloadOriginMark.h src/core/DownloadOriginMark_other.cpp)
endif()

# SavedFileIdentity: the file's id from FILE_ID_INFO on Windows, st_dev and st_ino elsewhere.
list(APPEND CORE_SOURCES src/core/SavedFileIdentity.h src/core/SavedFileIdentity.cpp)
if(WIN32)
  list(APPEND CORE_SOURCES src/core/SavedFileIdentity_win.cpp)
else()
  list(APPEND CORE_SOURCES src/core/SavedFileIdentity_other.cpp)
endif()

# PrivateFolder: an access list on Windows, a mode everywhere else.
if(WIN32)
  list(APPEND CORE_SOURCES src/core/PrivateFolder_win.cpp)
else()
  list(APPEND CORE_SOURCES src/core/PrivateFolder_unix.cpp)
endif()

# ExclusivePortListener: on Windows a native socket bound for exclusive use,
# since QTcpServer::listen() there shares a port another program holds on
# IPv4; QTcpServer::listen() itself everywhere else.
if(WIN32)
  list(APPEND CORE_SOURCES src/core/ExclusivePortListener_win.cpp)
else()
  list(APPEND CORE_SOURCES src/core/ExclusivePortListener_other.cpp)
endif()

# BackupExclusion: the daily logs left out of an iOS backup; nothing elsewhere.
list(APPEND CORE_SOURCES src/core/BackupExclusion.h)
if(IOS)
  list(APPEND CORE_SOURCES src/core/BackupExclusion_ios.mm)
else()
  list(APPEND CORE_SOURCES src/core/BackupExclusion_other.cpp)
endif()

# PowerSaveProbe: Low Power Mode on macOS and iOS, Battery Saver on Windows,
# nothing yet elsewhere.
if(APPLE)
  list(APPEND CORE_SOURCES src/core/PowerSaveProbe_apple.mm)
elseif(WIN32)
  list(APPEND CORE_SOURCES src/core/PowerSaveProbe_win.cpp)
else()
  list(APPEND CORE_SOURCES src/core/PowerSaveProbe_other.cpp)
endif()

# WorkspaceWakeObserver: NSWorkspace's wake notifications, macOS only (AppKit).
if(APPLE AND NOT IOS)
  list(APPEND CORE_SOURCES src/core/WorkspaceWakeObserver.h src/core/WorkspaceWakeObserver_apple.mm)
endif()

# QuitAppleEventHandler: the quit Apple Event's reason (a logout, a shutdown), macOS only (AppKit).
if(APPLE AND NOT IOS)
  list(APPEND CORE_SOURCES src/core/QuitAppleEventHandler.h src/core/QuitAppleEventHandler_mac.mm)
endif()

# FirewallProbe: Windows Defender Firewall read through COM, Windows only.
# Elsewhere no probe exists and the verdict stays unknown; the facts and
# the judge are built everywhere.
if(WIN32)
  list(APPEND CORE_SOURCES src/core/FirewallProbe.h src/core/FirewallProbe_win.cpp)
endif()

# What the system recorded about a run that did not end: Windows' Application
# log; elsewhere nothing is read yet.
if(WIN32)
  list(APPEND CORE_SOURCES src/core/CrashPlatformFacts_win.cpp)
else()
  list(APPEND CORE_SOURCES src/core/CrashPlatformFacts.cpp)
endif()

# BonjourBackend: dns_sd.h, part of the system on macOS and iOS; no backend
# elsewhere yet.
if(APPLE)
  list(APPEND CORE_SOURCES src/core/BonjourBackend_dnssd.cpp)
else()
  list(APPEND CORE_SOURCES src/core/BonjourBackend_other.cpp)
endif()

# -----------------------------------------------------------------------------
# Legacy Bridge Sources Definition
# -----------------------------------------------------------------------------
if(BEEBEEP_USE_LEGACY_BRIDGE)
  # Same library as src/core, never a second one: core and legacy include
  # each other (NetworkManager/ServiceHost/ConsoleServer use Legacy*, legacy
  # uses Core/User/Message/Connection), two libraries would be a cycle.
  set(LEGACY_BRIDGE_SOURCES
    src/legacy/vendor/ECDH.h
    src/legacy/vendor/ECDH.cpp
    src/legacy/vendor/Rijndael.h
    src/legacy/vendor/Rijndael.cpp
    src/legacy/LegacyMessage.h
    src/legacy/LegacyHello.h
    src/legacy/LegacyFileInfo.h
    src/legacy/LegacyCodec.h
    src/legacy/LegacyCodec.cpp
    src/legacy/LegacyKeyExchange.h
    src/legacy/LegacyKeyExchange.cpp
    src/legacy/LegacyCipher.h
    src/legacy/LegacyCipher.cpp
    src/legacy/LegacyConnectionSocketConfig.h
    src/legacy/LegacyConnectionSocket.h
    src/legacy/LegacyConnectionSocket.cpp
    src/legacy/LegacyFileTransferConfig.h
    src/legacy/LegacyFileTransferPeer.h
    src/legacy/LegacyFileTransferPeer.cpp
    src/legacy/LegacyFileTransferRecord.h
    src/legacy/LegacyVoiceConverterInterface.h
    src/legacy/LegacyFileOfferLookup.h
    src/legacy/LegacyFileTransferServer.h
    src/legacy/LegacyFileTransferServer.cpp
    src/legacy/LegacyProtocolTranslator.h
    src/legacy/LegacyProtocolTranslator.cpp
    src/legacy/LegacyConnection.h
    src/legacy/LegacyConnection.cpp
    src/legacy/LegacyInboundSniffer.h
    src/legacy/LegacyInboundSniffer.cpp
    src/legacy/LegacyUserRecord.h
    src/legacy/LegacyUserColor.h
    src/legacy/LegacyUserColor.cpp
    src/legacy/LegacyGroupRecord.h
    src/legacy/LegacyImport.h
    src/legacy/LegacyImportReport.h
    src/legacy/LegacyDatabase.h
    src/legacy/LegacyDatabase.cpp
    src/legacy/LegacyDirectory.h
    src/legacy/LegacyDirectory.cpp
    src/legacy/LegacyInstallationUser.h
    src/legacy/LegacyInstallationGroup.h
    src/legacy/LegacyInstallation.h
    src/legacy/LegacyInstallationLocations.h
    src/legacy/LegacySettingsSource.h
    src/legacy/LegacyInstallationImporter.h
    src/legacy/LegacyInstallationImporter.cpp
    src/legacy/LegacySavedChat.h
    src/legacy/LegacySavedChatsReader.h
    src/legacy/LegacySavedChatsReader.cpp
    src/legacy/LegacyChatHtmlCleaner.h
    src/legacy/LegacyChatHtmlCleaner.cpp
    src/legacy/LegacyChatArchiveRequest.h
    src/legacy/LegacyChatArchiveBuilder.h
    src/legacy/LegacyChatArchiveBuilder.cpp
    src/legacy/LegacyFolderFile.h
    src/legacy/LegacyFolderFile.cpp
    src/legacy/LegacyManager.h
    src/legacy/LegacyManager.cpp
    src/legacy/LegacyBridgeSettings.h
    src/legacy/LegacyBridgeSettings.cpp
  )
  list(APPEND CORE_SOURCES ${LEGACY_BRIDGE_SOURCES})
endif()

# -----------------------------------------------------------------------------
# The core library
# -----------------------------------------------------------------------------
# No Quick, Qml, Widgets, Multimedia or Svg here: this is what a headless
# executable links. **Deliberately STATIC**: the same object files end up in
# the same executable as before (no library boundary at run time), compiled
# once instead of once per executable. If LTO is ever enabled, enable it on
# this target too.
if(BEEBEEP_USE_MINI_APPS)
  list(APPEND CORE_SOURCES
    src/core/PluginBridgeWebSocketConnection.h
    src/core/PluginBridgeWebSocketConnection.cpp
    src/core/MiniAppBundle.h
    src/core/MiniAppBundle.cpp
    src/core/MiniAppArchive.h
    src/core/MiniAppArchive.cpp
    src/core/MiniAppInstaller.h
    src/core/MiniAppInstaller.cpp
    src/core/CatalogueInstaller.h
    src/core/CatalogueInstaller.cpp
    src/core/MiniAppAppearance.h
    src/core/MiniAppAppearance.cpp
    src/core/MiniAppBrowserRoute.h
    src/core/MiniAppBrowserRoute.cpp
    src/core/MiniAppLaunchFile.h
    src/core/MiniAppLaunchFile.cpp
    src/core/MiniAppManifest.h
    src/core/MiniAppManifest.cpp
    src/core/MiniAppServer.h
    src/core/MiniAppServer.cpp
    src/core/MiniAppSession.h
    src/core/MiniAppSession.cpp
    src/core/MiniAppPlugin.h
    src/core/MiniAppPlugin.cpp
    src/core/EchoTestMiniApp.h
    src/core/EchoTestMiniApp.cpp
  )
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/CompilerWarnings.cmake")

# Argon2, the reference implementation (P-H-C phc-winner-argon2, release
# 20190702, CC0 or Apache 2.0), unmodified in src/core/vendor/argon2: the
# key derivation of the password-protected files (Argon2id.h).
# **Ours, not OpenSSL's**: OpenSSL has it from 3.2 on only, and the Linux
# releases and Android's prebuilt OpenSSL are older -- one implementation,
# the same bytes everywhere. The portable "ref" code, no threads (the lanes
# are computed in turn: the same result), its own target so that its
# warnings stay out of BeeBEEP's count.
add_library(beebeep-argon2 STATIC
  src/core/vendor/argon2/include/argon2.h
  src/core/vendor/argon2/src/argon2.c
  src/core/vendor/argon2/src/core.c
  src/core/vendor/argon2/src/core.h
  src/core/vendor/argon2/src/encoding.c
  src/core/vendor/argon2/src/encoding.h
  src/core/vendor/argon2/src/ref.c
  src/core/vendor/argon2/src/thread.c
  src/core/vendor/argon2/src/thread.h
  src/core/vendor/argon2/src/blake2/blake2.h
  src/core/vendor/argon2/src/blake2/blake2-impl.h
  src/core/vendor/argon2/src/blake2/blake2b.c
  src/core/vendor/argon2/src/blake2/blamka-round-ref.h
)
target_include_directories(beebeep-argon2 PUBLIC src/core/vendor/argon2/include)
target_compile_definitions(beebeep-argon2 PRIVATE ARGON2_NO_THREADS)
set_target_properties(beebeep-argon2 PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(beebeep-argon2 PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/w,-w>)

qt_add_library(core STATIC ${CORE_SOURCES})
beebeep_target_warnings(core)
# MSVC's object format holds at most 2^16 sections, and a Debug build of
# the largest translation units (ServiceHost.cpp's slots and lambdas)
# passes it (C1128); /bigobj lifts the limit and changes nothing else.
target_compile_options(core PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/bigobj>)

target_include_directories(core PUBLIC src/core)
target_link_libraries(core PRIVATE beebeep-argon2)
target_link_libraries(core PRIVATE ZLIB::ZLIB)

target_link_libraries(core
  PUBLIC
    Qt6::Core
    Qt6::Network
    Qt6::Bluetooth
    Qt6::Concurrent
    Qt6::Sql
)

if(BEEBEEP_USE_MINI_APPS)
  # **Deliberately PUBLIC**, as the legacy bridge's: PluginBridgeServer's
  # interface grows with it, so the library and everything linking it agree.
  target_compile_definitions(core PUBLIC BEEBEEP_USE_MINI_APPS)
  target_link_libraries(core PUBLIC Qt6::HttpServer Qt6::WebSockets)
  # beebeep.js, the SDK file MiniAppServer serves beside every bundle.
  qt_add_resources(core "miniapp_sdk"
    PREFIX "/miniapp"
    BASE src/core/resources/miniapp
    FILES src/core/resources/miniapp/beebeep.js
  )
  # --test-plugin's echo page on a phone, which has no source tree to read it
  # from: inside a Debug build, never in a Release. EchoTestMiniApp reads the
  # same files at the resource's path.
  if((ANDROID OR IOS) AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    file(GLOB BEEBEEP_ECHO_BUNDLE_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/sdk/bundles/echo/*")
    qt_add_resources(core "echo_test_bundle"
      PREFIX "/test-bundles"
      BASE "${CMAKE_CURRENT_SOURCE_DIR}/sdk/bundles"
      FILES ${BEEBEEP_ECHO_BUNDLE_FILES}
    )
    target_compile_definitions(core PRIVATE BEEBEEP_TEST_BUNDLES_DIR=":/test-bundles")
  endif()
endif()

if(APPLE)
  # AppleKeychainSecretStore's SecItem calls.
  target_link_libraries(core PRIVATE "-framework Security" "-framework CoreFoundation")
else()
  # Only QtKeychainSecretStore.cpp includes keychain.h.
  target_include_directories(core PRIVATE ${QTKEYCHAIN_INCLUDE_DIRS})
  target_link_libraries(core PRIVATE qt6keychain)
endif()

if(BEEBEEP_USE_LEGACY_BRIDGE)
  target_include_directories(core PUBLIC src/legacy)
  # **Deliberately PUBLIC**: it changes class layout (User, Core), so the
  # library and every executable linking it must agree on it, or it is an
  # ODR violation that corrupts memory silently.
  target_compile_definitions(core PUBLIC BEEBEEP_USE_LEGACY_BRIDGE)
endif()

# Winsock directly: ExclusivePortListener_win.cpp's listening sockets, and
# LegacyInboundSniffer's peek at accepted sockets when the bridge is built.
if(WIN32)
  target_link_libraries(core PUBLIC ws2_32)
endif()

# LocalNetworkProbe_win.cpp: the Network List Manager (COM) and the IP
# Helper interface-id conversions; FirewallProbe_win.cpp: the firewall's
# policy object (COM); CrashPlatformFacts_win.cpp: the event log;
# LocalIdentity_win.cpp: the domain join (netapi32) and the signed-in name (secur32);
# PrivateFolder_win.cpp and WindowsUserSid_win.cpp: access lists and the token (advapi32);
# WindowsRegistryKey_win.cpp: a key read without creating it (advapi32);
# InstallationPackage_win.cpp: the MSI installed (msi).
if(WIN32)
  target_link_libraries(core PUBLIC ole32 oleaut32 uuid iphlpapi wevtapi netapi32 secur32 advapi32 msi)
endif()

# SystemPowerWatcher: systemd-logind's PrepareForSleep signal on Linux,
# IOKit system power notifications on macOS (not iOS).
if(UNIX AND NOT APPLE AND NOT ANDROID)
  target_link_libraries(core PUBLIC Qt6::DBus)
endif()
if(APPLE AND NOT IOS)
  target_link_libraries(core PUBLIC "-framework IOKit")
  target_link_libraries(core PRIVATE "-framework AppKit") # WorkspaceWakeObserver_apple.mm, QuitAppleEventHandler_mac.mm
  target_link_libraries(core PRIVATE "-framework SystemConfiguration") # SystemConfigurationState_mac.cpp
endif()

# PowerSaveProbe_apple.mm: NSProcessInfo.
if(APPLE)
  target_link_libraries(core PRIVATE "-framework Foundation")
endif()

if(ANDROID)
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/AndroidOpenSSL.cmake")
  # Headers and link here; each executable calls it again for its own
  # QT_ANDROID_EXTRA_LIBS (the APK packaging only reads executables).
  beebeep_link_android_openssl(core)
else()
  # macOS/iOS: the static libraries scripts/build_openssl_apple.sh builds,
  # one folder per platform. Required on iOS, which has no OpenSSL of its
  # own; optional on macOS, where a development build may use Homebrew's
  # instead, but a distributed bundle must not.
  set(BEEBEEP_OPENSSL_APPLE_DIR "$ENV{BEEBEEP_OPENSSL_APPLE_DIR}" CACHE PATH "Output of scripts/build_openssl_apple.sh, e.g. ~/Sources/openssl-apple/openssl-3.5.8")
  if(APPLE AND BEEBEEP_OPENSSL_APPLE_DIR AND NOT OPENSSL_ROOT_DIR)
    if(NOT IOS)
      set(BEEBEEP_OPENSSL_APPLE_PLATFORM "macos")
    elseif(CMAKE_OSX_SYSROOT MATCHES "simulator")
      set(BEEBEEP_OPENSSL_APPLE_PLATFORM "ios-simulator")
    else()
      set(BEEBEEP_OPENSSL_APPLE_PLATFORM "ios-device")
    endif()
    set(OPENSSL_ROOT_DIR "${BEEBEEP_OPENSSL_APPLE_DIR}/${BEEBEEP_OPENSSL_APPLE_PLATFORM}")
    set(OPENSSL_USE_STATIC_LIBS TRUE)
    # Qt's iOS toolchain re-roots every find_*() under CMAKE_FIND_ROOT_PATH.
    list(APPEND CMAKE_FIND_ROOT_PATH "${OPENSSL_ROOT_DIR}")
    message(STATUS "Using BeeBEEP's static OpenSSL for ${BEEBEEP_OPENSSL_APPLE_PLATFORM}: ${OPENSSL_ROOT_DIR}")
  elseif(IOS AND NOT OPENSSL_ROOT_DIR)
    message(FATAL_ERROR "iOS needs OpenSSL built by scripts/build_openssl_apple.sh: set BEEBEEP_OPENSSL_APPLE_DIR")
  endif()

  find_package(OpenSSL REQUIRED)
  target_link_libraries(core PUBLIC OpenSSL::SSL OpenSSL::Crypto)
endif()

# -----------------------------------------------------------------------------
# The audio library: the voice notes and the call plugin
# -----------------------------------------------------------------------------
# libopus, libogg and webrtc-audio-processing, static, built by
# scripts/build_audio_libs.sh -- build_audio_libs.ps1 on Windows
# (cmake/BeebeepAudioLibs.cmake finds them); beebeep-audio is what both
# link. Where they are not built, the library is left out and said so.
#
# The user's home, for the defaults that live under it (the audio
# libraries' prefix here, the sample plugin's signing key): HOME, or
# USERPROFILE where HOME is empty -- Windows outside Git Bash; on Windows
# with forward slashes either way (Git Bash's HOME comes as C:\Users\...).
set(BEEBEEP_USER_HOME "$ENV{HOME}")
if(BEEBEEP_USER_HOME STREQUAL "" AND DEFINED ENV{USERPROFILE})
  set(BEEBEEP_USER_HOME "$ENV{USERPROFILE}")
endif()
if(WIN32)
  file(TO_CMAKE_PATH "${BEEBEEP_USER_HOME}" BEEBEEP_USER_HOME)
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BeebeepAudioLibs.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BeebeepPluginSigning.cmake")
# beebeep-audio-device: the person's microphone and speaker as the settings
# keep them (AudioDeviceChoice) and the audio library's log category. Qt
# Multimedia only, so built everywhere: the app's Settings, ring and voice
# notes follow the choice where the audio libraries are not built too, and
# beebeep-audio (the call plugin's) links it for the same rule.
qt_add_library(beebeep-audio-device STATIC
  src/audio/AudioDeviceChoice.h
  src/audio/AudioDeviceChoice.cpp
  src/audio/AudioLog.h
  src/audio/AudioLog.cpp
  src/audio/AudioOutputFormat.h
  src/audio/AudioOutputFormat.cpp
)
beebeep_target_warnings(beebeep-audio-device)
target_include_directories(beebeep-audio-device PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/audio")
target_link_libraries(beebeep-audio-device PUBLIC Qt6::Core Qt6::Multimedia)
set_target_properties(beebeep-audio-device PROPERTIES
  POSITION_INDEPENDENT_CODE ON
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
)
# Windows: a voice's "system default" is Windows' default communication
# device (IMMDeviceEnumerator, eCommunications), as Teams and Skype take.
if(WIN32)
  target_sources(beebeep-audio-device PRIVATE
    src/audio/WindowsCommunicationDevice.h
    src/audio/WindowsCommunicationDevice_win.cpp
  )
  target_link_libraries(beebeep-audio-device PRIVATE ole32)
endif()

if(BEEBEEP_AUDIO_LIBS_FOUND)
  add_subdirectory(src/audio)
endif()

# The voice notes' recorder, a choice of its own: BeeBEEP's Opus stack
# (OpusVoiceRecorderBackend, and the WAV for a 5.x peer) where the audio
# libraries are built on a desktop; Qt Multimedia's recorder where they are
# not, and on Android and iOS in 6.0.0 even where they are. **Deliberately
# not "whatever links beebeep-audio"**: on a phone the call plugin brings
# the library into the app's package (a static plugin on iOS) without
# changing the recorder. Decides the sources below, the
# BEEBEEP_VOICE_NOTES_ON_OPUS definition and the recorder's tests.
set(BEEBEEP_VOICE_NOTES_ON_OPUS OFF)
if(BEEBEEP_AUDIO_LIBS_FOUND AND NOT ANDROID AND NOT IOS)
  set(BEEBEEP_VOICE_NOTES_ON_OPUS ON)
endif()

# The call plugin (a voice call, the audio library's; built under "Plugins"
# below), decided here because the app's resources depend on it:
# BEEBEEP_STATIC_CALL_PLUGIN is ON where the app links it (Android and iOS).
option(BEEBEEP_BUILD_CALL_PLUGIN "Build the voice call plugin (needs the audio libraries)" ON)
set(BEEBEEP_STATIC_CALL_PLUGIN OFF)
if(BEEBEEP_BUILD_CALL_PLUGIN AND BEEBEEP_AUDIO_LIBS_FOUND AND (ANDROID OR IOS))
  set(BEEBEEP_STATIC_CALL_PLUGIN ON)
endif()

# -----------------------------------------------------------------------------
# UI Sources Definition
# -----------------------------------------------------------------------------
# Presentation-layer C++ (QImage/QAbstractListModel/QQuickImageProvider and
# similar) -- deliberately separate from CORE_SOURCES: src/core must never
# depend on this, only the other way around. Main.qml itself is handled
# below by qt_add_qml_module(), not listed here.
set(UI_SOURCES
  src/ui/PlatformQuickStyle.h
  src/ui/PlatformQuickStyle.cpp
  src/ui/QmlRemoteRefusingAccessManager.h
  src/ui/QmlRemoteRefusingAccessManager.cpp
  src/ui/QmlRemoteRefusingAccessManagerFactory.h
  src/ui/QmlRemoteRefusingAccessManagerFactory.cpp
  src/ui/AttachmentOpener.h
  src/ui/AttachmentOpener.cpp
  src/ui/PickedFile.h
  src/ui/PickedFile.cpp
  src/ui/QuickStyleFont.h
  src/ui/QuickStyleFont.cpp
  src/ui/AndroidFontScale.h
  src/ui/AndroidFontScale.cpp
  src/ui/KeyboardTabFocus.h
  src/ui/KeyboardTabFocus.cpp
  src/ui/Avatar.h
  src/ui/Avatar.cpp
  src/ui/AvatarCropFrame.h
  src/ui/AvatarCropFrame.cpp
  src/ui/AvatarCropper.h
  src/ui/AvatarCropper.cpp
  src/ui/AvatarImagePreparer.h
  src/ui/AvatarImagePreparer.cpp
  src/ui/ColorContrast.h
  src/ui/ColorContrast.cpp
  src/ui/CoreClient.h
  src/ui/CoreClient.cpp
  src/ui/CoreClientApp.cpp
  src/ui/CoreClientArchive.cpp
  src/ui/CoreClientNetwork.cpp
  src/ui/CoreClientChats.cpp
  src/ui/CoreClientPlugins.cpp
  src/ui/CoreClientTransfers.cpp
  src/ui/CoreClientUsers.cpp
  src/ui/ManualDialTarget.h
  src/ui/AppController.h
  src/ui/LocalInterface.h
  src/ui/AppController.cpp
  src/ui/SmartSearchingLine.h
  src/ui/SmartSearchingLine.cpp
  src/ui/Tip.h
  src/ui/TipCatalogue.h
  src/ui/TipCatalogue.cpp
  src/ui/TipController.h
  src/ui/TipController.cpp
  src/ui/TipSchedule.h
  src/ui/TipSchedule.cpp
  src/ui/TipText.h
  src/ui/SmartStartTab.h
  src/ui/SmartStartTab.cpp
  src/ui/SmartTopBars.h
  src/ui/SmartTopBars.cpp
  src/ui/AppAction.h
  src/ui/AppAction.cpp
  src/ui/AppActions.h
  src/ui/AppActions.cpp
  src/ui/MacApplicationMenuWords.h
  src/ui/MacApplicationMenuWords.cpp
  src/ui/ShortcutSettings.h
  src/ui/ShortcutSettings.cpp
  src/ui/UserListSorting.h
  src/ui/UserListSorting.cpp
  src/ui/SideBarRoom.h
  src/ui/SideBar.h
  src/ui/SideBar.cpp
  src/ui/UserListLayout.h
  src/ui/UserListLayout.cpp
  src/ui/UserListFilter.h
  src/ui/UserListFilter.cpp
  src/ui/UserGroupRowsModel.h
  src/ui/UserGroupRowsModel.cpp
  src/ui/UserAndGroupListModel.h
  src/ui/UserAndGroupListModel.cpp
  src/ui/UserSelection.h
  src/ui/UserSelection.cpp
  src/ui/UserSelectionAction.h
  src/ui/UserSelectionAction.cpp
  src/ui/NotificationController.h
  src/ui/NotificationController.cpp
  src/ui/NotificationSound.h
  src/ui/NotificationSound.cpp
  src/ui/SystemQuietProbe.h
  src/ui/ForegroundProbeInterface.h
  src/ui/WindowAlertInterface.h
  src/ui/E2EIdentityController.h
  src/ui/E2EIdentityController.cpp
  src/ui/FirstKeyReviewController.h
  src/ui/FirstKeyReviewController.cpp
  src/ui/ConsoleController.h
  src/ui/ConsoleController.cpp
  src/ui/AddedAddressesAnswer.h
  src/ui/AddedAddressesController.h
  src/ui/AddedAddressesController.cpp
  src/ui/ManualConnectController.h
  src/ui/ManualConnectController.cpp
  src/ui/ConnectionTestController.h
  src/ui/ConnectionTestController.cpp
  src/ui/CirclesController.h
  src/ui/CirclesController.cpp
  src/ui/KeepMessagesController.h
  src/ui/KeepMessagesController.cpp
  src/ui/OfficeController.h
  src/ui/OfficeController.cpp
  src/ui/CrashReportController.h
  src/ui/CrashReportController.cpp
  src/ui/FileReveal.h
  src/ui/FileReveal.cpp
  src/ui/MailProgram.h
  src/ui/MailProgram.cpp
  src/ui/BackupController.h
  src/ui/BackupController.cpp
  src/ui/BackupRestoreController.h
  src/ui/BackupRestoreController.cpp
  src/ui/BackupRestoreStarter.h
  src/ui/BackupRestoreStarter.cpp
  src/ui/SupportController.h
  src/ui/SupportController.cpp
  src/ui/ConsoleGuiController.h
  src/ui/ConsoleGuiController.cpp
  src/ui/FirstContactController.h
  src/ui/FirstContactController.cpp
  src/ui/SearchBannerController.h
  src/ui/SearchBannerController.cpp
  src/ui/SmartJustFound.h
  src/ui/SmartJustFound.cpp
  src/ui/NetworkController.h
  src/ui/NetworkController.cpp
  src/ui/LegacyImportController.h
  src/ui/LegacyImportController.cpp
  src/ui/ChatArchiveEntryModel.h
  src/ui/ChatArchiveEntryModel.cpp
  src/ui/ChatArchiveImageCache.h
  src/ui/ChatArchiveImageCache.cpp
  src/ui/ChatArchiveImageProvider.h
  src/ui/ChatArchiveImageProvider.cpp
  src/ui/ArchivePictures.h
  src/ui/ArchivePictures.cpp
  src/ui/AttachmentThumbnailMaker.h
  src/ui/AttachmentThumbnailMaker.cpp
  src/ui/SafePictureReader.h
  src/ui/SafePictureReader.cpp
  src/ui/SharedImage.h
  src/ui/SharedImage.cpp
  src/ui/LocalPictureImageProvider.h
  src/ui/LocalPictureImageProvider.cpp
  src/ui/BluetoothPhotoReducer.h
  src/ui/BluetoothPhotoReducer.cpp
  src/ui/PictureConverter.h
  src/ui/PictureConverter.cpp
  src/ui/AttachmentThumbnailCache.h
  src/ui/AttachmentThumbnailCache.cpp
  src/ui/AttachmentImageProvider.h
  src/ui/AttachmentImageProvider.cpp
  src/ui/ChatArchiveListModel.h
  src/ui/ChatArchiveListModel.cpp
  src/ui/ChatNotice.h
  src/ui/InChatNotice.h
  src/ui/InChatNotice.cpp
  src/ui/NoticedMessages.h
  src/ui/NoticedMessages.cpp
  src/ui/WindowAlerts.h
  src/ui/WindowAlerts.cpp
  src/ui/NewMessagesBarController.h
  src/ui/NewMessagesBarController.cpp
  src/ui/TrayCornerPlace.h
  src/ui/TrayCornerPlace.cpp
  src/ui/NotificationShadeInterface.h
  src/ui/SystemBanner.h
  src/ui/SystemBanner.cpp
  src/ui/AndroidNotifier.h
  src/ui/AndroidNotifier.cpp
  src/ui/DesktopNotifier.h
  src/ui/UserAvatarImageProvider.h
  src/ui/UserAvatarImageProvider.cpp
  src/ui/WindowDrawing.h
  src/ui/WindowDrawing.cpp
  src/ui/UserListModel.h
  src/ui/UserListModel.cpp
  src/ui/ShownPresence.h
  src/ui/ShownPresence.cpp
  src/ui/UserCircleSectionModel.h
  src/ui/UserCircleSectionModel.cpp
  src/ui/ChatListModel.h
  src/ui/ChatListModel.cpp
  src/ui/ShownRowValues.h
  src/ui/ShownRowValues.cpp
  src/ui/RecipientRow.h
  src/ui/RecipientListModel.h
  src/ui/RecipientListModel.cpp
  src/ui/ChatMessagePreview.h
  src/ui/ChatMessagePreview.cpp
  src/ui/DurationText.h
  src/ui/DurationText.cpp
  src/ui/PluginShownName.h
  src/ui/PluginShownName.cpp
  src/ui/PrefixFilterProxyModel.h
  src/ui/PrefixFilterProxyModel.cpp
  src/ui/RowFilter.h
  src/ui/RowFilter.cpp
  src/ui/RowFilterProxyModel.h
  src/ui/RowFilterProxyModel.cpp
  src/ui/ChatMessageListModel.h
  src/ui/ChatMessageListModel.cpp
  src/ui/PresetMessageListModel.h
  src/ui/PresetMessageListModel.cpp
  src/ui/PluginInviteVerdicts.h
  src/ui/CatalogueIconProvider.h
  src/ui/CatalogueIconProvider.cpp
  src/ui/CatalogueController.h
  src/ui/CatalogueController.cpp
  src/ui/CoreClientCatalogue.cpp
  src/ui/PluginController.h
  src/ui/PluginController.cpp
  src/ui/MiniAppIcon.h
  src/ui/MiniAppIcon.cpp
  src/ui/MiniAppIconProvider.h
  src/ui/MiniAppIconProvider.cpp
  src/ui/MiniAppScreenshotProvider.h
  src/ui/MiniAppScreenshotProvider.cpp
  src/ui/PluginSessionMirror.h
  src/ui/PluginSessionMirror.cpp
  src/ui/PluginGuiPartLink.h
  src/ui/PluginGuiPartLink.cpp
  src/ui/MiniAppViewBackend.h
  src/ui/MiniAppViewBackend.cpp
  src/ui/MiniAppImageController.h
  src/ui/MiniAppImageController.cpp
  src/ui/MiniAppViewController.h
  src/ui/MiniAppViewController.cpp
  src/ui/SessionScreenPlacement.h
  src/ui/SessionScreenPlacement.cpp
  src/ui/PluginActionsModel.h
  src/ui/PluginActionsModel.cpp
  src/ui/PermissionGate.h
  src/ui/PermissionGate.cpp
  src/ui/MicrophoneAccess.h
  src/ui/MicrophoneAccess.cpp
  src/ui/WindowsMicrophoneConsent.h
  src/ui/WindowsMicrophoneConsent.cpp
  src/ui/SystemSettingsOpener.h
  src/ui/SystemSettingsOpener.cpp
  src/ui/RingTone.h
  src/ui/RingTone.cpp
  src/ui/RingController.h
  src/ui/RingController.cpp
  src/ui/LiveSessionBar.h
  src/ui/LiveSessionBar.cpp
  src/ui/ForegroundServiceInterface.h
  src/ui/ForegroundServiceNotice.h
  src/ui/SmartForegroundService.h
  src/ui/SmartForegroundService.cpp
  src/ui/SmartBackgroundHeartbeat.h
  src/ui/SmartBackgroundHeartbeat.cpp
  src/ui/ApplicationStateWatcher.h
  src/ui/ApplicationStateWatcher.cpp
  src/ui/SmartInFrontJudge.h
  src/ui/SmartInFrontJudge.cpp
  src/ui/DockReopenWatcher.h
  src/ui/DockReopenWatcher.cpp
  src/ui/FileTransferController.h
  src/ui/FileTransferController.cpp
  src/ui/FileTransferListModel.h
  src/ui/FileTransferListModel.cpp
  src/ui/ClipboardController.h
  src/ui/ClipboardController.cpp
  src/ui/InertTextDocument.h
  src/ui/InertTextDocument.cpp
  src/ui/CodeViewer.h
  src/ui/CodeViewer.cpp
  src/ui/LanguageListModel.h
  src/ui/LanguageListModel.cpp
  src/ui/ThemeController.h
  src/ui/ThemeController.cpp
  src/ui/TextMenuPalette.h
  src/ui/TextMenuPalette.cpp
  src/ui/SystemColorSchemeInterface.h
  src/ui/StyleHintsColorScheme.h
  src/ui/StyleHintsColorScheme.cpp
  src/ui/IconImageProvider.h
  src/ui/IconImageProvider.cpp
  src/ui/IconSystemNames.h
  src/ui/IconSystemNames.cpp
  src/ui/SystemSymbolRenderer.h
  src/ui/EmojiFont.h
  src/ui/EmojiFont.cpp
  src/ui/CjkFallbackFonts.h
  src/ui/CjkFallbackFonts.cpp
  src/ui/EmojiCatalog.h
  src/ui/EmojiCatalog.cpp
  src/ui/EmojiOnlyText.h
  src/ui/EmojiOnlyText.cpp
  src/ui/EmojiController.h
  src/ui/EmojiController.cpp
  src/ui/ThirdPartyComponents.h
  src/ui/ThirdPartyComponents.cpp
  src/ui/VoiceRecorderObserverInterface.h
  src/ui/VoiceRecorderBackendInterface.h
  src/ui/VoiceRecorder.h
  src/ui/VoiceRecorder.cpp
  src/ui/VoiceWaveformBuilder.h
  src/ui/VoiceWaveformBuilder.cpp
  src/ui/VoiceWaveformExtractor.h
  src/ui/VoiceWaveformExtractor.cpp
  src/ui/VoicePlaybackController.h
  src/ui/VoicePlaybackController.cpp
  src/ui/AudioDeviceEntry.h
  src/ui/AudioDeviceController.h
  src/ui/AudioDeviceController.cpp
  src/ui/MicrophoneLevelMeter.h
  src/ui/MicrophoneLevelMeter.cpp
  src/ui/ScreenshotWindow.h
  src/ui/ScreenshotBackendInterface.h
  src/ui/QtScreenshotBackend.h
  src/ui/QtScreenshotBackend.cpp
  src/ui/QuietShow.h
  src/ui/QuietShow.cpp
  src/ui/ChatWindowModels.h
  src/ui/ChatWindowModels.cpp
  src/ui/ScreenshotTaker.h
  src/ui/ScreenshotTaker.cpp
  src/ui/ScreenshotHeldImageProvider.h
  src/ui/ScreenshotHeldImageProvider.cpp
  src/ui/VaultImageProvider.h
  src/ui/VaultImageProvider.cpp
  src/ui/VaultImageResponse.h
  src/ui/VaultImageResponse.cpp
  src/ui/RunInBackgroundSetting.h
  src/ui/RunInBackgroundSetting.cpp
  src/ui/ListPhotosSetting.h
  src/ui/ListPhotosSetting.cpp
  src/ui/ListSearchSetting.h
  src/ui/ListSearchSetting.cpp
  src/ui/NotificationPermission.h
  src/ui/NotificationPermission.cpp
  src/ui/BatteryExemption.h
  src/ui/BatteryExemption.cpp
  src/ui/LegacyPeersNotice.h
  src/ui/LegacyPeersNotice.cpp
  src/ui/KeyringAbsentNotice.h
  src/ui/KeyringAbsentNotice.cpp
  src/ui/BetaNotice.h
  src/ui/BetaNotice.cpp
  src/ui/FirewallNotice.h
  src/ui/FirewallNotice.cpp
  src/ui/DataFolderPrivacyNotice.h
  src/ui/DataFolderPrivacyNotice.cpp
  src/ui/LegacyRcNotice.h
  src/ui/LegacyRcNotice.cpp
  src/ui/PickedMedia.h
  src/ui/MediaPickerBackendInterface.h
  src/ui/MediaPicker.h
  src/ui/MediaPicker.cpp
  src/ui/SystemShareInterface.h
  src/ui/SystemShare.h
  src/ui/SystemShare.cpp
  src/ui/ScreenCapturePermissionGate.h
  src/ui/ScreenCapturePermissionGate.cpp
  src/ui/ScreenshotSourceModel.h
  src/ui/ScreenshotSourceModel.cpp
  # Used on macOS and X11 only; built everywhere, so that one backend
  # holds it and its test runs on Windows too.
  src/ui/QtWindowFrameGrabber.h
  src/ui/QtWindowFrameGrabber.cpp
  src/ui/ScreenSharingBar.h
  src/ui/ScreenSharingBar.cpp
  src/ui/WindowGeometryController.h
  src/ui/WindowGeometryController.cpp
  src/ui/SmartStartWindow.h
  src/ui/SmartStartWindow.cpp
  src/ui/StartAtLogin.h
  src/ui/StartAtLogin.cpp
  src/ui/StartAtLoginStoreInterface.h
  src/ui/FormFactor.h
  src/ui/FormFactor.cpp
  src/ui/SessionActivityProbe.h
  src/ui/SessionActivityWatcher.h
  src/ui/SessionActivityWatcher.cpp
  src/ui/EmptyTextFormatFilter.h
  src/ui/EmptyTextFormatFilter.cpp
  src/ui/NativeCallRoute.h
  src/ui/NativeCallRoute.cpp
  src/ui/AlwaysActiveSessionProbe.h
  src/ui/PresetSessionProbe.h
  src/ui/PresetSessionProbe.cpp
  src/ui/InputIdleProbe.h
  src/ui/NoInputIdleProbe.h
  src/ui/IdleWatcher.h
  src/ui/IdleWatcher.cpp
)

# Desktop only -- QSystemTrayIcon-backed, see the Widgets note above. Windows'
# quiet (the facts, the judge, the probe) on every desktop: its tests run
# everywhere on a fake reader; the real reader below is Windows' own.
if(NOT ANDROID AND NOT IOS)
  list(APPEND UI_SOURCES
    src/ui/SystemTrayController.h
    src/ui/SystemTrayController.cpp
    src/ui/TrayClickTarget.h
    src/ui/TrayClickTarget.cpp
    src/ui/TrayMenu.h
    src/ui/TrayMenu.cpp
    src/ui/WindowHider.h
    src/ui/WindowHider.cpp
    src/ui/WindowShower.h
    src/ui/WindowShower.cpp
    src/ui/WheelScroller.h
    src/ui/WheelScroller.cpp
    src/ui/ChatWindowServices.h
    src/ui/ChatWindows.h
    src/ui/ChatWindows.cpp
    src/ui/ChatWindowIcon.h
    src/ui/ChatWindowIcon.cpp
    src/ui/ChatWindowLayout.h
    src/ui/ChatWindowLayout.cpp
    src/ui/ChatWindowsSetting.h
    src/ui/ChatWindowsSetting.cpp
    src/ui/CloseAction.h
    src/ui/CloseActionSetting.h
    src/ui/CloseActionSetting.cpp
    src/ui/StartWindowSetting.h
    src/ui/StartWindowSetting.cpp
    src/ui/TrayHideNotice.h
    src/ui/TrayHideNotice.cpp
    src/ui/TrayBadgeIcon.h
    src/ui/TrayBadgeIcon.cpp
    src/ui/TrayText.h
    src/ui/TrayText.cpp
    src/ui/AppBadge.h
    src/ui/AppBadge.cpp
    src/ui/DataFolderHeldPrompt.h
    src/ui/DataFolderHeldPrompt.cpp
    src/ui/KeyWindow.h
    src/ui/KeyWindow.cpp
    src/ui/StartAtLoginDesktopFile.h
    src/ui/StartAtLoginDesktopFile.cpp
    src/ui/StartAtLoginRunKey.h
    src/ui/StartAtLoginRunKey.cpp
    src/ui/WindowsQuietFacts.h
    src/ui/WindowsQuietFacts.cpp
    src/ui/WindowsQuietReaderInterface.h
    src/ui/SmartWindowsQuietJudge.h
    src/ui/SmartWindowsQuietJudge.cpp
    src/ui/WindowsQuietProbe.h
    src/ui/WindowsQuietProbe.cpp
    src/ui/ToastLaunchArgument.h
    src/ui/ToastLaunchArgument.cpp
    src/ui/WindowsToastXml.h
    src/ui/WindowsToastXml.cpp
    src/ui/StartRefusalText.h
    src/ui/StartRefusalText.cpp
  )
endif()
# Windows: the system's quiet read for BeeBEEP's own beep (WindowsQuietReader),
# the native toast (WindowsToastNotifier, C++/WinRT), the shortcut it needs
# (ToastShortcut), the class Windows calls for a click in the notification
# center (ToastActivator), the tray's balloon made silent (SilentTrayBalloon),
# a window's screenshot by Windows' own calls (WindowsWindowGrabber), whose
# the foreground window is (WindowsForegroundProbe), the taskbar's flash
# Qt would not give (WindowsWindowAlert), the window brought in front without
# the keyboard (WindowShower's own part), the text at start nobody would
# read otherwise (WindowsStartOutput) and the share sheet on a file
# (WindowsSystemShare, C++/WinRT).
if(WIN32)
  list(APPEND UI_SOURCES
    src/ui/WindowsStartOutput.h
    src/ui/WindowsStartOutput_win.cpp
    src/ui/WindowsForegroundProbe.h
    src/ui/WindowsForegroundProbe_win.cpp
    src/ui/WindowsInputIdleProbe.h
    src/ui/WindowsInputIdleProbe_win.cpp
    src/ui/WindowsWindowAlert.h
    src/ui/WindowsWindowAlert_win.cpp
    src/ui/WindowShower_win.cpp
    src/ui/WindowsQuietReader.h
    src/ui/WindowsQuietReader_win.cpp
    src/ui/ToastShortcut.h
    src/ui/ToastShortcut_win.cpp
    src/ui/SilentTrayBalloon.h
    src/ui/SilentTrayBalloon_win.cpp
    src/ui/WindowsToastNotifier.h
    src/ui/WindowsToastNotifier_win.cpp
    src/ui/ToastActivator.h
    src/ui/ToastActivator_win.cpp
    src/ui/WindowsWindowGrabber.h
    src/ui/WindowsWindowGrabber_win.cpp
    src/ui/WindowsSystemShare.h
    src/ui/WindowsSystemShare_win.cpp
    src/ui/WindowsMicrophoneConsentReader.h
    src/ui/WindowsMicrophoneConsentReader_win.cpp
    src/ui/WindowsSpeakerVolume.h
    src/ui/WindowsSpeakerVolume_win.cpp
  )
endif()
# Linux and macOS desktop: a refused start of the window shown in a box when
# no terminal reads standard error (UnixStartOutput), as Windows' own above.
if(NOT WIN32 AND NOT ANDROID AND NOT IOS)
  list(APPEND UI_SOURCES
    src/ui/UnixStartOutput.h
    src/ui/UnixStartOutput_unix.cpp
  )
endif()
# Linux desktop: notifications over the session bus, the session's state over logind's,
# the window brought in front without the keyboard on X11 (WindowShower's own part).
if(BEEBEEP_LINUX_DESKTOP)
  list(APPEND UI_SOURCES
    src/ui/FreedesktopNotificationIcon.h
    src/ui/FreedesktopNotificationIcon.cpp
    src/ui/FreedesktopNotifier.h
    src/ui/FreedesktopNotifier.cpp
    src/ui/FreedesktopQuietProbe.h
    src/ui/FreedesktopQuietProbe.cpp
    src/ui/X11FullScreenProbe.h
    src/ui/X11FullScreenProbe.cpp
    src/ui/WindowShower_x11.cpp
    src/ui/FreedesktopSessionProbe.h
    src/ui/FreedesktopSessionProbe.cpp
    src/ui/GioSettingsReader.h
    src/ui/GioSettingsReader.cpp
    src/ui/MutterInputIdleProbe.h
    src/ui/MutterInputIdleProbe.cpp
  )
endif()

# iOS and macOS: where the system's share sheet points ("Share..." on a file
# message), the bubble turned into the native view's coordinates.
if(APPLE)
  list(APPEND UI_SOURCES
    src/ui/ShareSheetAnchor.h
    src/ui/ShareSheetAnchor.cpp
  )
endif()
# iOS and macOS: the system's own symbols (SF Symbols) for the icons that
# have one, asked from NSImage/UIImage at draw time, never shipped.
if(APPLE)
  list(APPEND UI_SOURCES
    src/ui/AppleSymbolRenderer.h
    src/ui/AppleSymbolRenderer_apple.mm
  )
  set_source_files_properties(src/ui/AppleSymbolRenderer_apple.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()
# iOS: the system's own picker of photos and videos (PHPickerViewController),
# behind "Photos and videos" in the composer's "+", and its share sheet
# (UIActivityViewController).
if(IOS)
  list(APPEND UI_SOURCES
    src/ui/IosKeyboardFrame.h
    src/ui/IosKeyboardFrame_ios.mm
    src/ui/IosMediaPickerBackend.h
    src/ui/IosMediaPickerBackend_ios.mm
    src/ui/IosSystemBanner.h
    src/ui/IosSystemBanner_ios.mm
    src/ui/IosSystemShare.h
    src/ui/IosSystemShare_ios.mm
  )
  set_source_files_properties(src/ui/IosKeyboardFrame_ios.mm src/ui/IosMediaPickerBackend_ios.mm src/ui/IosSystemBanner_ios.mm src/ui/IosSystemShare_ios.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()
# macOS: the system's sharing picker (NSSharingServicePicker), Away by itself (MacInputIdleProbe).
if(APPLE AND NOT IOS)
  list(APPEND UI_SOURCES
    src/ui/MacInputIdleProbe.h
    src/ui/MacInputIdleProbe_mac.cpp
    src/ui/MacSystemShare.h
    src/ui/MacSystemShare_mac.mm
    src/ui/UserNotificationCenterInterface.h
    src/ui/AppleUserNotificationCenter.h
    src/ui/AppleUserNotificationCenter_apple.mm
    src/ui/MacUserNotifier.h
    src/ui/MacUserNotifier.cpp
    src/ui/MacSpaceWatcher.h
    src/ui/MacSpaceWatcher_mac.mm
    src/ui/MacWindowOrder.h
    src/ui/MacWindowOrder_mac.mm
  )
  set_source_files_properties(src/ui/MacSpaceWatcher_mac.mm src/ui/MacSystemShare_mac.mm src/ui/AppleUserNotificationCenter_apple.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()

# Android: the foreground service a session that needs the microphone keeps,
# its periodic wake, the shade the chat notifications are drawn in, the
# system's photo picker, its share sheet and how the previous process ended
# (their Java classes are under assets/android/src).
if(ANDROID)
  list(APPEND UI_SOURCES
    src/ui/AndroidBackgroundWake.h
    src/ui/AndroidBackgroundWake_android.cpp
    src/ui/AndroidExitReason.h
    src/ui/AndroidExitReason_android.cpp
    src/ui/AndroidForegroundService.h
    src/ui/AndroidForegroundService_android.cpp
    src/ui/AndroidMediaPickerBackend.h
    src/ui/AndroidMediaPickerBackend_android.cpp
    src/ui/AndroidNotificationShade.h
    src/ui/AndroidNotificationShade_android.cpp
    src/ui/AndroidSystemBanner.h
    src/ui/AndroidSystemBanner_android.cpp
    src/ui/AndroidSystemShare.h
    src/ui/AndroidSystemShare_android.cpp
  )
endif()

# The voice notes' recorder: BeeBEEP's own Opus stack or Qt Multimedia's
# recorder, as BEEBEEP_VOICE_NOTES_ON_OPUS chose above.
if(BEEBEEP_VOICE_NOTES_ON_OPUS)
  list(APPEND UI_SOURCES
    src/ui/OpusVoiceRecorderBackend.h
    src/ui/OpusVoiceRecorderBackend.cpp
    src/ui/OpusVoiceRecordingWorker.h
    src/ui/OpusVoiceRecordingWorker.cpp
  )
else()
  list(APPEND UI_SOURCES
    src/ui/QtMultimediaVoiceRecorderBackend.h
    src/ui/QtMultimediaVoiceRecorderBackend.cpp
  )
endif()

# -----------------------------------------------------------------------------
# Target definition
# -----------------------------------------------------------------------------

qt_add_executable(beebeep
  MANUAL_FINALIZATION
  ${UI_SOURCES}
  src/app/Main.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/Version.h
)
add_dependencies(beebeep generate_version_header)
beebeep_target_warnings(beebeep)

# -----------------------------------------------------------------------------
# QML Module Configuration
# -----------------------------------------------------------------------------
set(QML_MAIN "${CMAKE_CURRENT_SOURCE_DIR}/src/qml/Main.qml")
if(NOT EXISTS "${QML_MAIN}")
  message(FATAL_ERROR "Main.qml not found at: ${QML_MAIN}")
endif()

# Explicitly set QML import path for Qt Creator QML Code Model / Language Server
set(QML_IMPORT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/qml" CACHE STRING "QML Import Paths" FORCE)

# DateTimeFormat.js already declares `.pragma library` and every user
# imports it by relative path ("DateTimeFormat.js" as DateTimeFormat), so it
# needs no qmldir entry. Without this, Qt warns at configure time that the
# pragma is missing: qt_add_qml_module() only scans a .js file's first 128
# bytes for it, and the license header pushes it past that.
set_source_files_properties(src/qml/components/ArchiveText.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/DateTimeFormat.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/NameListText.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/FileSizeText.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/RichWords.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/KeepMessagesText.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/MenuInk.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/PresenceText.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/TextSizeText.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/IconSource.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/ListKeyboard.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)
set_source_files_properties(src/qml/components/LocalPicture.js
  PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE
)

qt_add_qml_module(beebeep
  URI BeeBEEP
  VERSION 1.0
  RESOURCE_PREFIX "/qt/qml"
  QML_FILES
    src/qml/Main.qml
    src/qml/Shell.qml
    src/qml/screens/HomeScreen.qml
    src/qml/screens/FirstRunScreen.qml
    src/qml/screens/DatabaseRecoveryScreen.qml
    src/qml/screens/DataFolderHeldWindow.qml
    src/qml/screens/BackupRestoreScreen.qml
    src/qml/screens/IdentityUnavailableScreen.qml
    src/qml/screens/ContactsScreen.qml
    src/qml/screens/ContactDetailScreen.qml
    src/qml/screens/SearchUsersScreen.qml
    src/qml/screens/SearchWaysScreen.qml
    src/qml/screens/ChatsScreen.qml
    src/qml/screens/CreateGroupScreen.qml
    src/qml/screens/GroupDetailScreen.qml
    src/qml/screens/ColorSelectorScreen.qml
    src/qml/screens/MyProfileScreen.qml
    src/qml/screens/YouScreen.qml
    src/qml/screens/AppsScreen.qml
    src/qml/screens/CatalogueScreen.qml
    src/qml/screens/SettingsScreen.qml
    src/qml/screens/SettingsGeneralScreen.qml
    src/qml/screens/SettingsPreferencesScreen.qml
    src/qml/screens/SettingsPrivacyScreen.qml
    src/qml/screens/SettingsOfficeScreen.qml
    src/qml/screens/SettingsNotificationsScreen.qml
    src/qml/screens/SettingsAudioScreen.qml
    src/qml/screens/SettingsAppearanceScreen.qml
    src/qml/screens/EmojiStickersScreen.qml
    src/qml/screens/SettingsNetworkScreen.qml
    src/qml/screens/SettingsSecurityScreen.qml
    src/qml/screens/SettingsHelpScreen.qml
    src/qml/screens/SettingsDataScreen.qml
    src/qml/screens/CrashReportScreen.qml
    src/qml/screens/RelayModeScreen.qml
    src/qml/screens/BluetoothRecognitionScreen.qml
    src/qml/screens/BlockedBusinessesScreen.qml
    src/qml/screens/BeepDistanceScreen.qml
    src/qml/screens/EarlierBeepsScreen.qml
    src/qml/screens/EffortLevelScreen.qml
    src/qml/screens/TextSizeScreen.qml
    src/qml/screens/ThemeModeScreen.qml
    src/qml/screens/AllTipsScreen.qml
    src/qml/screens/AudioDeviceScreen.qml
    src/qml/screens/LanguageScreen.qml
    src/qml/screens/AutoDownloadScreen.qml
    src/qml/screens/PresetMessagesScreen.qml
    src/qml/screens/PresetMessageEditScreen.qml
    src/qml/screens/PollCreateScreen.qml
    src/qml/screens/CodeComposeScreen.qml
    src/qml/screens/CodeViewerScreen.qml
    src/qml/screens/PollVotesScreen.qml
    src/qml/screens/AlbumScreen.qml
    src/qml/screens/ShortcutsScreen.qml
    src/qml/screens/ConsoleSettingsScreen.qml
    src/qml/screens/ShareModeScreen.qml
    src/qml/screens/CloseActionScreen.qml
    src/qml/screens/StartWindowScreen.qml
    src/qml/screens/ChatWindowsScreen.qml
    src/qml/screens/StatusShareScreen.qml
    src/qml/screens/AwayAfterScreen.qml
    src/qml/screens/KeepMessagesScreen.qml
    src/qml/screens/BeepSoundScreen.qml
    src/qml/screens/AddCircleScreen.qml
    src/qml/screens/CreditsScreen.qml
    src/qml/screens/LicenseScreen.qml
    src/qml/screens/SplashScreen.qml
    src/qml/screens/DefaultChatPeopleScreen.qml
    src/qml/screens/GroupAdminsEditScreen.qml
    src/qml/screens/AddGroupMemberScreen.qml
    src/qml/screens/ConversationScreen.qml
    src/qml/screens/MessageInfoScreen.qml
    src/qml/screens/ForwardScreen.qml
    src/qml/screens/LegacyImportScreen.qml
    src/qml/screens/ClockScreen.qml
    src/qml/screens/FirstKeyReviewScreen.qml
    src/qml/screens/FileTransfersScreen.qml
    src/qml/screens/ArchiveListScreen.qml
    src/qml/screens/ArchiveViewerScreen.qml
    src/qml/screens/PluginInviteScreen.qml
    src/qml/screens/PluginSessionScreen.qml
    src/qml/screens/MiniAppImageChatScreen.qml
    src/qml/screens/MiniAppSessionScreen.qml
    src/qml/screens/PluginSessionWindow.qml
    src/qml/screens/MiniAppLaunch.qml
    src/qml/screens/MiniAppViewHost.qml
    src/qml/screens/PluginLoadNoticesScreen.qml
    src/qml/screens/MiniAppInfoScreen.qml
    src/qml/components/Icon.qml
    src/qml/components/AdministratorMark.qml
    src/qml/components/AppActionRouter.qml
    src/qml/components/AppMenuBar.qml
    src/qml/components/AppMenuItem.qml
    src/qml/components/AppShortcuts.qml
    src/qml/components/IconButton.qml
    src/qml/components/CopyButton.qml
    src/qml/components/ActionButton.qml
    src/qml/components/NavTab.qml
    src/qml/components/ScreenHeader.qml
    src/qml/components/ScreenStack.qml
    src/qml/components/TabPane.qml
    src/qml/components/KeyboardAvoider.qml
    src/qml/components/SearchField.qml
    src/qml/components/FilterPills.qml
    src/qml/components/UnreadBadge.qml
    src/qml/components/BluetoothBadge.qml
    src/qml/components/BluetoothFoundNote.qml
    src/qml/components/FileCard.qml
    src/qml/components/AlbumGrid.qml
    src/qml/components/FileDropArea.qml
    src/qml/components/ListSearchHeader.qml
    src/qml/components/LowRoom.qml
    src/qml/components/InfoChip.qml
    src/qml/components/Hexagon.qml
    src/qml/components/Honeycomb.qml
    src/qml/components/LegacyPeerNote.qml
    src/qml/components/LegacyTag.qml
    src/qml/components/RowTag.qml
    src/qml/components/SenderTag.qml
    src/qml/components/PinnedSearchField.qml
    src/qml/components/PlainLabel.qml
    src/qml/components/CheckedLine.qml
    src/qml/components/PlainText.qml
    src/qml/components/RichWordsEdit.qml
    src/qml/components/RichWordsText.qml
    src/qml/components/PlainToolTip.qml
    src/qml/components/ButtonFlow.qml
    src/qml/components/NoticeBar.qml
    src/qml/components/PageScrollBar.qml
    src/qml/components/SearchPulse.qml
    src/qml/components/PinnedActionBar.qml
    src/qml/components/TipCard.qml
    src/qml/components/TopBanner.qml
    src/qml/components/TopBarWish.qml
    src/qml/components/MoreStatesChip.qml
    src/qml/components/RingStrip.qml
    src/qml/components/InCallBar.qml
    src/qml/components/MiniAppSessionBar.qml
    src/qml/components/OverlayCoverage.qml
    src/qml/components/LeaveGameDialog.qml
    src/qml/components/SharingBar.qml
    src/qml/components/ShareScreenDialog.qml
    src/qml/components/ScreenshotSourceDialog.qml
    src/qml/components/StagedAttachmentStrip.qml
    src/qml/components/BreathingDots.qml
    src/qml/components/CallButton.qml
    src/qml/components/RingScreen.qml
    src/qml/components/RingWindow.qml
    src/qml/components/ChatWindow.qml
    src/qml/components/WindowNotices.qml
    src/qml/components/ThemedWindow.qml
    src/qml/components/ThemedMenu.qml
    src/qml/components/PageHeader.qml
    src/qml/components/AppPluginRow.qml
    src/qml/components/MiniAppStarter.qml
    src/qml/components/MiniAppWays.qml
    src/qml/components/CatalogueScope.qml
    src/qml/components/SettingsSectionList.qml
    src/qml/components/OwnStatusSection.qml
    src/qml/components/SettingsSection.qml
    src/qml/components/SettingsPage.qml
    src/qml/components/SettingsRow.qml
    src/qml/components/StartAtLoginRow.qml
    src/qml/components/GroupRulesCard.qml
    src/qml/components/ChoiceRow.qml
    src/qml/components/InfoRow.qml
    src/qml/components/FieldRow.qml
    src/qml/components/FieldHint.qml
    src/qml/components/ManyLineField.qml
    src/qml/components/PasswordMeter.qml
    src/qml/components/SuggestFieldRow.qml
    src/qml/components/TextSizeText.js
    src/qml/components/ValueField.qml
    src/qml/components/DateFieldRow.qml
    src/qml/components/DatePicker.qml
    src/qml/components/MemberRow.qml
    src/qml/components/PresenceDot.qml
    src/qml/components/PresenceAvatar.qml
    src/qml/components/PresenceLine.qml
    src/qml/components/AvatarImage.qml
    src/qml/components/AvatarCameraButton.qml
    src/qml/components/AvatarCropScreen.qml
    src/qml/components/AvatarPhotoChooser.qml
    src/qml/components/AvatarPicker.qml
    src/qml/components/ContactDelegate.qml
    src/qml/components/CircleSectionHeader.qml
    src/qml/components/ComposerActionsMenu.qml
    src/qml/components/ContextMenu.qml
    src/qml/components/CardMenuItem.qml
    src/qml/components/RadioMenuItem.qml
    src/qml/components/MenuInk.js
    src/qml/components/ChatRowMenu.qml
    src/qml/components/DeleteMessageDialog.qml
    src/qml/components/DeleteConversationDialog.qml
    src/qml/components/RemoveFromListDialog.qml
    src/qml/components/LinkContactDialog.qml
    src/qml/components/ContactPickerDialog.qml
    src/qml/components/AssociateChatDialog.qml
    src/qml/components/BatteryExemptionDialog.qml
    src/qml/components/NewMessagesBar.qml
    src/qml/components/NotDeliveredDialog.qml
    src/qml/components/OtherChatLine.qml
    src/qml/components/AttachmentGoneDialog.qml
    src/qml/components/FirstContactPanel.qml
    src/qml/components/FirewallNotice.qml
    src/qml/components/SearchBanner.qml
    src/qml/components/ThinProgressBar.qml
    src/qml/components/SearchDistanceControl.qml
    src/qml/components/SegmentedTabs.qml
    src/qml/components/UsersPlaceholder.qml
    src/qml/components/ChatListDelegate.qml
    src/qml/components/PresenceMark.qml
    src/qml/components/RecipientPicker.qml
    src/qml/components/MessageActionsPopup.qml
    src/qml/components/MessageBubble.qml
    src/qml/components/MessageTimeTicks.qml
    src/qml/components/VoiceWaveform.qml
    src/qml/components/RemovePhotoButton.qml
    src/qml/components/RoundIconButton.qml
    src/qml/components/ToggleSwitch.qml
    src/qml/components/WrappingSwitch.qml
    src/qml/components/WrappingRadioButton.qml
    src/qml/components/CardDialog.qml
    src/qml/components/CancelTransferDialog.qml
    src/qml/components/ConfirmAction.qml
    src/qml/components/CheckBoxRow.qml
    src/qml/components/ConfirmDialog.qml
    src/qml/components/PeopleConfirmDialog.qml
    src/qml/components/EmojiPicker.qml
    src/qml/components/MentionPicker.qml
    src/qml/components/PresetMessagePicker.qml
    src/qml/components/PollCard.qml
    src/qml/components/CodeBlock.qml
    src/qml/components/DateTimeFormat.js
    src/qml/components/NameListText.js
    src/qml/components/PresenceText.js
    src/qml/components/KeepMessagesText.js
    src/qml/components/FileSizeText.js
    src/qml/components/RichWords.js
    src/qml/components/ArchiveText.js
    src/qml/components/IconSource.js
    src/qml/components/ListKeyboard.js
    src/qml/components/LocalPicture.js
    src/qml/components/ArchiveCard.qml
    src/qml/components/BackupDialog.qml
    src/qml/components/BackupSheet.qml
    src/qml/components/RestoreBackupFlow.qml
)

# -----------------------------------------------------------------------------
# Resources & Translations
# -----------------------------------------------------------------------------
target_sources(beebeep PRIVATE assets/icons/icons.qrc)

# assets/themes/ is deliberately NOT part of qt_add_qml_module()'s
# QML_FILES above -- ThemeController loads it from a real filesystem path
# at runtime (QUrl::fromLocalFile()) so a graphic developer's edit is
# picked up on the next relaunch with zero C++ touched. This step just
# mirrors the checked-in source of truth next to the built executable. The
# very same file is ALSO compiled in below as a plain resource
# (qrc:/themes/...), never through the QML module: that copy is
# ThemeController's fallback on desktop and the only copy a packaged
# Android/iOS build has -- one source file, two delivery paths.
#
# **Deliberately not a plain POST_BUILD add_custom_command** (tried first,
# reverted): with the Ninja generator, a POST_BUILD step only runs when
# the beebeep target itself actually rebuilds -- a graphic developer who
# edits only a .qml theme file and reruns "ninja beebeep" would get a
# clean, up-to-date beebeep binary with nothing to relink, so the copy
# would silently never fire and they'd keep seeing the stale deployed
# copy. Made an explicit build output instead, keyed off the real theme
# files (CONFIGURE_DEPENDS so a file added/removed later is picked up on
# the next build without a manual reconfigure), so Ninja reruns the copy
# whenever they actually change, independent of whether beebeep's own
# C++/QML sources did.
# Not on macOS: Contents/MacOS holds code only (codesign refuses a .qml
# there) and a signed bundle must not be edited; BeeBEEP reads the user's
# copy from its data folder instead, and the compiled-in one is rebuilt
# whenever the source file changes.
if(NOT (APPLE AND NOT IOS))
  file(GLOB BEEBEEP_THEME_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/themes/*.qml")
  add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/beebeep_themes_copied.stamp"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/themes"
      "$<TARGET_FILE_DIR:beebeep>/themes"
    COMMAND ${CMAKE_COMMAND} -E touch "${CMAKE_CURRENT_BINARY_DIR}/beebeep_themes_copied.stamp"
    DEPENDS ${BEEBEEP_THEME_FILES}
    COMMENT "Copying beebeep theme files next to the built executable"
  )
  add_custom_target(beebeep_themes ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/beebeep_themes_copied.stamp")
  add_dependencies(beebeep beebeep_themes)
endif()

# -----------------------------------------------------------------------------
# Bundled color-emoji font (Windows + Linux desktop only)
# -----------------------------------------------------------------------------
# Noto Color Emoji, the CBDT build Qt's own docs recommend for non-Android
# platforms, installed at startup by EmojiFont::install(). Windows 10's Segoe
# UI Emoji is frozen at an old Unicode version and minimal Linux installs have
# no color-emoji font at all; macOS/iOS keep Apple Color Emoji and Android
# keeps the system Noto, which the OS itself keeps current. **Deliberately a
# committed copy with a family of its own, "BeeBEEP Noto Color Emoji"**: an
# application font added before Qt first fills its system font database loses
# to a system file of the same family, and Ubuntu's fonts-noto-color-emoji is
# "Noto Color Emoji" too, and older -- every newer emoji then drew in pieces.
# The copy is Google's NotoColorEmoji_WindowsCompatible.ttf of the tag
# v${BEEBEEP_EMOJI_FONT_VERSION}, its name table alone changed, made once per
# Noto release with fontTools (never in the build): about 10 MB in the
# history each time.
if(WIN32 OR BEEBEEP_LINUX_DESKTOP)
  set(BEEBEEP_BUNDLE_EMOJI_FONT ON)
else()
  set(BEEBEEP_BUNDLE_EMOJI_FONT OFF)
endif()

if(BEEBEEP_BUNDLE_EMOJI_FONT)
  set(BEEBEEP_EMOJI_FONT_VERSION "2.051")
  set(BEEBEEP_EMOJI_FONT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts")
  set(BEEBEEP_EMOJI_FONT_FILE "${BEEBEEP_EMOJI_FONT_DIR}/BeeBEEPNotoColorEmoji.ttf")

  # BIG_RESOURCES: rcc writes the ~10 MB straight into an object file instead
  # of a C++ array the compiler would have to chew through.
  qt_add_resources(beebeep "emoji_font"
    PREFIX "/fonts"
    BASE "${BEEBEEP_EMOJI_FONT_DIR}"
    BIG_RESOURCES
    FILES "${BEEBEEP_EMOJI_FONT_FILE}"
  )
  target_compile_definitions(beebeep PRIVATE
    BEEBEEP_BUNDLE_EMOJI_FONT
    "BEEBEEP_EMOJI_FONT_VERSION=\"${BEEBEEP_EMOJI_FONT_VERSION}\""
  )
endif()

# Full license texts of the third-party software About lists, read by
# ThirdPartyComponents from :/licenses/<name>.txt. Committed, not fetched:
# they change only when a dependency changes license (QtKeychain.txt's
# copyright lines come from its source headers -- recheck them when
# BEEBEEP_QTKEYCHAIN_VERSION moves).
set(BEEBEEP_LICENSE_FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Qt.txt"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/OpenSSL.txt"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/SQLite.txt"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Argon2.txt"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/zlib.txt"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/MaterialSymbols.txt"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Unicode.txt"
)
if(NOT APPLE)
  list(APPEND BEEBEEP_LICENSE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/QtKeychain.txt")
endif()
if(BEEBEEP_BUNDLE_EMOJI_FONT)
  list(APPEND BEEBEEP_LICENSE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/NotoColorEmoji.txt")
endif()
if(BEEBEEP_USE_LEGACY_BRIDGE)
  list(APPEND BEEBEEP_LICENSE_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/TinyECDH.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Rijndael.txt")
endif()
# The audio libraries, where the app itself links them: opus and ogg with
# BeeBEEP's own voice-note recorder or the static call plugin, webrtc and
# the abseil inside it with the static call plugin only. A desktop's shared
# call plugin carries all four in its own folder too (the plugin section
# below). The versions come from the prefix (BeebeepAudioLibs.cmake).
if(BEEBEEP_VOICE_NOTES_ON_OPUS OR BEEBEEP_STATIC_CALL_PLUGIN)
  list(APPEND BEEBEEP_LICENSE_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Opus.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Ogg.txt")
  target_compile_definitions(beebeep PRIVATE
    "BEEBEEP_OPUS_VERSION=\"${BEEBEEP_OPUS_VERSION}\""
    "BEEBEEP_OGG_VERSION=\"${BEEBEEP_OGG_VERSION}\"")
endif()
if(BEEBEEP_STATIC_CALL_PLUGIN)
  list(APPEND BEEBEEP_LICENSE_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/WebRtcAudioProcessing.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Abseil.txt")
  target_compile_definitions(beebeep PRIVATE
    "BEEBEEP_WEBRTC_APM_VERSION=\"${BEEBEEP_WEBRTC_APM_VERSION}\""
    "BEEBEEP_ABSEIL_VERSION=\"${BEEBEEP_ABSEIL_VERSION}\"")
endif()
qt_add_resources(beebeep "licenses"
  PREFIX "/licenses"
  BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses"
  FILES ${BEEBEEP_LICENSE_FILES}
)

# BeeBEEP's own beep (NotificationSound), desktop only: a phone's
# notification carries the sound the person chose for the app.
if(NOT ANDROID AND NOT IOS)
  qt_add_resources(beebeep "sounds"
    PREFIX "/sounds"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/sounds"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/sounds/beep.wav"
          "${CMAKE_CURRENT_SOURCE_DIR}/assets/sounds/beep5.wav" # 5.x's quieter beep, a choice of its own
  )
endif()

# The emoji catalog (EmojiCatalog: the picker and the chat's large emoji), on every platform: generated
# from Unicode's emoji-test.txt by scripts/generate_emoji_catalog.py and
# committed, ~15 KB.
qt_add_resources(beebeep "emoji_catalog"
  PREFIX "/emoji"
  BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/emoji"
  FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/emoji/emoji-catalog.txt"
)

qt_add_resources(beebeep "themes"
  PREFIX "/themes"
  BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/themes"
  FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/themes/beebeep-custom-theme.qml"
)

# The shipped languages, as Qt locale names: the one list the .ts/.qm pairs,
# the embedded resources and scripts/update_translations.sh all derive from.
# translations/languages.json lists the same codes (a test keeps them in
# sync). beebeep_xx.ts, the template, is deliberately not here: it never
# compiles.
set(BEEBEEP_TRANSLATION_CODES
  ar bg cs de el en es es_ES fa fr hu id it ja ko nb nl pl pt pt_PT ro ru sk sr sv tr uk vi zh_CN zh_TW
)
set(BEEBEEP_TS_FILES "")
set(BEEBEEP_QM_FILES "")
foreach(code IN LISTS BEEBEEP_TRANSLATION_CODES)
  list(APPEND BEEBEEP_TS_FILES "${CMAKE_CURRENT_SOURCE_DIR}/translations/beebeep_${code}.ts")
  list(APPEND BEEBEEP_QM_FILES "${CMAKE_CURRENT_SOURCE_DIR}/translations/beebeep_${code}.qm")
endforeach()

if(TARGET Qt6::lrelease)
  # The .qm files are generated straight into the source tree's
  # translations/ directory rather than the build dir -- they get committed
  # alongside the .ts files they came from, and a build that never runs
  # lrelease itself (mobile, a Qt without LinguistTools) just embeds the
  # committed copies below.
  foreach(ts_file qm_file IN ZIP_LISTS BEEBEEP_TS_FILES BEEBEEP_QM_FILES)
    add_custom_command(
      OUTPUT "${qm_file}"
      COMMAND Qt6::lrelease -silent "${ts_file}" -qm "${qm_file}"
      DEPENDS "${ts_file}"
      COMMENT "Generating ${qm_file}"
      VERBATIM
    )
  endforeach()
  add_custom_target(beebeep_translations_qm ALL DEPENDS ${BEEBEEP_QM_FILES})
  add_dependencies(beebeep beebeep_translations_qm)
endif()

# Embeds the committed .qm files under :/translations, where
# TranslationLoader looks after the translations folder. Every executable
# embeds the same set; WITH_LANGUAGE_LIST adds languages.json, the list
# LanguageListModel shows (the GUI and its tests only).
#
# **Deliberately reads this directory's own definitions**, never the
# caller's: a project adding this one may call it from a directory of its
# own, where BEEBEEP_QM_FILES is not defined and PROJECT_SOURCE_DIR is its.
function(beebeep_add_translations_resource target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "WITH_LANGUAGE_LIST" "" "")
  get_directory_property(resource_files DIRECTORY "${CMAKE_CURRENT_FUNCTION_LIST_DIR}" DEFINITION BEEBEEP_QM_FILES)
  if(arg_WITH_LANGUAGE_LIST)
    list(APPEND resource_files "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/translations/languages.json")
  endif()
  # One resource name per target: two targets of one directory sharing a
  # name share the generated .qt/rcc/<name>.qrc too, and the last one wins.
  qt_add_resources(${target} "${target}_translations"
    PREFIX "/translations"
    BASE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/translations"
    FILES ${resource_files}
  )
  if(TARGET beebeep_translations_qm AND NOT target STREQUAL "beebeep")
    add_dependencies(${target} beebeep_translations_qm)
  endif()
endfunction()

beebeep_add_translations_resource(beebeep WITH_LANGUAGE_LIST)

# Add Qt Quick Controls 2 configuration file to root resources
qt_add_resources(beebeep "qtquickcontrols2_config"
  PREFIX "/"
  FILES assets/icons/qtquickcontrols2.conf
)

# -----------------------------------------------------------------------------
# Configuration & Link Libraries
# -----------------------------------------------------------------------------
target_include_directories(beebeep PRIVATE
  src/app
  src/ui
  ${CMAKE_CURRENT_BINARY_DIR}
)

# Enable BEEBEEP_DEBUG flag only for Debug configurations
target_compile_definitions(beebeep PRIVATE
  $<$<CONFIG:Debug>:BEEBEEP_DEBUG>
  "BEEBEEP_QTKEYCHAIN_VERSION=\"${BEEBEEP_QTKEYCHAIN_VERSION}\""
)

# Link essential Qt modules (Core, Network, Sql, ... come with core)
target_link_libraries(beebeep PRIVATE
  core
  Qt6::Gui
  Qt6::Quick
  Qt6::QuickControls2
  Qt6::QuickDialogs2
  Qt6::QuickEffectsPrivate
  Qt6::QuickPrivate
  Qt6::QuickTemplates2Private
  Qt6::Qml
  Qt6::Svg
  Qt6::Multimedia
  beebeep-audio-device
)

if(BEEBEEP_HAS_WEBVIEW)
  target_link_libraries(beebeep PRIVATE Qt6::WebView)
  target_compile_definitions(beebeep PRIVATE BEEBEEP_HAS_WEBVIEW)
  # The one QML file that creates a WebView, loaded only where a backend exists.
  qt_target_qml_sources(beebeep QML_FILES src/qml/screens/MiniAppWebView.qml)
endif()

if(IOS)
  # Qt6::Multimedia's default plugin set on Apple platforms pulls in both
  # backends -- QDarwinMediaPlugin (native, AVFoundation) and
  # QFFmpegMediaPlugin. The FFmpeg one is unusable on iOS: Qt 6.12.0's own
  # bundled `lib/ffmpeg/*.xcframework`s ship only an `ios-arm64` (device)
  # and an `ios-x86_64-simulator` slice -- confirmed via each slice's
  # Mach-O LC_BUILD_VERSION platform tag -- so the `ios_simulator_arm64`
  # kit (the actual Apple Silicon Simulator) has no matching FFmpeg binary
  # at all, and linking fails. Restricting to the Darwin plugin sidesteps the
  # whole broken package instead of trying to work around it: it is Apple's
  # own native backend, ships a real slice for every Apple destination, and
  # macOS already uses it by default without anyone needing to ask.
  # **Any build but Debug links the plugin policy's plugins and no other**
  # (the ios key, applied where the policy is read, below): FFmpeg is not
  # in it. A Debug build keeps Qt's defaults, the QML debugger with them,
  # minus FFmpeg.
  if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    qt_import_plugins(beebeep INCLUDE Qt6::QDarwinMediaPlugin EXCLUDE Qt6::QFFmpegMediaPlugin)

    # HEIC, the camera's own format, read through the system's codec: a
    # photo chosen from Files is reduced for Bluetooth like any other. Said
    # aloud when the Qt in use lacks it (qtimageformats not installed).
    if(TARGET Qt6::QMacHeifPlugin)
      qt_import_plugins(beebeep INCLUDE Qt6::QMacHeifPlugin)
    else()
      message(WARNING "Qt6::QMacHeifPlugin not found: this iOS build reads no HEIC picture (install Qt's qtimageformats)")
    endif()
  endif()

  # Qt6QDarwinMediaPluginTargets.cmake's own INTERFACE_LINK_LIBRARIES omits
  # VideoToolbox despite qdarwinformatsinfo.mm needing
  # kVTVideoEncoderList_CodecType -- another small gap in Qt's package,
  # like the missing FFmpeg xcframework wiring above.
  target_link_libraries(beebeep PRIVATE "-framework VideoToolbox")

  # IosMediaPickerBackend_ios.mm: the picker, the photo's scaling and the
  # video's first frame.
  target_link_libraries(beebeep PRIVATE "-framework PhotosUI" "-framework ImageIO" "-framework UniformTypeIdentifiers" "-framework AVFoundation")
endif()

if(NOT ANDROID AND NOT IOS)
  target_link_libraries(beebeep PRIVATE Qt6::Widgets)
endif()

if(BEEBEEP_VOICE_NOTES_ON_OPUS)
  target_link_libraries(beebeep PRIVATE beebeep-audio)
  target_compile_definitions(beebeep PRIVATE BEEBEEP_VOICE_NOTES_ON_OPUS)
endif()

# The bridge's voice conversion (LegacyVoiceConverter: Opus to a 5.x's WAV
# and back), wherever the app links the audio library -- the Opus recorder
# on a desktop, the static call plugin on a phone. **Deliberately not the
# recorder's choice**: a phone recording through Qt Multimedia still
# converts a forwarded note and a 5.x's WAV. Elsewhere a note goes to a 5.x
# as recorded and a 5.x's WAV is kept as it came.
if(BEEBEEP_USE_LEGACY_BRIDGE AND (BEEBEEP_VOICE_NOTES_ON_OPUS OR BEEBEEP_STATIC_CALL_PLUGIN))
  target_sources(beebeep PRIVATE
    src/app/LegacyVoiceConverter.h
    src/app/LegacyVoiceConverter.cpp
  )
  target_link_libraries(beebeep PRIVATE beebeep-audio)
  target_compile_definitions(beebeep PRIVATE BEEBEEP_LEGACY_VOICE_CONVERSION)
endif()

# WindowsQuietReader_win.cpp: the session's lock (WTSQuerySessionInformation);
# SHQueryUserNotificationState is shell32's, a default library of MSVC.
# WindowsToastNotifier_win.cpp and WindowsSystemShare_win.cpp: the Windows
# Runtime (windowsapp), through the Windows SDK's own C++/WinRT headers --
# nothing to fetch or generate.
# WindowsWindowGrabber_win.cpp: the frame Windows draws and a cloaked window
# (DwmGetWindowAttribute, dwmapi).
# WindowsSpeakerVolume_win.cpp: the audio devices through COM (ole32, a default library).
# MailProgram.cpp: who takes a mailto link (AssocQueryStringW, shlwapi).
if(WIN32)
  target_link_libraries(beebeep PRIVATE wtsapi32 windowsapp dwmapi shlwapi)
endif()

# ScreenCapturePermissionGate.cpp: the Screen Recording permission
# (CGPreflightScreenCaptureAccess, CGRequestScreenCaptureAccess).
# MacSystemShare_mac.mm: the sharing picker (AppKit).
# AppleSymbolRenderer_apple.mm: SF Symbols through NSImage (AppKit).
if(APPLE AND NOT IOS)
  target_link_libraries(beebeep PRIVATE "-framework ApplicationServices" "-framework CoreGraphics" "-framework AppKit" "-framework ServiceManagement")
  # AppleUserNotificationCenter_apple.mm: the system's notifications, its question, the Dock badge's permission.
  target_link_libraries(beebeep PRIVATE "-framework UserNotifications")
  # StartAtLoginMainApp: BeeBEEP as the login item; LoginLaunchDetector: the login's open event.
  # The earlier builds' launch agent list stays in the bundle only so StartAtLoginMainApp can unregister it.
  target_sources(beebeep PRIVATE src/ui/StartAtLoginMainApp.h src/ui/StartAtLoginMainApp_mac.mm src/ui/LoginLaunchDetector.h src/ui/LoginLaunchDetector_mac.mm
    assets/macos/net.beebeep.beebeep.login.plist)
  set_source_files_properties(assets/macos/net.beebeep.beebeep.login.plist PROPERTIES MACOSX_PACKAGE_LOCATION "Library/LaunchAgents")
endif()

# The administrator's template (packaging/beebeep-template.rc), every option
# of beebeep.rc commented at its default: beside the program, never under the
# name BeeBEEP reads, so an update replaces it and never an administrator's
# beebeep.rc. macOS: inside the bundle, Contents/Resources; Windows: the
# program folder; Linux: share/doc/beebeep/examples (the desktop component
# below). No package carries a beebeep.rc.
set(BEEBEEP_RC_TEMPLATE "${CMAKE_CURRENT_SOURCE_DIR}/packaging/beebeep-template.rc")
if(APPLE AND NOT IOS)
  target_sources(beebeep PRIVATE "${BEEBEEP_RC_TEMPLATE}")
  set_source_files_properties("${BEEBEEP_RC_TEMPLATE}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()

# -----------------------------------------------------------------------------
# OpenSSL Platform Specific Configurations
# -----------------------------------------------------------------------------
# Desktop gets OpenSSL through core; Android needs the shared libraries
# listed on the executable itself to bundle them in the APK.
if(ANDROID)
  beebeep_link_android_openssl(beebeep)
endif()

# -----------------------------------------------------------------------------
# Target Properties & Platform Specific Configurations
# -----------------------------------------------------------------------------
set_target_properties(beebeep PROPERTIES
  OUTPUT_NAME "beebeep"
  MACOSX_BUNDLE TRUE
  WIN32_EXECUTABLE TRUE
)

# Windows: each executable's icon and version block (assets/windows/
# beebeep.rc.in). The description is what Windows names the firewall's
# question, its rule and the "Allowed apps" row with.
if(WIN32)
  function(beebeep_windows_resources target description)
    set(BEEBEEP_RC_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/generated/windows/beebeep.ico")
    set(BEEBEEP_RC_DESCRIPTION "${description}")
    set(BEEBEEP_RC_NAME "${target}")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/windows/beebeep.rc.in" "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc" @ONLY)
    target_sources(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc")
    # **Deliberately the icon a dependency of the .rc**: Ninja records none for
    # a file the .rc names, so a regenerated .ico rebuilt nothing and a reused
    # build folder, a release's too, kept the old icon in the executable.
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/${target}.rc" TARGET_DIRECTORY ${target} PROPERTIES OBJECT_DEPENDS "${BEEBEEP_RC_ICON}")
  endfunction()

  # Each executable's application manifest (assets/windows/beebeep.manifest.in):
  # the process's ANSI code page UTF-8, so text that is not ASCII keeps every
  # character through QString::toLocal8Bit() -- qPrintable() in every log line
  # --, through argv and through the libraries' ANSI calls; a manifest in the
  # sources replaces Qt's, so it repeats what Qt's carries. identity names the
  # executable (its assemblyIdentity). Callable from any folder of the build,
  # the test runners' included.
  set(BEEBEEP_MANIFEST_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}.0" CACHE INTERNAL "The version in the Windows manifests")
  function(beebeep_windows_manifest target identity)
    set(BEEBEEP_MANIFEST_IDENTITY "${identity}")
    configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/assets/windows/beebeep.manifest.in" "${CMAKE_CURRENT_BINARY_DIR}/${target}.manifest" @ONLY)
    target_sources(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/${target}.manifest")
  endfunction()

  beebeep_windows_resources(beebeep "BeeBEEP")
  beebeep_windows_manifest(beebeep "net.beebeep.beebeep")
endif()

if(ANDROID)
  # Target SDK 36: Google Play requires it for new apps and updates since
  # 2026-08-31. **Deliberately not 34**: Qt 6.12's
  # QtWindowInsetsController.edgeToEdgeEnabled() assumes edge-to-edge on any
  # Android 16 device without looking at the target SDK, so a target of 34
  # there leaves the surface under the status bar with the bottom cut off.
  # The min SDK is Qt's own default, 28, **pinned here** because
  # scripts/build_audio_libs.sh --android reads it from this line and builds
  # the audio libraries for that API level: the two move together.
  # The version both ways from Version.txt: the name as written, the code
  # MAJOR x 10000 + MINOR x 100 + PATCH (5.99.0 is 59900, 6.0.0 is 60000),
  # which only grows while minor and patch stay under 100. Left unset, the
  # APK carries versionCode 0 and no versionName ("null" on One UI's app pages).
  if(PROJECT_VERSION_MINOR GREATER 99 OR PROJECT_VERSION_PATCH GREATER 99)
    message(FATAL_ERROR "Version.txt ${PROJECT_VERSION}: the Android versionCode needs minor and patch under 100")
  endif()
  math(EXPR BEEBEEP_ANDROID_VERSION_CODE "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")
  set_target_properties(beebeep PROPERTIES
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/android"
    QT_ANDROID_MIN_SDK_VERSION "28"
    QT_ANDROID_TARGET_SDK_VERSION "36"
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_VERSION_CODE "${BEEBEEP_ANDROID_VERSION_CODE}"
  )
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BeebeepAndroidSigning.cmake")
  beebeep_sign_android_package(beebeep)
elseif(APPLE)
  # One bundle identifier for macOS and iOS, the App ID registered with Apple:
  # substituted into Info.plist and handed to Xcode, whose signing matches
  # provisioning profiles on PRODUCT_BUNDLE_IDENTIFIER -- left unset, Qt
  # falls back to "com.yourcompany.beebeep" when Xcode has no organization
  # prefix configured.
  set(BEEBEEP_APPLE_BUNDLE_IDENTIFIER "net.beebeep.beebeep")
  # CFBundleVersion: App Store Connect refuses a second upload with the same
  # one, so a store package sets the build number BeeBEEP shows at start
  # (deploy_ios.sh); every other build keeps the version.
  set(BEEBEEP_APPLE_BUILD_NUMBER "${BEEBEEP_VERSION}" CACHE STRING "CFBundleVersion of the Apple bundle; a store upload sets the build number")
  if(IOS)
    set(BEEBEEP_INFO_PLIST_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/assets/ios/Info.plist")
  else()
    set(BEEBEEP_INFO_PLIST_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/assets/macos/Info.plist")
  endif()
  # The bundle's languages and the permission texts the system shows, in
  # English into Info.plist, translated into each <language>.lproj.
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BeebeepAppleLocalizations.cmake")
  beebeep_apple_localizations(beebeep
    SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/app/AppleUsageDescriptions.h"
    TS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/translations"
    CODES ${BEEBEEP_TRANSLATION_CODES}
    OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/InfoPlist"
  )
  beebeep_check_plist_texts("${BEEBEEP_INFO_PLIST_SOURCE}")
  configure_file(
    "${BEEBEEP_INFO_PLIST_SOURCE}"
    "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
    @ONLY
  )
  set_target_properties(beebeep PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/Info.plist"
    MACOSX_BUNDLE_GUI_IDENTIFIER "${BEEBEEP_APPLE_BUNDLE_IDENTIFIER}"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${BEEBEEP_APPLE_BUNDLE_IDENTIFIER}"
  )
  # macOS: the icon Info.plist's CFBundleIconFile names, into Contents/Resources.
  if(NOT IOS)
    set(BEEBEEP_MACOS_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/generated/macos/beebeep.icns")
    set_source_files_properties("${BEEBEEP_MACOS_ICON}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(beebeep PRIVATE "${BEEBEEP_MACOS_ICON}")
    # macOS 26's Dock looks (light, dark, tinted), compiled from BeeBEEP.icon; the .icns stays for older systems.
    set(BEEBEEP_MACOS_ASSET_CAR "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/generated/macos/Assets.car")
    set_source_files_properties("${BEEBEEP_MACOS_ASSET_CAR}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(beebeep PRIVATE "${BEEBEEP_MACOS_ASSET_CAR}")
  endif()
  # iOS: the asset catalog generate_asset_app_icon.sh writes -- the app icon,
  # and the launch screen's colour and bee that Info.plist's UILaunchScreen
  # names -- compiled by Xcode into the bundle. **Deliberately no storyboard**:
  # UILaunchScreen is iOS's own way to say a colour and an image, so Qt's
  # white default storyboard is not added either.
  if(IOS)
    set(BEEBEEP_IOS_ASSET_CATALOG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/generated/ios/Assets.xcassets")
    target_sources(beebeep PRIVATE "${BEEBEEP_IOS_ASSET_CATALOG}")
    set_source_files_properties("${BEEBEEP_IOS_ASSET_CATALOG}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set(QT_NO_SET_DEFAULT_IOS_LAUNCH_SCREEN ON)
    set_target_properties(beebeep PROPERTIES
      XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon"
      XCODE_ATTRIBUTE_CODE_SIGN_ENTITLEMENTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/ios/beebeep.entitlements"
    )
    # The team a device build is signed with (automatic signing, Qt's
    # default). Empty: Qt takes the first team of the accounts in Xcode's
    # settings; whoever builds sets their own, never ours.
    set(BEEBEEP_IOS_DEVELOPMENT_TEAM "$ENV{BEEBEEP_IOS_DEVELOPMENT_TEAM}" CACHE STRING "Apple development team an iOS build is signed with; empty lets Qt take the first one in Xcode's accounts")
    if(BEEBEEP_IOS_DEVELOPMENT_TEAM)
      set_target_properties(beebeep PROPERTIES XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${BEEBEEP_IOS_DEVELOPMENT_TEAM}")
    endif()
  endif()
endif()

# macOS: a development build signed with a stable certificate instead of the
# linker's ad-hoc signature. **Why**: the keychain names the signature of
# the build that wrote an item in that item's access list, and an ad-hoc
# signature changes with every link, so each rebuild asked again, once per
# item, before it could read its own database password and E2E keys. With
# a certificate (e.g. "Apple Development: <name> (<team>)", see
# `security find-identity -v -p codesigning`) "Always Allow" lasts across
# rebuilds. Empty, the default, keeps the ad-hoc signature; a release is
# signed by the packaging script, never here.
if(APPLE AND NOT IOS)
  set(BEEBEEP_MACOS_SIGN_IDENTITY "$ENV{BEEBEEP_MACOS_SIGN_IDENTITY}" CACHE STRING "Certificate a macOS development build is signed with after linking; empty keeps the ad-hoc signature")
endif()
function(beebeep_macos_dev_sign target path)
  if(APPLE AND NOT IOS AND BEEBEEP_MACOS_SIGN_IDENTITY)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND codesign --force --timestamp=none --sign "${BEEBEEP_MACOS_SIGN_IDENTITY}" "${path}"
      COMMENT "Signing ${target} with ${BEEBEEP_MACOS_SIGN_IDENTITY}"
      VERBATIM
    )
  endif()
endfunction()

qt_finalize_executable(beebeep)
beebeep_qmlcache_warnings(beebeep)
beebeep_macos_dev_sign(beebeep "$<TARGET_BUNDLE_DIR:beebeep>")

# -----------------------------------------------------------------------------
# The headless node executable
# -----------------------------------------------------------------------------
# Links only `core`: no Quick/Qml/Widgets, no QPA platform plugin, no display
# Deliberately built on every desktop platform and never on mobile, where a
# headless background node is not a thing the OS allows in the first place.
if(NOT ANDROID AND NOT IOS)
  qt_add_executable(beebeep-relay
    MANUAL_FINALIZATION
    src/relay/Main.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/Version.h
  )
  add_dependencies(beebeep-relay generate_version_header)
  beebeep_target_warnings(beebeep-relay)
  if(WIN32)
    beebeep_windows_resources(beebeep-relay "BeeBEEP relay")
    beebeep_windows_manifest(beebeep-relay "net.beebeep.relay")
  endif()

  target_include_directories(beebeep-relay PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
  target_compile_definitions(beebeep-relay PRIVATE $<$<CONFIG:Debug>:BEEBEEP_DEBUG>)
  target_link_libraries(beebeep-relay PRIVATE core)

  # The same committed .qm files beebeep embeds: core itself has tr() strings
  # (Core notifications, NetworkManager, ServiceHost), so a node logs and
  # answers the console in the system language too.
  beebeep_add_translations_resource(beebeep-relay)

  # macOS: no bundle, so its Info.plist is linked into the executable --
  # the signature's identifier and the Bluetooth and local network reasons
  # (assets/macos/relay-Info.plist).
  if(APPLE)
    set(BEEBEEP_APPLE_RELAY_IDENTIFIER "net.beebeep.relay")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/macos/relay-Info.plist"
      "${CMAKE_CURRENT_BINARY_DIR}/relay-Info.plist" @ONLY)
    target_link_options(beebeep-relay PRIVATE
      "LINKER:-sectcreate,__TEXT,__info_plist,${CMAKE_CURRENT_BINARY_DIR}/relay-Info.plist")
    set_property(TARGET beebeep-relay APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/relay-Info.plist")
  endif()

  qt_finalize_executable(beebeep-relay)
  beebeep_macos_dev_sign(beebeep-relay "$<TARGET_FILE:beebeep-relay>")
endif()

# -----------------------------------------------------------------------------
# Install layout (the Linux and Windows packages)
# -----------------------------------------------------------------------------
# **The plugins a package may hold come from one policy**, the same for
# every platform (cmake/BeebeepPluginPolicy.cmake, which says why each is
# there): deploy-plugin-policy.json holds the packages this build folder
# produces, for the deploys and for the read-only check of a finished
# package. The image formats are its list; deploy_linux.sh and
# deploy_windows.ps1 read them from deploy-image-format-plugins.txt and
# fail when one is missing from the tree they pack. deploy_macos.sh applies
# the policy to the bundle itself (beebeep_apply_plugin_policy()), as
# macdeployqt selects nothing.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BeebeepPluginPolicy.cmake")
if(APPLE)
  set(BEEBEEP_IMAGE_FORMAT_PLUGINS ${BEEBEEP_PLUGIN_IMAGE_FORMATS_APPLE})
else()
  set(BEEBEEP_IMAGE_FORMAT_PLUGINS ${BEEBEEP_PLUGIN_IMAGE_FORMATS})
endif()
if(ANDROID)
  set(beebeep_policy_packages android)
elseif(IOS)
  set(beebeep_policy_packages ios)
elseif(APPLE)
  set(beebeep_policy_packages macos-client macos-relay)
elseif(WIN32)
  set(beebeep_policy_packages windows-client windows-relay)
else()
  set(beebeep_policy_packages linux-client linux-relay)
endif()
beebeep_write_plugin_policy("${CMAKE_BINARY_DIR}/deploy-plugin-policy.json" ${beebeep_policy_packages})
# iOS: the policy's static plugins and no other, in any build but Debug
# (Xcode's folder has no build type at configure and is the one packages
# come from; a Debug build keeps the QML debugger).
if(IOS AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
  beebeep_import_plugins_by_policy(beebeep ios)
endif()
# Android: the refused plugins left out of the APK by Gradle, in a Release
# build folder only; Qt's android-build folder of the target, where the
# template's build.gradle looks for the script.
if(ANDROID)
  get_target_property(beebeep_android_binary_dir beebeep BINARY_DIR)
  if(QT_USE_TARGET_ANDROID_BUILD_DIR)
    set(beebeep_android_build_dir "${beebeep_android_binary_dir}/android-build-beebeep")
  else()
    set(beebeep_android_build_dir "${beebeep_android_binary_dir}/android-build")
  endif()
  set(beebeep_android_excludes "${beebeep_android_build_dir}/beebeep-plugin-excludes.gradle")
  if(CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo|MinSizeRel)$")
    beebeep_write_android_plugin_excludes("${beebeep_android_excludes}"
      "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}" "${ANDROID_ABI}")
  else()
    file(REMOVE "${beebeep_android_excludes}")
  endif()
endif()
file(WRITE "${CMAKE_BINARY_DIR}/deploy-image-format-plugins.txt" "${BEEBEEP_IMAGE_FORMAT_PLUGINS}\n")

# What `cmake --install` lays down, shared by the three Linux packages
# scripts/deploy_linux.sh builds: the tar.gz is this tree, the deb puts it
# under /usr/lib/beebeep, the AppImage under usr/lib/beebeep of its AppDir.
# **Deliberately one flat, relocatable folder** -- the executables at its
# top, Qt 6.12 beside them (lib/, plugins/, qml/, a qt.conf), every ELF
# finding its libraries through $ORIGIN -- since no distribution ships Qt 6.12
# yet, so every package carries its own. Three components:
#   app      beebeep, Qt and qtkeychain, the plugins and QML modules it
#            loads, themes/ (the editable disk copy)
#   relay    beebeep-relay and what it loads (the AppImage leaves it out)
#   desktop  share/applications/beebeep.desktop and the hicolor icons
#            generated from the logo (the deb installs it under /usr)
# Translations and the emoji font stay embedded (qrc), nothing on disk.
if(BEEBEEP_LINUX_DESKTOP)
  set_target_properties(beebeep beebeep-relay PROPERTIES INSTALL_RPATH "$ORIGIN/lib")
  install(TARGETS beebeep RUNTIME DESTINATION . COMPONENT app)
  install(TARGETS beebeep-relay RUNTIME DESTINATION . COMPONENT relay)
  install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/themes/" DESTINATION themes COMPONENT app)

  # **Only the plugins the policy allows** (cmake/BeebeepPluginPolicy.cmake,
  # linux-client and linux-relay, which says why each is there), turned into
  # the arguments of Qt's deploy: a kit's plugin the policy does not name
  # never reaches a package. Qt's own qtbase translations are not shipped
  # (ConfirmDialog.qml says why).
  set(beebeep_qt_plugins_dir "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
  beebeep_plugin_deploy_arguments(beebeep_client_plugin_arguments linux-client "${beebeep_qt_plugins_dir}")
  beebeep_plugin_deploy_arguments(beebeep_relay_plugin_arguments linux-relay "${beebeep_qt_plugins_dir}")
  set(beebeep_deploy_plugins
    NO_TRANSLATIONS
    ${beebeep_client_plugin_arguments}
  )
  # The executables sit at the tree's top, where qt.conf must be too
  # (Qt's deploy support would otherwise use bin/, from GNUInstallDirs).
  install(CODE "set(QT_DEPLOY_BIN_DIR \".\")" COMPONENT app)
  install(CODE "set(QT_DEPLOY_BIN_DIR \".\")" COMPONENT relay)
  qt_generate_deploy_qml_app_script(
    TARGET beebeep
    OUTPUT_SCRIPT beebeep_deploy_script
    ${beebeep_deploy_plugins}
  )
  install(SCRIPT "${beebeep_deploy_script}" COMPONENT app)
  # **The relay has no window**: a plain QCoreApplication, so none of the
  # platform, theme, input-method, icon or image plugins, nor the Gui,
  # xcb and Wayland libraries they drag in, belong in its tree -- a server
  # package would otherwise depend on a desktop stack it never starts.
  qt_generate_deploy_app_script(
    TARGET beebeep-relay
    OUTPUT_SCRIPT beebeep_relay_deploy_script
    NO_TRANSLATIONS
    ${beebeep_relay_plugin_arguments}
  )
  install(SCRIPT "${beebeep_relay_deploy_script}" COMPONENT relay)

  # qtkeychain arrives as a runtime dependency, still carrying its build
  # tree's RUNPATH (this machine's Qt): pointed at its own folder instead.
  install(CODE "
    set(keychain_file \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/lib/$<TARGET_FILE_NAME:qt6keychain>\")
    if(EXISTS \"\${keychain_file}\")
      file(RPATH_SET FILE \"\${keychain_file}\" NEW_RPATH \"\\\$ORIGIN\")
    endif()
  " COMPONENT app)
  install(CODE "
    set(keychain_file \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/lib/$<TARGET_FILE_NAME:qt6keychain>\")
    if(EXISTS \"\${keychain_file}\")
      file(RPATH_SET FILE \"\${keychain_file}\" NEW_RPATH \"\\\$ORIGIN\")
    endif()
  " COMPONENT relay)

  install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/linux/beebeep.desktop"
    DESTINATION share/applications COMPONENT desktop)
  install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/generated/linux/hicolor"
    DESTINATION share/icons COMPONENT desktop)
  install(FILES "${BEEBEEP_RC_TEMPLATE}" DESTINATION share/doc/beebeep/examples COMPONENT desktop)
endif()

# The Windows layout (scripts/deploy_windows.ps1 packs it, the installer and
# the portable zip alike): one flat folder, the executable at its top and Qt
# beside it as windeployqt lays it out. Two components, as on Linux: app
# (beebeep, qtkeychain, the plugins and QML modules it loads, themes/) and
# relay (beebeep-relay alone, shipped apart). **No compiler runtime here**:
# the installer runs Microsoft's redistributable (serviced by Windows
# Update) and the portable zip copies the DLLs in itself -- an app-local copy
# in the installed folder would be loaded first and undo the former.
# OpenSSL's two DLLs are the script's: CMake knows its import libraries only.
if(WIN32)
  install(TARGETS beebeep RUNTIME DESTINATION . COMPONENT app)
  install(TARGETS beebeep-relay RUNTIME DESTINATION . COMPONENT relay)
  install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/themes/" DESTINATION themes COMPONENT app)
  install(FILES "$<TARGET_FILE:qt6keychain>" DESTINATION . COMPONENT app)
  install(FILES "$<TARGET_FILE:qt6keychain>" DESTINATION . COMPONENT relay)
  install(FILES "${BEEBEEP_RC_TEMPLATE}" DESTINATION . COMPONENT app)

  # **Only the plugins the policy allows** (cmake/BeebeepPluginPolicy.cmake,
  # windows-client and windows-relay, which says why each is there), turned
  # into windeployqt's arguments: a kit's plugin the policy does not name
  # never reaches a package; deploy_windows.ps1 also fails if imageformats
  # holds anything but the policy's list.
  set(beebeep_qt_plugins_dir "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
  beebeep_plugin_deploy_arguments(beebeep_client_plugin_arguments windows-client "${beebeep_qt_plugins_dir}")
  beebeep_plugin_deploy_arguments(beebeep_relay_plugin_arguments windows-relay "${beebeep_qt_plugins_dir}")
  install(CODE "set(QT_DEPLOY_BIN_DIR \".\")" COMPONENT app)
  install(CODE "set(QT_DEPLOY_BIN_DIR \".\")" COMPONENT relay)
  qt_generate_deploy_qml_app_script(
    TARGET beebeep
    OUTPUT_SCRIPT beebeep_windows_deploy_script
    NO_TRANSLATIONS
    NO_COMPILER_RUNTIME
    ${beebeep_client_plugin_arguments}
  )
  install(SCRIPT "${beebeep_windows_deploy_script}" COMPONENT app)
  qt_generate_deploy_app_script(
    TARGET beebeep-relay
    OUTPUT_SCRIPT beebeep_relay_windows_deploy_script
    NO_TRANSLATIONS
    NO_COMPILER_RUNTIME
    ${beebeep_relay_plugin_arguments}
  )
  install(SCRIPT "${beebeep_relay_windows_deploy_script}" COMPONENT relay)
endif()

# -----------------------------------------------------------------------------
# Plugins: the template plugin, built SHARED (for a Debug run and the loader's
# tests) and STATIC for the core tests. Links Qt only.
# -----------------------------------------------------------------------------
# **Shown by a Debug build only**: there it goes beside the executables, where
# PluginLoader looks (applicationDirPath()/plugins), so Tools offers "Sample";
# any other build type puts it in <build>/test-plugins/sample/, which the
# loader never scans, and the core tests still load it from there. A package
# never had it (no install rule, no deploy script copies it). Set here, not in
# the subdirectory, so a project adding this one can read it.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  set(BEEBEEP_SAMPLE_PLUGIN_DIR "${CMAKE_BINARY_DIR}/plugins/sample")
else()
  set(BEEBEEP_SAMPLE_PLUGIN_DIR "${CMAKE_BINARY_DIR}/test-plugins/sample")
endif()
add_subdirectory(src/plugins/sample)

# The call plugin (a voice call, the audio library's): only where the audio
# libraries are built; into <build>/plugins/call/ on a desktop, the audio
# libraries' license texts in its licenses/ subfolder. **On Android and iOS
# linked into the app** (BEEBEEP_STATIC_CALL_PLUGIN, decided with the audio
# library above) as a static Qt plugin (Main.cpp's Q_IMPORT_PLUGIN): a phone
# loads no plugin folder, and the package is signed as a whole, so no .sig;
# PluginLoader::loadStaticPlugins() registers it under the same [Plugins]
# DisabledCategories switch.
set(BEEBEEP_CALL_PLUGIN_DIR "${CMAKE_BINARY_DIR}/plugins/call")
set(BEEBEEP_AUDIO_LICENSE_FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Opus.txt"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Ogg.txt"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/WebRtcAudioProcessing.txt"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/licenses/Abseil.txt"
)
if(BEEBEEP_BUILD_CALL_PLUGIN AND BEEBEEP_AUDIO_LIBS_FOUND)
  add_subdirectory(src/plugins/call)
  # On a desktop the app is built with its plugin: building beebeep alone
  # must never leave beside it a library missing, stale or unsigned.
  if(TARGET beebeep-plugin-call)
    add_dependencies(beebeep beebeep-plugin-call)
  endif()
  if(BEEBEEP_STATIC_CALL_PLUGIN)
    target_link_libraries(beebeep PRIVATE beebeep-plugin-call-static)
    target_compile_definitions(beebeep PRIVATE BEEBEEP_STATIC_CALL_PLUGIN)
  endif()
endif()

# The screen share plugin: everywhere, needing nothing but Qt. Into
# <build>/plugins/screenshare/ on a desktop; **on Android and iOS linked
# into the app** as a static Qt plugin (Main.cpp's Q_IMPORT_PLUGIN), viewer
# only there -- a phone joins a share, it has no screen to offer.
option(BEEBEEP_BUILD_SCREENSHARE_PLUGIN "Build the screen share plugin" ON)
set(BEEBEEP_SCREENSHARE_PLUGIN_DIR "${CMAKE_BINARY_DIR}/plugins/screenshare")
if(BEEBEEP_BUILD_SCREENSHARE_PLUGIN)
  add_subdirectory(src/plugins/screenshare)
  if(TARGET beebeep-plugin-screenshare) # built with the app on a desktop, as the call plugin
    add_dependencies(beebeep beebeep-plugin-screenshare)
  endif()
  if(ANDROID OR IOS)
    target_link_libraries(beebeep PRIVATE beebeep-plugin-screenshare-static)
    target_compile_definitions(beebeep PRIVATE BEEBEEP_STATIC_SCREENSHARE_PLUGIN)
  endif()
endif()

# ----------------------------------------------------------------------
# Documentation Target (Doxygen)
# ----------------------------------------------------------------------
if(BEEBEEP_LINUX_DESKTOP)
  find_package(Doxygen OPTIONAL_COMPONENTS dot)
endif()

# The API reference: `ninja doc` writes it to <build>/api-reference/html,
# and the release tag's workflow publishes it. Its input is src/ -- the
# plugin interface's headers among them, the plugin SDK's reference -- with
# README.md as its main page, and nothing else. **Deliberately not part of
# ALL**: a plain build does not wait for it.
if(DOXYGEN_FOUND)
  set(DOXYGEN_PROJECT_NAME "BeeBEEP")
  set(DOXYGEN_PROJECT_NUMBER "${PROJECT_VERSION}")
  set(DOXYGEN_PROJECT_BRIEF "Peer-to-peer (P2P) secure messenger for mobile and desktop platforms")
  set(DOXYGEN_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/api-reference")
  set(DOXYGEN_WARN_LOGFILE "${PROJECT_BINARY_DIR}/api-reference/doxygen-warnings.log")
  set(DOXYGEN_BUILTIN_STL_SUPPORT YES)
  set(DOXYGEN_EXTRACT_ALL YES)
  set(DOXYGEN_EXTRACT_PRIVATE NO)
  set(DOXYGEN_GENERATE_HTML YES)
  set(DOXYGEN_GENERATE_LATEX NO)

  # Markdown support and navigation configuration
  set(DOXYGEN_MARKDOWN_SUPPORT YES)
  set(DOXYGEN_GENERATE_TREEVIEW YES)
  # Graphs are SVG, not PNG: the PNG include graphs alone were 351 MB of a
  # 500 MB site, and GitHub Pages caps a site at 1 GB; with SVG the
  # site measures 277 MB. The "included by"
  # graphs are off: Core.h and Log.h are included by 71 and 61 files, so
  # theirs are unreadable and the biggest of all. The include graphs stay,
  # with room for Core.h's 139 nodes (the default of 50 dropped a graph
  # with a warning instead of drawing it).
  set(DOXYGEN_DOT_IMAGE_FORMAT svg)
  set(DOXYGEN_INTERACTIVE_SVG YES)
  set(DOXYGEN_INCLUDED_BY_GRAPH NO)
  set(DOXYGEN_DOT_GRAPH_MAX_NODES 300)
  set(DOXYGEN_RECURSIVE YES)
  set(DOXYGEN_FILE_PATTERNS "*.h" "*.cpp" "*.md")
  # Third-party code copied in keeps its own documentation, if any.
  set(DOXYGEN_EXCLUDE_PATTERNS "*/vendor/*")
  # A Windows COM interface declared as a list of pure virtuals: Doxygen's
  # parser reads its __declspec as an initializer and warns, and the
  # declarations hold nothing to document.
  list(APPEND DOXYGEN_EXCLUDE_PATTERNS "*/WindowsQuietReader_win.cpp")

  set(DOXYGEN_USE_MDFILE_AS_MAINPAGE "${PROJECT_SOURCE_DIR}/src/ApiReference.md")

  # Doxygen's C++ parser does not know Qt's own macros; left unexpanded,
  # Q_DECLARE_LOGGING_CATEGORY(name) at file scope (see Log.h) derails its
  # parser badly enough to also lose track of unrelated declarations later
  # in the same file ("Illegal member name found", followed by a spurious
  # "documented symbol ... was not declared or defined"). Expanding just
  # this one macro to what it actually declares is enough to fix it, without
  # turning on blanket macro expansion for every other macro in the codebase.
  # The two build options are defined as the default build ships them, so
  # the reference shows what they add.
  set(DOXYGEN_MACRO_EXPANSION YES)
  set(DOXYGEN_EXPAND_ONLY_PREDEF YES)
  set(DOXYGEN_PREDEFINED
    "Q_DECLARE_LOGGING_CATEGORY(name)=extern const QLoggingCategory &name()\;"
    "BEEBEEP_USE_LEGACY_BRIDGE"
    "BEEBEEP_USE_MINI_APPS"
  )

  doxygen_add_docs(
    doc
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/README.md"
    # The pages README.md links to: out of the input, its links would not resolve.
    "${PROJECT_SOURCE_DIR}/BUILDING.md"
    "${PROJECT_SOURCE_DIR}/SECURITY.md"
    "${PROJECT_SOURCE_DIR}/CONTRIBUTING.md"
    COMMENT "Generating the API reference with Doxygen..."
  )

elseif(BEEBEEP_LINUX_DESKTOP)
  message(STATUS "Doxygen not found. 'doc' target will not be available.")
endif()
