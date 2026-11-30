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


#ifndef MM_MINIAPPAPPEARANCE_H
#define MM_MINIAPPAPPEARANCE_H

#include <QJsonObject>
#include <QString>

#include <mutex>

/**
 * @class MiniAppAppearance
 * @brief How BeeBEEP looks and speaks right now -- its language and its light or dark choice -- as a mini-app's page is told at connect.
 *
 * **Deliberately BeeBEEP's, not the browser's**: a page in a web view follows
 * the system, which may differ from what the user chose inside BeeBEEP, so
 * the page is told (`locale`, `colorScheme` in the connect reply) and
 * follows BeeBEEP. The language is set once at start; the colour scheme is
 * the interface's own and changes on the interface's thread while sessions
 * authenticate on Core's, hence the lock -- two short strings, no
 * contention to speak of.
 */
class MiniAppAppearance
{
public:
  /** @brief The language BeeBEEP runs in (`it`, `pt_BR`; `en` when no translation is installed). */
  void setLocale( const QString& locale );
  /** @brief The scheme the interface shows: `light` or `dark`. */
  void setColorScheme( bool dark );

  /** @brief `{ "locale": ..., "colorScheme": "light" | "dark" }`, what MiniAppSession adds to the connect reply. */
  [[nodiscard]] QJsonObject toJson() const;

private:
  mutable std::mutex m_mutex;
  QString m_locale{ QStringLiteral( "en" ) };
  bool m_dark{ false };
};

#endif // MM_MINIAPPAPPEARANCE_H
