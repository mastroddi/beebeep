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

#ifndef MM_TIPCATALOGUE_H
#define MM_TIPCATALOGUE_H

#include "Tip.h"

#include <QList>
#include <QString>
#include <QStringList>

/**
 * @class TipCatalogue
 * @brief Every tip of the day, in the order they are shown, and which words a platform reads.
 *
 * **One source**: the tips' English lives here and nowhere else in the
 * program; the website's page of tips says the same words, held to them by
 * a test, so the two never drift apart.
 */
class TipCatalogue
{
public:
  /** @brief Every tip, in order. */
  [[nodiscard]] static const QList<Tip>& all();
  /** @brief The platform this build runs on, as the tips name it. */
  [[nodiscard]] static TipText::Platform thisPlatform() noexcept;
  /** @brief The words of tip for platform: its own, else its kind of device's, else everyone's; null when the tip is not for it. */
  [[nodiscard]] static const TipText* textFor( const Tip& tip, TipText::Platform platform ) noexcept;
  /** @brief The ids of the tips platform shows, in order. */
  [[nodiscard]] static QStringList idsFor( TipText::Platform platform );
  /** @brief The tip with this id; null if none. */
  [[nodiscard]] static const Tip* find( const QString& tip_id ) noexcept;
};

#endif // MM_TIPCATALOGUE_H
