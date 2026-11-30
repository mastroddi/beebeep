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

# The Qt plugins every package a person installs may hold: one policy for
# every platform, because an image reader parses files other people send
# and no package may carry a parser the others refuse.
#
# **Allowed by name**: per package and plugin type, the plugin files that
# may ship; any other file of an allowed type is refused, and a type a
# package does not list is refused whole. A Debug build is never a package:
# the policy is the Release packaging's.
#
# One key per package: linux-client, linux-relay, windows-client,
# windows-relay, macos-client, macos-relay, ios and android. A name is the
# plugin file's base name as Qt's own tree spells it, without "lib" and
# without the extension (libqjpeg.so, qjpeg.dll and libqjpeg.dylib are all
# qjpeg; Android's libplugins_imageformats_qjpeg_arm64-v8a.so too).
#
# beebeep_write_plugin_policy( <json file> <key>... ) writes the policy of
# the named packages as JSON, for the deploys and for the read-only check of
# a finished package. In script mode it writes every key:
#   cmake -DBEEBEEP_PLUGIN_POLICY_JSON=<file> -P BeebeepPluginPolicy.cmake

if(CMAKE_SCRIPT_MODE_FILE)
  cmake_minimum_required(VERSION 3.22)
endif()

# **The image formats are named, not whatever the build machine's Qt
# holds**. PNG, BMP and the X formats are built into Qt Gui; JPEG and PNG
# are avatars and photos, GIF the animated pictures people send, SVG the
# UI's own icons, WebP the pictures phones send and the photos reduced to
# cross Bluetooth, TIFF a scanner's or a camera's pictures, which a
# reduction must read. qwebp and qtiff come from Qt's qtimageformats module,
# which a minimal Qt install lacks. **On Apple systems HEIC too** (qmacheif,
# the system's own codec: the iPhone camera's format; no other system has a
# reader Qt can use). No ICO, TGA, WBMP, ICNS or JPEG 2000 reader, and no
# vector image plugin (Lottie): nothing loads them, and each is one more
# parser of a stranger's file.
set(BEEBEEP_PLUGIN_IMAGE_FORMATS qjpeg qgif qsvg qwebp qtiff)
set(BEEBEEP_PLUGIN_IMAGE_FORMATS_APPLE ${BEEBEEP_PLUGIN_IMAGE_FORMATS} qmacheif)

# **Never, on any platform**: the QML debugger and profiler (a listening
# socket into the app), the virtual keyboard (the system's own keyboard is
# the one BeeBEEP uses), the vector image readers, and the input and EGL
# plugins of embedded devices.
set(BEEBEEP_PLUGIN_TYPES_NEVER qmltooling virtualkeyboard vectorimageformats generic egldeviceintegrations)

# BeeBEEP's own plugins, outside the Qt policy: a library with its
# signature, which the plugin host checks before loading it.
set(BEEBEEP_PLUGINS_OWN call screenshare)

set(BEEBEEP_PLUGIN_POLICY_KEYS
  linux-client linux-relay windows-client windows-relay macos-client macos-relay ios android)

# _beebeep_plugin_allow( <key> <type> [names...] ): <type> allowed in <key>'s
# package with exactly these names; with none, the type is allowed empty.
macro(_beebeep_plugin_allow key type)
  list(APPEND _beebeep_plugin_types_${key} ${type})
  set(_beebeep_plugin_names_${key}_${type} ${ARGN})
endmacro()

