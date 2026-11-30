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
#
# The screen share plugin: one mode, the inviter's screen shown to the
# other participant on a direct link. Built SHARED into
# <build>/plugins/screenshare/ -- where a beebeep run from the build
# directory loads it (signed after the build when the signing key is on
# this machine, as the sample is) -- and STATIC for its tests and for the
# phones. **On Android and iOS only the STATIC form**, linked into the app
# (code/CMakeLists.txt) and registered by PluginLoader::loadStaticPlugins(),
# and **viewer only** there (BEEBEEP_SCREENSHARE_VIEWER_ONLY: the mode is
# joined when invited, never offered -- a phone has no screen to share).
# Links Qt (Core, Gui, Network; Multimedia for the capture, on a desktop)
# and zlib only, never the core library: what it includes from src/core is
# the plugin SDK's headers, and it builds src/core's BoundedInflate (Qt and
# zlib alone) into itself -- a peer's frames are inflated within a bound. **In every Linux client package and every Windows
# package**, beside the call plugin (the install rules below); the macOS
# package takes it in its own recipe.

set(BEEBEEP_SCREENSHARE_PLUGIN_SOURCES
  ScreenSharePlugin.h
  ScreenSharePlugin.cpp
  ScreenShareSession.h
  ScreenShareSession.cpp
  ScreenShareViewer.h
  ScreenShareConfig.h
  ScreenShareConfig.cpp
  ScreenShareFraming.h
  ScreenShareFraming.cpp
  ScreenShareCodec.h
  ScreenShareQuality.h
  ScreenShareControlPayload.h
  ScreenShareControlPayload.cpp
  ScreenShareOperation.h
  ScreenShareOperation.cpp
  ScreenShareFramePayload.h
  ScreenShareFramePayload.cpp
  ScreenShareFrameParts.h
  ScreenShareFrameParts.cpp
  ScreenShareImageCodec.h
  ScreenShareImageCodec.cpp
  ScreenShareCachedTile.h
  ScreenShareCanvas.h
  ScreenShareCanvas.cpp
  ScreenShareDecodeWorker.h
  ScreenShareDecodeWorker.cpp
  ScreenShareViewController.h
  ScreenShareViewController.cpp
  ScreenShareSourceInterface.h
  ScreenShareCaptureFrames.h
  ScreenShareCaptureFrames.cpp
  ScreenShareCaptureHandle.h
  ScreenShareQtCaptureSource.h
  ScreenShareQtCaptureSource.cpp
  ScreenShareGuiMessage.h
  ScreenShareGuiMessage.cpp
  ScreenShareGuiPart.h
  ScreenShareGuiPart.cpp
  ScreenShareSyntheticSource.h
  ScreenShareSyntheticSource.cpp
  ScreenShareDamage.h
  ScreenShareDamage.cpp
  ScreenShareViewerTiles.h
  ScreenShareEncodedFrame.h
  ScreenShareScrollDetector.h
  ScreenShareScrollDetector.cpp
  ScreenShareVideoDetector.h
  ScreenShareVideoDetector.cpp
  ScreenShareTileChoice.h
  ScreenShareTileClassifier.h
  ScreenShareTileClassifier.cpp
  ScreenShareEncoder.h
  ScreenShareEncoder.cpp
  ScreenShareEncodeWorker.h
  ScreenShareEncodeWorker.cpp
  ${PROJECT_SOURCE_DIR}/src/core/BoundedInflate.h
  ${PROJECT_SOURCE_DIR}/src/core/BoundedInflate.cpp
  manifest.json
)
# The real capture (Qt Multimedia's QScreenCapture, on the GUI thread): the
# desktops only, the sharing half; a phone's viewer-only build has none.
if(NOT ANDROID AND NOT IOS)
  list(APPEND BEEBEEP_SCREENSHARE_PLUGIN_SOURCES
    ScreenShareQtCapture.h
    ScreenShareQtCapture.cpp
  )
endif()

# **No translation file of its own**: a plugin of BeeBEEP's own has its
# strings in beebeep_*.ts (scripts/update_translations.sh), found through
# the translator BeeBEEP installs on the application.

