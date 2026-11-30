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
# The template plugin: the same sources built SHARED -- the desktop form,
# loaded from plugins/<id>/ beside the executable -- and STATIC -- the mobile
# form, Q_IMPORT_PLUGIN-ed into the core tests to prove it. Links Qt Core
# only: what a plugin includes from src/core is the header-only SDK, never
# the core library itself.

set(BEEBEEP_SAMPLE_PLUGIN_SOURCES
  SamplePlugin.h
  SamplePlugin.cpp
  SamplePluginSession.h
  SamplePluginSession.cpp
  manifest.json
)

function(beebeep_configure_sample_plugin target)
  beebeep_target_warnings(${target})
  target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/src/core)
  # The session screen travels inside the library as a Qt resource: a shared
  # plugin registers it when loaded, so BeeBEEP's generic session screen finds
  # qrc:/plugins/sample/SampleSessionScreen.qml.
  qt_add_resources(${target} "${target}_screen"
    PREFIX "/plugins/sample"
    FILES SampleSessionScreen.qml
  )
  target_link_libraries(${target} PRIVATE Qt6::Core Qt6::Network) # Network: PluginSessionInterface reaches QHostAddress through the control payload's Reason enum and the live-channel endpoints
  # Hidden by default: the test executable links the static copy and dlopens
  # the shared one, and neither must resolve a symbol through the other.
  set_target_properties(${target} PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
  )
endfunction()

# The desktop form: BEEBEEP_SAMPLE_PLUGIN_DIR, set by the root CMakeLists.txt
# -- <build>/plugins/sample/ in a Debug build, where a beebeep run from the
# build directory finds it beside its executable, <build>/test-plugins/sample/
# otherwise, never scanned -- with manifest.json and the translation copied
# beside the library. Desktop only: a mobile app loads no library, and
# a loadable module against a static Qt is not even a build. The "$<0:>"
# keeps a multi-config generator (Visual Studio, Xcode) from adding its
# <Config>/ to the folder the manifest and the tests name.
if(NOT ANDROID AND NOT IOS)
qt_add_plugin(beebeep-plugin-sample SHARED CLASS_NAME SamplePlugin ${BEEBEEP_SAMPLE_PLUGIN_SOURCES})
beebeep_configure_sample_plugin(beebeep-plugin-sample)
set_target_properties(beebeep-plugin-sample PROPERTIES
  OUTPUT_NAME beebeep-plugin-sample
  LIBRARY_OUTPUT_DIRECTORY "${BEEBEEP_SAMPLE_PLUGIN_DIR}/$<0:>"
  RUNTIME_OUTPUT_DIRECTORY "${BEEBEEP_SAMPLE_PLUGIN_DIR}/$<0:>"
)

# The plugin's own strings: lrelease into the source tree, committed like
# beebeep's own .qm, copied beside the library.
set(BEEBEEP_SAMPLE_PLUGIN_TS "${CMAKE_CURRENT_SOURCE_DIR}/translations/sample_it.ts")
set(BEEBEEP_SAMPLE_PLUGIN_QM "${CMAKE_CURRENT_SOURCE_DIR}/translations/sample_it.qm")
if(TARGET Qt6::lrelease)
  add_custom_command(
    OUTPUT "${BEEBEEP_SAMPLE_PLUGIN_QM}"
    COMMAND Qt6::lrelease -silent "${BEEBEEP_SAMPLE_PLUGIN_TS}" -qm "${BEEBEEP_SAMPLE_PLUGIN_QM}"
    DEPENDS "${BEEBEEP_SAMPLE_PLUGIN_TS}"
    COMMENT "Generating ${BEEBEEP_SAMPLE_PLUGIN_QM}"
    VERBATIM
  )
  add_custom_target(beebeep_plugin_sample_qm DEPENDS "${BEEBEEP_SAMPLE_PLUGIN_QM}")
  add_dependencies(beebeep-plugin-sample beebeep_plugin_sample_qm)
endif()
add_custom_command(TARGET beebeep-plugin-sample POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json" "${BEEBEEP_SAMPLE_PLUGIN_DIR}/manifest.json"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${BEEBEEP_SAMPLE_PLUGIN_QM}" "${BEEBEEP_SAMPLE_PLUGIN_DIR}/sample_it.qm"
  COMMENT "Copying the sample plugin's manifest and translation beside the library"
  VERBATIM
)

# Signed after every build when the signing key is on this machine, so that
# a beebeep run from the build directory loads it (cmake/BeebeepPluginSigning.cmake).
beebeep_sign_plugin_after_build(beebeep-plugin-sample "the sample plugin")
beebeep_sign_plugin_file_after_build(beebeep-plugin-sample "${BEEBEEP_SAMPLE_PLUGIN_DIR}/sample_it.qm" "the sample plugin's Italian translation")
endif() # NOT ANDROID AND NOT IOS

# The mobile form: the same sources as a static Qt plugin, imported by the
# executable that ships it (Q_IMPORT_PLUGIN(SamplePlugin)).
qt_add_plugin(beebeep-plugin-sample-static STATIC CLASS_NAME SamplePlugin ${BEEBEEP_SAMPLE_PLUGIN_SOURCES})
beebeep_configure_sample_plugin(beebeep-plugin-sample-static)