# The Linux client: X11 and Wayland, and minimal, the platform --no-gui
# forces (a console-driven bot on a server). compose and ibus are how a
# person types accents and CJK. The relay has no window: no platform, no
# image, no icon, nothing of a desktop.
_beebeep_plugin_allow(linux-client imageformats ${BEEBEEP_PLUGIN_IMAGE_FORMATS})
_beebeep_plugin_allow(linux-client sqldrivers qsqlite)
_beebeep_plugin_allow(linux-client platforms qxcb qwayland qminimal)
_beebeep_plugin_allow(linux-client tls qopensslbackend qcertonlybackend)
_beebeep_plugin_allow(linux-client networkinformation qnetworkmanager qconnman qglib)
_beebeep_plugin_allow(linux-client multimedia ffmpegmediaplugin)
_beebeep_plugin_allow(linux-client iconengines qsvgicon)
_beebeep_plugin_allow(linux-client platforminputcontexts composeplatforminputcontextplugin ibusplatforminputcontextplugin)
_beebeep_plugin_allow(linux-client platformthemes qgtk3 qxdgdesktopportal)
_beebeep_plugin_allow(linux-client xcbglintegrations qxcb-egl-integration qxcb-glx-integration)
_beebeep_plugin_allow(linux-client wayland-decoration-client adwaita bradient)
_beebeep_plugin_allow(linux-client wayland-graphics-integration-client
  dmabuf-server drm-egl-server qt-plugin-wayland-egl shm-emulation-server vulkan-server)
_beebeep_plugin_allow(linux-client wayland-shell-integration
  fullscreen-shell-v1 ivi-shell qt-shell wl-shell-plugin xdg-shell)
_beebeep_plugin_allow(linux-client styles)

_beebeep_plugin_allow(linux-relay sqldrivers qsqlite)
_beebeep_plugin_allow(linux-relay tls qopensslbackend qcertonlybackend)
_beebeep_plugin_allow(linux-relay networkinformation qnetworkmanager qconnman qglib)

# Windows: ffmpeg the only media backend (windowsmediaplugin would be a
# second set of decoders for files that arrive from others); the modern
# style for the Widgets parts BeeBEEP shows (the tray's menu, a native
# dialog's fallback).
_beebeep_plugin_allow(windows-client imageformats ${BEEBEEP_PLUGIN_IMAGE_FORMATS})
_beebeep_plugin_allow(windows-client sqldrivers qsqlite)
_beebeep_plugin_allow(windows-client platforms qwindows qminimal)
_beebeep_plugin_allow(windows-client tls qschannelbackend qcertonlybackend)
_beebeep_plugin_allow(windows-client networkinformation qnetworklistmanager)
_beebeep_plugin_allow(windows-client multimedia ffmpegmediaplugin)
_beebeep_plugin_allow(windows-client webview qtwebview_webview2)
_beebeep_plugin_allow(windows-client iconengines qsvgicon)
_beebeep_plugin_allow(windows-client styles qmodernwindowsstyle)

_beebeep_plugin_allow(windows-relay sqldrivers qsqlite)
_beebeep_plugin_allow(windows-relay tls qschannelbackend qcertonlybackend)
_beebeep_plugin_allow(windows-relay networkinformation qnetworklistmanager)

# macOS: the TLS backend the running app and relay report active, plus
# cert-only; OpenSSL's backend never loads there. **Both media backends
# until** ffmpeg alone is proved with a voice note, a received video and a
# screen share.
_beebeep_plugin_allow(macos-client imageformats ${BEEBEEP_PLUGIN_IMAGE_FORMATS_APPLE})
_beebeep_plugin_allow(macos-client sqldrivers qsqlite)
_beebeep_plugin_allow(macos-client platforms qcocoa qminimal)
_beebeep_plugin_allow(macos-client tls qsecuretransportbackend qcertonlybackend)
_beebeep_plugin_allow(macos-client networkinformation qapplenetworkinformation)
_beebeep_plugin_allow(macos-client multimedia darwinmediaplugin ffmpegmediaplugin)
_beebeep_plugin_allow(macos-client webview qtwebview_darwin)
_beebeep_plugin_allow(macos-client iconengines qsvgicon)
_beebeep_plugin_allow(macos-client styles qmacstyle)

_beebeep_plugin_allow(macos-relay sqldrivers qsqlite)
_beebeep_plugin_allow(macos-relay tls qsecuretransportbackend qcertonlybackend)
_beebeep_plugin_allow(macos-relay networkinformation qapplenetworkinformation)

