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

#ifndef MM_THIRDPARTYCOMPONENTS_H
#define MM_THIRDPARTYCOMPONENTS_H

#include <QString>
#include <QVariantList>

#include <optional>

/**
 * @namespace ThirdPartyComponents
 * @brief The third-party software BeeBEEP is built on, as About's "Third-party software" section lists it.
 *
 * Each entry is a QVariantMap with "name", "version", "license", "url"
 * (the license's web page) and "licenseText" (the full text, read from
 * `:/licenses/<file>.txt`, empty and logged if missing) keys, ready for a
 * QML Repeater and LicenseScreen.qml. licenseText is reflowed for
 * display: the files' hard line breaks inside a paragraph become spaces
 * (blank lines, list items and rule lines kept), so a narrow window
 * wraps whole sentences instead of every 72-column fragment. Versions
 * that can differ from what the build was configured with are read at
 * runtime: Qt through qVersion(), OpenSSL through OpenSSL_version(),
 * SQLite through its own sqlite_version() on a throwaway in-memory
 * QSQLITE connection. Versions pinned by the build itself (QtKeychain's
 * tag, the emoji font's tag) are passed in by the caller, which gets
 * them from CMake; the Unicode Emoji version comes from the compiled-in
 * emoji catalog (EmojiController::catalogVersion()). The audio libraries
 * (Opus, Ogg, webrtc-audio-processing and the Abseil inside it) are listed
 * only where this binary links them, which only the caller knows: each
 * comes as an optional version, read by the build from the libraries'
 * own files. A build with the legacy bridge lists last the two pieces of
 * code it vendors, tiny-ECDH-c and Erdelsky's Rijndael, with no version:
 * they have none of their own.
 *
 * **Deliberately stateless functions** (the Avatar shape): computed once
 * at startup from what the process already has, nothing to keep in sync.
 */
namespace ThirdPartyComponents
{

/**
 * @brief Builds the list, in display order.
 *
 * @param qtkeychain_version The QtKeychain tag the build fetched (e.g. "0.14.0"), empty where the build does not use it (macOS/iOS) -- it is then not listed.
 * @param emoji_font_family The bundled emoji font's family, empty where none is bundled -- the font is then not listed; listed, it is named as its authors name it (EmojiFont::c_bundledCreditName).
 * @param emoji_font_version The bundled emoji font's release (e.g. "2.051"); ignored when emoji_font_family is empty.
 * @param unicode_emoji_version The Unicode Emoji version the emoji picker's catalog comes from (e.g. "17.0"), empty when no catalog was loaded -- Unicode's data is then not listed.
 * @param opus_version libopus's version (e.g. "1.6.1") where this binary links it, std::nullopt where it does not -- it is then not listed.
 * @param ogg_version libogg's version (e.g. "1.3.6"), as opus_version.
 * @param webrtc_apm_version webrtc-audio-processing's version (e.g. "2.1"), as opus_version.
 * @param abseil_version The Abseil release built inside webrtc-audio-processing (e.g. "20240722.0"), as opus_version.
 * @return One QVariantMap per component.
 *
 * **An audio library is listed even with an empty version**: whether it
 * is inside the binary decides the row and its license, not whether the
 * build could read its version.
 */
[[nodiscard]] QVariantList list( const QString& qtkeychain_version, const QString& emoji_font_family, const QString& emoji_font_version,
                                 const QString& unicode_emoji_version,
                                 const std::optional<QString>& opus_version = std::nullopt, const std::optional<QString>& ogg_version = std::nullopt,
                                 const std::optional<QString>& webrtc_apm_version = std::nullopt, const std::optional<QString>& abseil_version = std::nullopt );

}

#endif // MM_THIRDPARTYCOMPONENTS_H
