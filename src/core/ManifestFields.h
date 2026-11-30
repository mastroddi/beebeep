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

#ifndef MM_MANIFESTFIELDS_H
#define MM_MANIFESTFIELDS_H

#include <QDate>
#include <QJsonValue>
#include <QMap>
#include <QString>

/**
 * @class ManifestFields
 * @brief The checks on the fields a person reads of a Mini App: the one place a manifest and a catalogue's entry have them from.
 *
 * **Deliberately one class for both readers**: the catalogue lists what
 * a bundle's manifest says, so a name the manifest would refuse must not
 * reach the screen through the list. Each function reads one JSON value;
 * a false answer sets `*error` where the function takes one.
 */
class ManifestFields
{
public:
  /** @brief The names of `{ "en": ..., "it": ... }`: each a short non-empty string with no `<` or `>`, `en` among them. */
  [[nodiscard]] static bool readNames( const QJsonValue& value, const QString& what, QMap<QString, QString>* names, QString* error );

  /** @brief The texts of `{ "en": ..., "it": ... }`: each at most \p max_chars characters, no `<` or `>`, `en` among them. */
  [[nodiscard]] static bool readTexts( const QJsonValue& value, const QString& what, int max_chars, QMap<QString, QString>* texts, QString* error );

  /** @brief The length of \p text as a person counts it: Unicode characters, not UTF-16 units (a bee emoji is one). */
  [[nodiscard]] static qsizetype characterCount( const QString& text );

  /** @brief True for a string that is an https address with a host, of a sane size. */
  [[nodiscard]] static bool isHttpsAddress( const QJsonValue& value );

  /** @brief `{ "name", "url" }`: the name non-empty, at most MiniAppManifest::c_maxAuthorNameChars, no `<` or `>`; the url, if any, https. */
  [[nodiscard]] static bool readAuthor( const QJsonValue& value, QString* name, QString* url, QString* error );

  /** @brief True for a string an SPDX expression could be: its characters and length, never the list of licences. */
  [[nodiscard]] static bool isLicense( const QJsonValue& value );

  /** @brief A date of the form YYYY-MM-DD: by its form alone, never against this computer's clock. */
  [[nodiscard]] static bool readReleased( const QJsonValue& value, QDate* released );
};

#endif // MM_MANIFESTFIELDS_H