# iOS links its plugins statically; the permission plugins are how the app
# asks for Bluetooth and the microphone.
_beebeep_plugin_allow(ios imageformats ${BEEBEEP_PLUGIN_IMAGE_FORMATS_APPLE})
_beebeep_plugin_allow(ios sqldrivers qsqlite)
_beebeep_plugin_allow(ios platforms qios)
_beebeep_plugin_allow(ios tls qsecuretransportbackend qcertonlybackend)
_beebeep_plugin_allow(ios networkinformation qapplenetworkinformation)
_beebeep_plugin_allow(ios multimedia darwinmediaplugin)
_beebeep_plugin_allow(ios webview qtwebview_darwin)
_beebeep_plugin_allow(ios iconengines qsvgicon)
_beebeep_plugin_allow(ios permissions qdarwinbluetoothpermission qdarwinmicrophonepermission)

# Android: no minimal or offscreen platform (--no-gui means nothing on a
# phone) and no input method of Qt's. Both media plugins and the web view's
# are preloaded at start: refusing one would stop the app from starting.
_beebeep_plugin_allow(android imageformats ${BEEBEEP_PLUGIN_IMAGE_FORMATS})
_beebeep_plugin_allow(android sqldrivers qsqlite)
_beebeep_plugin_allow(android platforms qtforandroid)
_beebeep_plugin_allow(android tls qopensslbackend qcertonlybackend)
_beebeep_plugin_allow(android networkinformation qandroidnetworkinformation)
_beebeep_plugin_allow(android multimedia ffmpegmediaplugin androidmediaplugin)
_beebeep_plugin_allow(android webview qtwebview_android)
_beebeep_plugin_allow(android iconengines qsvgicon)

# _beebeep_json_array( <out var> [items...] ): a JSON array of strings.
function(_beebeep_json_array out_var)
  set(json "[]")
  set(index 0)
  foreach(item IN LISTS ARGN)
    string(JSON json SET "${json}" ${index} "\"${item}\"")
    math(EXPR index "${index} + 1")
  endforeach()
  set(${out_var} "${json}" PARENT_SCOPE)
endfunction()

function(beebeep_write_plugin_policy json_file)
  set(keys ${ARGN})
  foreach(key IN LISTS keys)
    if(NOT key IN_LIST BEEBEEP_PLUGIN_POLICY_KEYS)
      message(FATAL_ERROR "beebeep_write_plugin_policy: no package key '${key}'")
    endif()
  endforeach()
  set(json "{}")
  string(JSON json SET "${json}" "format" 1)
  _beebeep_json_array(array ${BEEBEEP_PLUGIN_TYPES_NEVER})
  string(JSON json SET "${json}" "never_types" "${array}")
  _beebeep_json_array(array ${BEEBEEP_PLUGINS_OWN})
  string(JSON json SET "${json}" "beebeep_plugins" "${array}")
  string(JSON json SET "${json}" "packages" "{}")
  foreach(key IN LISTS keys)
    set(allowed "{}")
    foreach(type IN LISTS _beebeep_plugin_types_${key})
      _beebeep_json_array(array ${_beebeep_plugin_names_${key}_${type}})
      string(JSON allowed SET "${allowed}" "${type}" "${array}")
    endforeach()
    string(JSON json SET "${json}" "packages" "${key}" "{}")
    string(JSON json SET "${json}" "packages" "${key}" "allowed" "${allowed}")
  endforeach()
  file(WRITE "${json_file}" "${json}\n")
endfunction()

