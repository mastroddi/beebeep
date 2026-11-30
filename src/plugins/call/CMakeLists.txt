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
# The call plugin: a voice call between two BeeBEEP, 1:1, on the session's
# live channel. Built SHARED into <build>/plugins/call/ (the audio
# libraries' license texts in its licenses/) -- where a beebeep run from
# the build directory loads it (unsigned: [Plugins] AllowUnsigned
# in the rc file, until it is signed) -- and STATIC for the call tests.
# **On Android and iOS only the STATIC form**, linked into the app
# (code/CMakeLists.txt) and registered by PluginLoader::loadStaticPlugins():
# no plugin folder and no signature inside a package signed as a whole.
# Links Qt, BeeBEEP's audio library (static, inside the plugin's own
# library) and never the core library: what it includes from src/core is
# the plugin SDK's headers.

set(BEEBEEP_CALL_PLUGIN_SOURCES
  CallPlugin.h
  CallPlugin.cpp
  CallSession.h
  CallSession.cpp
  CallMediaEngine.h
  CallMediaEngine.cpp
  CallFrameRing.h
  CallFrameRing.cpp
  CallInboundFrame.h
  CallConfig.h
  CallConfig.cpp
  SmartCallQuality.h
  SmartCallQuality.cpp
  SmartCallBitrate.h
  SmartCallBitrate.cpp
  SmartCallPacketTime.h
  SmartCallPacketTime.cpp
  SmartCallTalkMode.h
  SmartCallTalkMode.cpp
  CallControlPayload.h
  CallControlPayload.cpp
  CallVoicePayload.h
  CallVoicePayload.cpp
  WebRtcAudioProcessor.h
  WebRtcAudioProcessor.cpp
  manifest.json
)

function(beebeep_configure_call_plugin target)
  beebeep_target_warnings(${target})
  target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/src/core)
  target_link_libraries(${target} PRIVATE beebeep-audio BeebeepAudio::WebRtcApm Qt6::Core Qt6::Network Qt6::Multimedia)
  target_compile_definitions(${target} PRIVATE "BEEBEEP_WEBRTC_APM_VERSION=\"${BEEBEEP_WEBRTC_APM_VERSION}\"")
  # The call's screen travels inside the library as a Qt resource, as the screen share's viewer does.
  qt_add_resources(${target} "${target}_screen"
    PREFIX "/plugins/call"
    FILES CallSessionScreen.qml
  )
  set_target_properties(${target} PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
  )
endfunction()

if(NOT ANDROID AND NOT IOS)
  qt_add_plugin(beebeep-plugin-call SHARED CLASS_NAME CallPlugin ${BEEBEEP_CALL_PLUGIN_SOURCES})
  beebeep_configure_call_plugin(beebeep-plugin-call)
  # **The audio library's symbols stay inside the plugin** (ELF), as the
  # audio archives' do (cmake/BeebeepAudioLibs.cmake): hidden visibility
  # leaves the standard library's templates exported, the archive excluded
  # takes them too. What the plugin exports is Qt's two plugin entry points
  # and what its own sources instantiate.
  if(UNIX AND NOT APPLE)
    target_link_options(beebeep-plugin-call PRIVATE "LINKER:--exclude-libs,$<TARGET_FILE_NAME:beebeep-audio>"
                                                    "LINKER:--exclude-libs,$<TARGET_FILE_NAME:beebeep-audio-device>")
  endif()
  # **Mach-O (macOS): the plugin exports Qt's two entry points and nothing
  # else** -- the only names the loader looks up, as on Windows. Mach-O has
  # no --exclude-libs, and the audio archives come in by path, not by -l,
  # so -hidden-l cannot name them: without this list the library offered
  # about 2350 symbols, webrtc's, abseil's and Opus' among them.
  if(APPLE)
    target_link_options(beebeep-plugin-call PRIVATE
      "LINKER:-exported_symbol,_qt_plugin_instance"
      "LINKER:-exported_symbol,_qt_plugin_query_metadata_v2")
  endif()
  set_target_properties(beebeep-plugin-call PROPERTIES
    OUTPUT_NAME beebeep-plugin-call
    LIBRARY_OUTPUT_DIRECTORY "${BEEBEEP_CALL_PLUGIN_DIR}/$<0:>"
    RUNTIME_OUTPUT_DIRECTORY "${BEEBEEP_CALL_PLUGIN_DIR}/$<0:>"
  )
  # **The audio libraries' license texts travel with the plugin**, in its
  # licenses/ subfolder (the loader never looks inside a plugin folder's
  # subfolders): the plugin's library carries all four inside it, and can
  # be handed on apart from BeeBEEP.
  add_custom_command(TARGET beebeep-plugin-call POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json" "${BEEBEEP_CALL_PLUGIN_DIR}/manifest.json"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${BEEBEEP_CALL_PLUGIN_DIR}/licenses"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${BEEBEEP_AUDIO_LICENSE_FILES} "${BEEBEEP_CALL_PLUGIN_DIR}/licenses/"
    COMMENT "Copying the call plugin's manifest and license texts beside the library"
    VERBATIM
  )
  # Signed after every build when the signing key is on this machine, on
  # every desktop (cmake/BeebeepPluginSigning.cmake), so that a beebeep run
  # from the build directory loads it. A package's copy is signed again by
  # its deploy script -- deploy_linux.sh after the install strips the
  # library, deploy_windows.ps1 after Authenticode -- as both change its bytes.
  beebeep_sign_plugin_after_build(beebeep-plugin-call "the call plugin")

  # **In every Linux and Windows package, in the client's component**:
  # plugins/call/ beside the executable, as the loader looks for it, with
  # its manifest and license texts; on Linux Qt's libraries two folders up,
  # as for Qt's own plugins, on Windows beside beebeep.exe, where the loader
  # finds them. The signature is not installed: deploy_linux.sh and
  # deploy_windows.ps1 make it over the bytes the package carries.
  if(BEEBEEP_LINUX_DESKTOP OR WIN32)
    if(BEEBEEP_LINUX_DESKTOP)
      set_target_properties(beebeep-plugin-call PROPERTIES INSTALL_RPATH "$ORIGIN/../../lib")
    endif()
    install(TARGETS beebeep-plugin-call LIBRARY DESTINATION plugins/call COMPONENT app)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json" DESTINATION plugins/call COMPONENT app)
    install(FILES ${BEEBEEP_AUDIO_LICENSE_FILES} DESTINATION plugins/call/licenses COMPONENT app)
  endif()
endif()

# The static form: what the call tests link, and what the phones' app imports.
qt_add_plugin(beebeep-plugin-call-static STATIC CLASS_NAME CallPlugin ${BEEBEEP_CALL_PLUGIN_SOURCES})
beebeep_configure_call_plugin(beebeep-plugin-call-static)
