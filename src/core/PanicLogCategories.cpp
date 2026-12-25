//////////////////////////////////////////////////////////////////////
//
// BeeBEEP
//
// Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
//
// Copyright (C) 2010-2026 Marco Mastroddi
// SPDX-License-Identifier: GPL-3.0-only
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details. You should have received a
// copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// Author: Marco Mastroddi <https://www.marcomastroddi.com>
//
//////////////////////////////////////////////////////////////////////

#include "PanicLogCategories.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace
{
// A name alone is that category; with ".*" it is every category under it, and not the name itself. The four families of
// Qt's taken so were read whole, each category the sources of this Qt declare under them, on every system: a new Qt is read again.
//
// **Looked at and left out, whatever a case would gain**: qt.text.font.cmap prints each text drawn; qt.qpa.input.keys and
// .input.methods each text typed, on macOS and with IBus; qt.bluetooth the bytes of a write and of a notification;
// qt.sql.qsqlquery the queries; qt.multimedia.soundeffect, .samplecache, .camera, .player and .ffmpeg.metadata a file's
// name or its titles; .pipewire.registry what other programs play; .pulseaudio.engine the account's name. On Windows
// qt.qpa.window prints every window's title, qt.qpa.trayicon a notification's title and text, qt.qpa.menus every entry's
// text, qt.qpa.services every link and file opened.
//
// **Let in knowing it**: qt.qpa.screen on Windows names the screen's colour profile, a file of the system's; the devices of
// sound and video come with the name their owner may have given them.
constexpr std::array<std::string_view, 38> c_categories{
  "beebeep.*",
  // Whether there is a network and of which kind; the secure links: states, errors, certificates, counts of bytes.
  "qt.network.info",
  "qt.network.info.*",
  "qt.network.ssl",
  "qt.tlsbackend.*",
  // Which plugins and libraries are looked for, found and refused: paths of the installation.
  "qt.core.library",
  "qt.core.plugin.*",
  // The platform's start: its plugin, the screens and their scale, the way to the graphics driver and the driver found.
  "qt.qpa.plugin",
  "qt.qpa.screen",
  "qt.qpa.gl",
  "qt.highdpi",
  "qt.rhi.general",
  "qt.scenegraph.general",
  // What the system lets BeeBEEP use: the microphone, the camera, Bluetooth.
  "qt.permissions",
  "qt.permissions.*",
  // Calls and voice notes: the backend and its codecs, the devices with the names the system gives them, formats and states.
  "qt.multimedia.plugin",
  "qt.multimedia.symbolsresolver",
  "qt.multimedia.ffmpeg",
  "qt.multimedia.ffmpeg.hwaccel",
  "qt.multimedia.ffmpeg.v4l2cameradevices",
  "qt.multimedia.ffmpeg.mediacapturesession",
  "qt.multimedia.avfvideodevices",
  "qt.multimedia.audiodevice.probes",
  "qt.multimedia.alsa.output",
  "qt.multimedia.pipewire",
  "qt.multimedia.pipewire.devicemonitor",
  "qt.multimedia.pipewire.portal",
  "qt.multimedia.pulseaudio.input",
  "qt.multimedia.pulseaudio.output",
  "qt.multimedia.darwin.audiosession",
  "qt.multimedia.darwin.mediaDevices",
  "qt.multimedia.android.aaudiostream",
  "qt.multimedia.android.audiosink",
  "qt.multimedia.android.audiosource",
  // Windows's: the formats of a conversion, the errors of its video memory, the capture of a screen and of a window.
  "qt.multimedia.audioresampler",
  "qt.multimedia.hwaccel",
  "qt.multimedia.ffmpeg.screencapturedxgi",
  "qt.multimedia.ffmpeg.windowcapture.uwp",
};

// Their warnings hold it too: qt.qpa.services prints the whole address of a link or a file that could not be opened, on
// Windows and on Linux. That it failed stays in a line of BeeBEEP's, without the address (AttachmentOpener).
constexpr std::array<std::string_view, 1> c_leftOutWhole{ "qt.qpa.services" };
}

QString PanicLogCategories::filterRules()
{
  // First everything off: Qt leaves debug on for a category not under "qt.", and what QML's console.log(), a library or a
  // plugin says there was read by nobody.
  QString rules = QStringLiteral( "*.debug=false\n*.info=false\n" );
  for( const std::string_view category : c_categories )
  {
    const QLatin1StringView name( category.data(), static_cast<qsizetype>( category.size() ) );
    rules += name + QStringLiteral( ".debug=true\n" ) + name + QStringLiteral( ".info=true\n" );
  }
  return rules;
}

bool PanicLogCategories::holds( QByteArrayView category ) noexcept
{
  const std::string_view name( category.data(), static_cast<size_t>( category.size() ) );
  return std::any_of( c_categories.cbegin(), c_categories.cend(), [ name ]( std::string_view listed )
  {
    if( !listed.ends_with( '*' ) )
      return name == listed;
    listed.remove_suffix( 1 ); // the dot stays: "beebeep." never takes "beebeepx"
    return name.size() > listed.size() && name.starts_with( listed );
  } );
}

bool PanicLogCategories::isLeftOutWhole( QByteArrayView category ) noexcept
{
  const std::string_view name( category.data(), static_cast<size_t>( category.size() ) );
  return std::find( c_leftOutWhole.cbegin(), c_leftOutWhole.cend(), name ) != c_leftOutWhole.cend();
}