# beebeep_write_android_plugin_excludes( <gradle file> <Qt's plugins folder> <abi> ):
# a Gradle script dropping from the APK every plugin file of the Qt kit the
# android policy refuses. **Deliberately at packaging, by Gradle**:
# androiddeployqt takes every plugin whose Qt module the app links and has
# no way to leave one out, so the files reach android-build's libs and
# Gradle's packaging leaves them out of the APK. The template's build.gradle
# applies the script when it exists; it exists in a Release build folder
# only (a Debug build keeps the QML debugger for Qt Creator on a device).
function(beebeep_write_android_plugin_excludes gradle_file plugins_dir abi)
  file(GLOB plugin_files RELATIVE "${plugins_dir}" "${plugins_dir}/*/libplugins_*_${abi}.so")
  list(SORT plugin_files)
  set(excludes "")
  foreach(relative IN LISTS plugin_files)
    get_filename_component(type "${relative}" DIRECTORY)
    get_filename_component(file_name "${relative}" NAME)
    string(REGEX REPLACE "^libplugins_${type}_(.+)_${abi}\\.so$" "\\1" name "${file_name}")
    if(NOT type IN_LIST _beebeep_plugin_types_android OR NOT name IN_LIST _beebeep_plugin_names_android_${type})
      string(APPEND excludes "            '**/${file_name}',\n")
    endif()
  endforeach()
  file(WRITE "${gradle_file}"
    "// Generated by BeebeepPluginPolicy.cmake at configure: the Qt plugins the\n"
    "// android policy refuses, left out of the APK. Not to be edited.\n"
    "android {\n"
    "    packaging {\n"
    "        jniLibs {\n"
    "            excludes += [\n"
    "${excludes}"
    "            ]\n"
    "        }\n"
    "    }\n"
    "}\n")
endfunction()

