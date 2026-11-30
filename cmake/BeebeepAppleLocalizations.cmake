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
# The languages of the macOS and iOS bundles, from the translation files.
#
# beebeep_apple_localizations( <target>
#   SOURCE <header>         the English texts (src/app/AppleUsageDescriptions.h)
#   TS_DIR <dir>            where beebeep_<code>.ts are
#   CODES <code>...         the shipped languages, as Qt names
#   OUTPUT_DIR <dir> )      where <language>.lproj/InfoPlist.strings are written
#
# sets, in the caller's scope, what both Info.plist files substitute:
#   BEEBEEP_APPLE_LOCALIZATIONS   the CFBundleLocalizations entries, Apple spelling
#   BEEBEEP_PLIST_<key>           each *UsageDescription's English value
# and adds every language's InfoPlist.strings to <target>'s
# Contents/Resources/<language>.lproj (Resources/<language>.lproj on iOS).
#
# **Deliberately at configure time**, the header and the .ts files being
# configure dependencies: the files exist before the build, so the Xcode
# generator (iOS) and Ninja (macOS) copy them alike, as plain resources.
# A .ts changes when lupdate runs or a translator delivers one, rarely
# enough that the reconfigure it triggers costs nothing.
#
# **Deliberately one file per shipped language, translated or not**: an
# entry not translated yet is left out and the system shows the
# Info.plist's English; the set of files is then the language list, the
# same at every configure. English has none: the Info.plist is its text.

# The Apple name of a Qt language code: the Serbian file is in the Latin
# script, the Portuguese one (pt) is Brazil's and pt_PT Portugal's (pt-PT,
# the default rule), the Spanish one (es) is Latin America's (es-419) and
# es_ES Spain's -- Apple's own "es", as Apple has long named it -- Chinese
# goes by script.
function(_beebeep_apple_language code out_var)
  if(code STREQUAL "zh_CN")
    set(name "zh-Hans")
  elseif(code STREQUAL "zh_TW")
    set(name "zh-Hant")
  elseif(code STREQUAL "sr")
    set(name "sr-Latn")
  elseif(code STREQUAL "pt")
    set(name "pt-BR")
  elseif(code STREQUAL "es")
    set(name "es-419")
  elseif(code STREQUAL "es_ES")
    set(name "es")
  else()
    string(REPLACE "_" "-" name "${code}")
  endif()
  set(${out_var} "${name}" PARENT_SCOPE)
endfunction()

# The five XML entities lupdate writes, back to their characters.
function(_beebeep_xml_unescape text out_var)
  string(REPLACE "&lt;" "<" text "${text}")
  string(REPLACE "&gt;" ">" text "${text}")
  string(REPLACE "&quot;" "\"" text "${text}")
  string(REPLACE "&apos;" "'" text "${text}")
  string(REPLACE "&amp;" "&" text "${text}")
  set(${out_var} "${text}" PARENT_SCOPE)
endfunction()