function(beebeep_configure_screenshare_plugin target)
  beebeep_target_warnings(${target})
  target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/src/core)
  # Gui: the viewer decodes and draws into a QImage. Network: PluginSessionInterface reaches QHostAddress through the
  # control payload's Reason enum and the live-channel endpoints.
  # Multimedia: the viewer hands its picture to the window's VideoOutput everywhere, and the capture is
  # QScreenCapture on a desktop.
  target_link_libraries(${target} PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Multimedia ZLIB::ZLIB)
  if(NOT ANDROID AND NOT IOS)
    target_compile_definitions(${target} PRIVATE BEEBEEP_SCREENSHARE_QT_CAPTURE)
  endif()
  # CoreGraphics: CGPreflightScreenCaptureAccess(), whether a failed capture is the Screen Recording permission.
  if(APPLE AND NOT IOS)
    target_link_libraries(${target} PRIVATE "-framework CoreGraphics")
  endif()
  # The viewer's screen travels inside the library as a Qt resource, as the sample's does.
  qt_add_resources(${target} "${target}_screen"
    PREFIX "/plugins/screenshare"
    FILES ScreenShareSessionScreen.qml
  )
  set_target_properties(${target} PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
  )
endfunction()

if(NOT ANDROID AND NOT IOS)
  qt_add_plugin(beebeep-plugin-screenshare SHARED CLASS_NAME ScreenSharePlugin ${BEEBEEP_SCREENSHARE_PLUGIN_SOURCES})
  beebeep_configure_screenshare_plugin(beebeep-plugin-screenshare)
  set_target_properties(beebeep-plugin-screenshare PROPERTIES
    OUTPUT_NAME beebeep-plugin-screenshare
    LIBRARY_OUTPUT_DIRECTORY "${BEEBEEP_SCREENSHARE_PLUGIN_DIR}/$<0:>"
    RUNTIME_OUTPUT_DIRECTORY "${BEEBEEP_SCREENSHARE_PLUGIN_DIR}/$<0:>"
  )
  add_custom_command(TARGET beebeep-plugin-screenshare POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json" "${BEEBEEP_SCREENSHARE_PLUGIN_DIR}/manifest.json"
    COMMENT "Copying the screen share plugin's manifest beside the library"
    VERBATIM
  )
  beebeep_sign_plugin_after_build(beebeep-plugin-screenshare "the screen share plugin")

  # **In every Linux package, in the client's component**: plugins/screenshare/
  # beside the executable, as the loader looks for it, with its manifest;
  # Qt's libraries two folders up, as for Qt's own plugins.
  # The signature is not installed: deploy_linux.sh makes it over the
  # stripped bytes.
  if(BEEBEEP_LINUX_DESKTOP)
    set_target_properties(beebeep-plugin-screenshare PROPERTIES INSTALL_RPATH "$ORIGIN/../../lib")
    install(TARGETS beebeep-plugin-screenshare LIBRARY DESTINATION plugins/screenshare COMPONENT app)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json" DESTINATION plugins/screenshare COMPONENT app)
  endif()

  # **In every Windows package, in the client's component**:
  # plugins/screenshare/ beside beebeep.exe, as the loader looks for it, with
  # its manifest; Qt's DLLs, Qt Multimedia's among them, are
  # beebeep.exe's own. The signature is not installed: deploy_windows.ps1
  # makes it over the bytes the package carries.
  if(WIN32)
    install(TARGETS beebeep-plugin-screenshare LIBRARY DESTINATION plugins/screenshare COMPONENT app)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json" DESTINATION plugins/screenshare COMPONENT app)
  endif()
endif()

# The static form: what the screen share tests link, and what the phones' app imports.
qt_add_plugin(beebeep-plugin-screenshare-static STATIC CLASS_NAME ScreenSharePlugin ${BEEBEEP_SCREENSHARE_PLUGIN_SOURCES})
beebeep_configure_screenshare_plugin(beebeep-plugin-screenshare-static)
if(ANDROID OR IOS)
  target_compile_definitions(beebeep-plugin-screenshare-static PRIVATE BEEBEEP_SCREENSHARE_VIEWER_ONLY)
endif()