# beebeep_plugin_deploy_arguments( <out var> <key> <Qt's plugins folder> ):
# the plugin arguments of Qt's deploy (qt_generate_deploy_app_script() and
# qt_generate_deploy_qml_app_script()) that lay down exactly what <key>
# allows from this kit. Neither of Qt's deploys has an allow-list. On Linux
# it takes every file of a selected type but the EXCLUDE_PLUGINS names, and
# adds every file whose name ends with an INCLUDE_PLUGINS name, of any type.
# On Windows windeployqt takes every plugin of a type the app's Qt modules
# use or INCLUDE_PLUGIN_TYPES adds, but the excluded names, matching a name
# whole; it drops an excluded type whole, the names included from it too,
# and lays down qwindows unless that name is excluded. So the allowed types
# are included and their refused files excluded by name; every other type
# of the kit is excluded, a type this policy never named too; and the
# platforms, a type neither deploy selects whole, are included by name and
# the refused ones excluded by name (on Linux the type is excluded too).
# **Deliberately a configure error in a Release build** (a warning in any
# other: no package comes from it, and a minimal kit still builds) when an
# allowed name is missing from the kit (a package would ship without it),
# and, on Linux, when Qt's name match reaches further than the name: an
# excluded name that ends an allowed file's, or an included one that ends
# another file's (qt-wayland-compositor-vulkan-server ends with
# vulkan-server). **In a multi-config build folder** (Visual Studio, Ninja
# Multi-Config), which has no build type at configure: a warning at
# configure, and an error when a Release configuration is installed,
# before Qt's deploy runs.
function(beebeep_plugin_deploy_arguments out_var key plugins_dir)
  if(NOT key IN_LIST BEEBEEP_PLUGIN_POLICY_KEYS)
    message(FATAL_ERROR "beebeep_plugin_deploy_arguments: no package key '${key}'")
  endif()
  set(release_types "^(Release|RelWithDebInfo|MinSizeRel)$")
  get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
  if(NOT multi_config AND CMAKE_BUILD_TYPE MATCHES "${release_types}")
    set(severity FATAL_ERROR)
  else()
    set(severity WARNING)
  endif()
  set(problems "")
  file(GLOB kit_types LIST_DIRECTORIES TRUE RELATIVE "${plugins_dir}" "${plugins_dir}/*")
  list(SORT kit_types)
  set(include_types "")
  set(exclude_types "")
  set(include_names "")
  set(exclude_names "")
  set(allowed_files "")
  set(all_names "")
  foreach(type IN LISTS kit_types)
    if(NOT IS_DIRECTORY "${plugins_dir}/${type}")
      continue()
    endif()
    set(names "")
    if(WIN32)
      # A Windows kit holds qjpeg.dll and its Debug build qjpegd.dll: the name is the Release file's.
      file(GLOB files RELATIVE "${plugins_dir}/${type}" "${plugins_dir}/${type}/*.dll")
      set(file_names "")
      foreach(file_name IN LISTS files)
        string(REGEX REPLACE "\\.dll$" "" name "${file_name}")
        list(APPEND file_names "${name}")
      endforeach()
      foreach(name IN LISTS file_names)
        string(REGEX REPLACE "d$" "" release_name "${name}")
        if(release_name STREQUAL name OR NOT release_name IN_LIST file_names)
          list(APPEND names "${name}")
        endif()
      endforeach()
    else()
      file(GLOB files RELATIVE "${plugins_dir}/${type}" "${plugins_dir}/${type}/lib*.so")
      foreach(file_name IN LISTS files)
        string(REGEX REPLACE "^lib(.+)\\.so$" "\\1" name "${file_name}")
        list(APPEND names "${name}")
      endforeach()
    endif()
    list(APPEND all_names ${names})
    if(NOT type IN_LIST _beebeep_plugin_types_${key} OR type IN_LIST BEEBEEP_PLUGIN_TYPES_NEVER)
      if(type STREQUAL "platforms")
        list(APPEND exclude_names ${names}) # Qt adds the default platform by name, even with the type excluded
      endif()
      if(NOT (WIN32 AND type STREQUAL "platforms"))
        list(APPEND exclude_types "${type}")
      endif()
      continue()
    endif()
    foreach(name IN LISTS names)
      if(name IN_LIST _beebeep_plugin_names_${key}_${type})
        list(APPEND allowed_files "${name}")
        if(type STREQUAL "platforms")
          list(APPEND include_names "${name}")
        endif()
      else()
        list(APPEND exclude_names "${name}")
      endif()
    endforeach()
    if(NOT type STREQUAL "platforms")
      list(APPEND include_types "${type}")
    elseif(NOT WIN32) # windeployqt would drop the names included from an excluded platforms type
      list(APPEND exclude_types "${type}")
    endif()
  endforeach()
  foreach(type IN LISTS _beebeep_plugin_types_${key})
    foreach(name IN LISTS _beebeep_plugin_names_${key}_${type})
      if(NOT name IN_LIST allowed_files)
        list(APPEND problems "${key} allows ${type}/${name}, which ${plugins_dir} lacks")
      endif()
    endforeach()
  endforeach()
  # windeployqt matches a name whole: no name reaches past itself there.
  set(ending_exclude_names ${exclude_names})
  set(ending_include_names ${include_names})
  if(WIN32)
    set(ending_exclude_names "")
    set(ending_include_names "")
  endif()
  foreach(name IN LISTS ending_exclude_names)
    foreach(allowed IN LISTS allowed_files)
      string(LENGTH "${name}" name_length)
      string(LENGTH "${allowed}" allowed_length)
      if(NOT name STREQUAL allowed AND allowed_length GREATER name_length)
        math(EXPR start "${allowed_length} - ${name_length}")
        string(SUBSTRING "${allowed}" ${start} -1 ending)
        if(ending STREQUAL name)
          list(APPEND problems "excluding ${name} would also drop ${allowed}, which ${key} allows")
        endif()
      endif()
    endforeach()
  endforeach()
  foreach(name IN LISTS ending_include_names)
    foreach(other IN LISTS all_names)
      string(LENGTH "${name}" name_length)
      string(LENGTH "${other}" other_length)
      if(NOT name STREQUAL other AND other_length GREATER name_length)
        math(EXPR start "${other_length} - ${name_length}")
        string(SUBSTRING "${other}" ${start} -1 ending)
        if(ending STREQUAL name)
          list(APPEND problems "including ${name} would also bring ${other}")
        endif()
      endif()
    endforeach()
  endforeach()
  foreach(problem IN LISTS problems)
    message(${severity} "beebeep_plugin_deploy_arguments: ${problem}")
    if(multi_config)
      install(CODE "if(CMAKE_INSTALL_CONFIG_NAME MATCHES \"${release_types}\")\n  message(FATAL_ERROR [=[beebeep_plugin_deploy_arguments: ${problem}]=])\nendif()"
        ALL_COMPONENTS)
    endif()
  endforeach()
  set(arguments "")
  if(include_types)
    list(APPEND arguments INCLUDE_PLUGIN_TYPES ${include_types})
  endif()
  if(include_names)
    list(APPEND arguments INCLUDE_PLUGINS ${include_names})
  endif()
  if(exclude_names)
    list(APPEND arguments EXCLUDE_PLUGINS ${exclude_names})
  endif()
  if(exclude_types)
    list(APPEND arguments EXCLUDE_PLUGIN_TYPES ${exclude_types})
  endif()
  set(${out_var} "${arguments}" PARENT_SCOPE)
