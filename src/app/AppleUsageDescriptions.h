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

#ifndef MM_APPLEUSAGEDESCRIPTIONS_H
#define MM_APPLEUSAGEDESCRIPTIONS_H

#include <QtGlobal>

/**
 * @struct AppleUsageDescription
 * @brief The text macOS and iOS show when BeeBEEP first asks for a permission.
 *
 * Each entry is a `*UsageDescription` value of the bundle's Info.plist, in
 * English, with the Info.plist key (or several, separated by a space, that
 * share one text) as its disambiguation.
 *
 * **Deliberately read by tools, not by the program**: lupdate takes the
 * strings into the translation files under the context "InfoPlist", like
 * any other string, so a translator gets them in the same file; the build
 * (cmake/BeebeepAppleLocalizations.cmake) reads this file again to write
 * the English values into both Info.plist files and reads the translation
 * files to write each language's `<language>.lproj/InfoPlist.strings`,
 * which the system shows instead of the English. Nothing includes this
 * header. The build's reader is simple: one entry per line, plain text
 * with no escape sequence, no semicolon and no parenthesis.
 */
struct AppleUsageDescription
{
  const char* text;
  const char* keys;
};

inline constexpr AppleUsageDescription c_appleUsageDescriptions[] =
{
  QT_TRANSLATE_NOOP3( "InfoPlist", "BeeBEEP uses Bluetooth so your contacts nearby can recognize you and exchange messages with you, also without Wi-Fi, while the app is open.", "NSBluetoothAlwaysUsageDescription NSBluetoothPeripheralUsageDescription" ),
  QT_TRANSLATE_NOOP3( "InfoPlist", "BeeBEEP needs access to your local network to find nearby devices, connect to them directly, and send encrypted messages.", "NSLocalNetworkUsageDescription" ),
  QT_TRANSLATE_NOOP3( "InfoPlist", "BeeBEEP uses the microphone for your calls and for the voice messages you record.", "NSMicrophoneUsageDescription" ),
};

#endif // MM_APPLEUSAGEDESCRIPTIONS_H