function(beebeep_apple_localizations target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "SOURCE;TS_DIR;OUTPUT_DIR" "CODES")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${arg_SOURCE}")

  # The English texts and their keys, in the header's order.
  file(READ "${arg_SOURCE}" header)
  string(REGEX MATCHALL "QT_TRANSLATE_NOOP3\\(" openings "${header}")
  string(REGEX MATCHALL "QT_TRANSLATE_NOOP3\\([^)\n]*\\)" entries "${header}")
  list(LENGTH openings opening_count)
  list(LENGTH entries entry_count)
  if(NOT opening_count EQUAL entry_count OR entry_count EQUAL 0)
    message(FATAL_ERROR "${arg_SOURCE}: ${opening_count} QT_TRANSLATE_NOOP3( but ${entry_count} read -- one entry per line, no parenthesis in its text")
  endif()
  set(texts "")
  set(index 0)
  foreach(entry IN LISTS entries)
    if(NOT entry MATCHES "^QT_TRANSLATE_NOOP3\\([ \t]*\"InfoPlist\"[ \t]*,[ \t]*\"([^\"\\\\]*)\"[ \t]*,[ \t]*\"([A-Za-z ]+)\"[ \t]*\\)$")
      message(FATAL_ERROR "${arg_SOURCE}: cannot read ${entry} -- context \"InfoPlist\", plain text with no escape, keys")
    endif()
    set(text "${CMAKE_MATCH_1}")
    string(REPLACE " " ";" keys "${CMAKE_MATCH_2}")
    set(text_${index} "${text}")
    set(keys_${index} "${keys}")
    # The Info.plist's English: XML text.
    string(REPLACE "&" "&amp;" plist_text "${text}")
    string(REPLACE "<" "&lt;" plist_text "${plist_text}")
    string(REPLACE ">" "&gt;" plist_text "${plist_text}")
    foreach(key IN LISTS keys)
      set(BEEBEEP_PLIST_${key} "${plist_text}" PARENT_SCOPE)
    endforeach()
    math(EXPR index "${index} + 1")
  endforeach()

  set(localizations "")
  foreach(code IN LISTS arg_CODES)
    _beebeep_apple_language("${code}" language)
    string(APPEND localizations "        <string>${language}</string>\n")
    if(code STREQUAL "en")
      continue()
    endif()

    set(ts_file "${arg_TS_DIR}/beebeep_${code}.ts")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ts_file}")
    file(READ "${ts_file}" ts)
    # The InfoPlist context only: before the first lupdate it has none.
    string(FIND "${ts}" "<name>InfoPlist</name>" context_start)
    set(context "")
    if(NOT context_start EQUAL -1)
      string(SUBSTRING "${ts}" ${context_start} -1 context)
      string(FIND "${context}" "</context>" context_end)
      string(SUBSTRING "${context}" 0 ${context_end} context)
    endif()

    set(strings "/* Generated by the build from translations/beebeep_${code}.ts: the translation is edited there. */\n")
    set(index 0)
    while(index LESS entry_count)
      set(text "${text_${index}}")
      set(translation "")
      # The message whose source is this text: a translation of an older
      # text is never used.
      string(REPLACE "&" "&amp;" ts_source "${text}")
      string(REPLACE "<" "&lt;" ts_source "${ts_source}")
      string(REPLACE ">" "&gt;" ts_source "${ts_source}")
      string(REPLACE "'" "&apos;" ts_source "${ts_source}")
      string(REPLACE "\"" "&quot;" ts_source "${ts_source}")
      string(FIND "${context}" "<source>${ts_source}</source>" source_at)
      if(NOT source_at EQUAL -1)
        string(SUBSTRING "${context}" ${source_at} -1 message)
        string(FIND "${message}" "</message>" message_end)
        string(SUBSTRING "${message}" 0 ${message_end} message)
        # An unfinished, vanished or obsolete one carries a type: left out.
        if(message MATCHES "<translation>([^<]+)</translation>")
          _beebeep_xml_unescape("${CMAKE_MATCH_1}" translation)
        endif()
      endif()
      if(NOT translation STREQUAL "")
        string(REPLACE "\\" "\\\\" translation "${translation}")
        string(REPLACE "\"" "\\\"" translation "${translation}")
        string(REPLACE "\n" "\\n" translation "${translation}")
        foreach(key IN LISTS keys_${index})
          string(APPEND strings "\"${key}\" = \"${translation}\";\n")
        endforeach()
      endif()
      math(EXPR index "${index} + 1")
    endwhile()

    # Written only when it changed: an unchanged file copies nothing again.
    set(lproj "${arg_OUTPUT_DIR}/${language}.lproj")
    file(WRITE "${lproj}/InfoPlist.strings.new" "${strings}")
    file(COPY_FILE "${lproj}/InfoPlist.strings.new" "${lproj}/InfoPlist.strings" ONLY_IF_DIFFERENT)
    file(REMOVE "${lproj}/InfoPlist.strings.new")
    # Xcode keeps a file's <language>.lproj folder by itself (a localized
    # variant): naming the folder too would nest it twice.
    if(CMAKE_GENERATOR STREQUAL "Xcode")
      set(package_location "Resources")
    else()
      set(package_location "Resources/${language}.lproj")
    endif()
    set_source_files_properties("${lproj}/InfoPlist.strings" PROPERTIES MACOSX_PACKAGE_LOCATION "${package_location}")
    target_sources(${target} PRIVATE "${lproj}/InfoPlist.strings")
  endforeach()

  string(STRIP "${localizations}" localizations)
  set(BEEBEEP_APPLE_LOCALIZATIONS "        ${localizations}" PARENT_SCOPE)
endfunction()

# beebeep_check_plist_texts( <Info.plist> ): every @BEEBEEP_PLIST_<key>@ it
# names has a text, after beebeep_apple_localizations() -- configure_file
# would otherwise leave an empty value, which the system shows as no
# explanation at all (and an App Store upload refuses).
function(beebeep_check_plist_texts plist)
  file(READ "${plist}" content)
  string(REGEX MATCHALL "@BEEBEEP_PLIST_[A-Za-z]+@" placeholders "${content}")
  foreach(placeholder IN LISTS placeholders)
    string(REGEX REPLACE "^@(.*)@$" "\\1" variable "${placeholder}")
    if(NOT DEFINED ${variable})
      message(FATAL_ERROR "${plist} names ${placeholder}, which src/app/AppleUsageDescriptions.h has no entry for")
    endif()
  endforeach()
endfunction()