endfunction()

# beebeep_apply_plugin_policy( <package's plugins folder> <key> <Qt's plugins folder> ):
# makes a macOS package's PlugIns/ hold exactly what <key> allows, once
# macdeployqt has filled it. **Deliberately after the deploy, by file
# name**: macdeployqt has no selection by name or type (it copies the
# plugins of every framework the app links, and the image formats always),
# and Qt's CMake deploy passes none of its plugin arguments to it on macOS.
# A type the key does not allow goes whole; in an allowed type, every file
# but the allowed lib<name>.dylib goes, and an allowed one the deploy did
# not copy comes from the kit (the minimal platform, an image format no
# linked framework brings). The QML module plugins macdeployqt puts under
# quick/ stay, all but the virtual keyboard's; BeeBEEP's own plugins'
# folders are left alone. An allowed name the kit lacks is an error: this
# runs for a package only, before anything is signed. Script mode, from
# deploy_macos.sh:
#   cmake -DBEEBEEP_PLUGIN_POLICY_APPLY=<PlugIns> -DBEEBEEP_PLUGIN_POLICY_KEY=<key>
#         -DBEEBEEP_QT_PLUGINS=<Qt's plugins folder> -P BeebeepPluginPolicy.cmake
function(beebeep_apply_plugin_policy package_dir key kit_dir)
  if(NOT key IN_LIST BEEBEEP_PLUGIN_POLICY_KEYS)
    message(FATAL_ERROR "beebeep_apply_plugin_policy: no package key '${key}'")
  endif()
  if(NOT IS_DIRECTORY "${package_dir}" OR NOT IS_DIRECTORY "${kit_dir}")
    message(FATAL_ERROR "beebeep_apply_plugin_policy: ${package_dir} or ${kit_dir} is no folder")
  endif()
  file(GLOB package_types LIST_DIRECTORIES TRUE RELATIVE "${package_dir}" "${package_dir}/*")
  list(SORT package_types)
  foreach(type IN LISTS package_types)
    set(type_dir "${package_dir}/${type}")
    if(NOT IS_DIRECTORY "${type_dir}" OR type IN_LIST BEEBEEP_PLUGINS_OWN)
      continue()
    endif()
    if(type STREQUAL "quick")
      file(GLOB keyboard_files RELATIVE "${type_dir}" "${type_dir}/libvirtualkeyboardplugin*.dylib" "${type_dir}/libqtvkb*.dylib")
      foreach(file_name IN LISTS keyboard_files)
        message(STATUS "beebeep_apply_plugin_policy: ${key} removes ${type}/${file_name}")
        file(REMOVE "${type_dir}/${file_name}")
      endforeach()
      continue()
    endif()
    if(NOT type IN_LIST _beebeep_plugin_types_${key} OR type IN_LIST BEEBEEP_PLUGIN_TYPES_NEVER)
      message(STATUS "beebeep_apply_plugin_policy: ${key} removes ${type}/")
      file(REMOVE_RECURSE "${type_dir}")
      continue()
    endif()
    file(GLOB files LIST_DIRECTORIES TRUE RELATIVE "${type_dir}" "${type_dir}/*")
    foreach(file_name IN LISTS files)
      string(REGEX REPLACE "^lib(.+)\\.dylib$" "\\1" name "${file_name}")
      if(name STREQUAL file_name OR NOT name IN_LIST _beebeep_plugin_names_${key}_${type})
        message(STATUS "beebeep_apply_plugin_policy: ${key} removes ${type}/${file_name}")
        file(REMOVE_RECURSE "${type_dir}/${file_name}")
      endif()
    endforeach()
  endforeach()
  foreach(type IN LISTS _beebeep_plugin_types_${key})
    foreach(name IN LISTS _beebeep_plugin_names_${key}_${type})
      set(file_name "lib${name}.dylib")
      if(EXISTS "${package_dir}/${type}/${file_name}")
        continue()
      endif()
      if(NOT EXISTS "${kit_dir}/${type}/${file_name}")
        message(FATAL_ERROR "beebeep_apply_plugin_policy: ${key} allows ${type}/${name}, which ${kit_dir} lacks")
      endif()
      message(STATUS "beebeep_apply_plugin_policy: ${key} adds ${type}/${file_name} from the kit")
      file(COPY "${kit_dir}/${type}/${file_name}" DESTINATION "${package_dir}/${type}")
    endforeach()
  endforeach()
endfunction()

# beebeep_import_plugins_by_policy( <target> <key> ): links into <target>
# exactly the static plugins <key> allows (iOS, where every plugin is
# linked into the app). **Deliberately no default plugin at all**
# (NO_DEFAULT), then each allowed type's plugins by name: the linked
# modules' defaults would bring the QML debugger, and the image readers the
# policy refuses, into the package. A plugin's name is its library's
# (lib<name>.a), read from the plugin targets the Qt packages declared;
# the QML module plugins come through the QML import scan, untouched. An
# allowed name no plugin target provides is an error: the app would start
# without it.
function(beebeep_import_plugins_by_policy target key)
  if(NOT key IN_LIST BEEBEEP_PLUGIN_POLICY_KEYS)
    message(FATAL_ERROR "beebeep_import_plugins_by_policy: no package key '${key}'")
  endif()
  set(found "")
  foreach(plugin_target IN LISTS QT_ALL_PLUGINS_VERSIONED_FOUND_VIA_FIND_PACKAGE)
    if(NOT TARGET "${plugin_target}")
      continue()
    endif()
    get_target_property(type "${plugin_target}" QT_PLUGIN_TYPE)
    get_target_property(location "${plugin_target}" IMPORTED_LOCATION_RELEASE)
    if(NOT location)
      get_target_property(location "${plugin_target}" IMPORTED_LOCATION)
    endif()
    if(NOT type OR NOT location)
      continue()
    endif()
    get_filename_component(file_name "${location}" NAME)
    string(REGEX REPLACE "^lib(.+)\\.a$" "\\1" name "${file_name}")
    if(type IN_LIST _beebeep_plugin_types_${key} AND NOT type IN_LIST BEEBEEP_PLUGIN_TYPES_NEVER
       AND name IN_LIST _beebeep_plugin_names_${key}_${type})
      list(APPEND targets_${type} "${plugin_target}")
      list(APPEND found "${type}/${name}")
    endif()
  endforeach()
  set(arguments NO_DEFAULT)
  foreach(type IN LISTS _beebeep_plugin_types_${key})
    foreach(name IN LISTS _beebeep_plugin_names_${key}_${type})
      if(NOT "${type}/${name}" IN_LIST found)
        message(FATAL_ERROR "beebeep_import_plugins_by_policy: ${key} allows ${type}/${name}, which no Qt plugin target provides")
      endif()
    endforeach()
    if(targets_${type})
      list(APPEND arguments INCLUDE_BY_TYPE ${type} ${targets_${type}})
    endif()
  endforeach()
  message(STATUS "beebeep_import_plugins_by_policy: ${target} links ${found}")
  qt_import_plugins(${target} ${arguments})
endfunction()

if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE AND DEFINED BEEBEEP_PLUGIN_POLICY_JSON)
  beebeep_write_plugin_policy("${BEEBEEP_PLUGIN_POLICY_JSON}" ${BEEBEEP_PLUGIN_POLICY_KEYS})
endif()
if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE AND DEFINED BEEBEEP_PLUGIN_POLICY_APPLY)
  beebeep_apply_plugin_policy("${BEEBEEP_PLUGIN_POLICY_APPLY}" "${BEEBEEP_PLUGIN_POLICY_KEY}" "${BEEBEEP_QT_PLUGINS}")
endif()
