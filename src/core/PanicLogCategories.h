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

#ifndef MM_PANICLOGCATEGORIES_H
#define MM_PANICLOGCATEGORIES_H

#include <QByteArrayView>
#include <QString>

/**
 * @class PanicLogCategories
 * @brief The logging categories whose debug and info lines the panic log writes and a support file carries: BeeBEEP's, and a named few of Qt's.
 *
 * **Deliberately a list of what comes in, never of what stays out**: Qt logs the texts it draws, the keys it reads and the
 * bytes it sends under many names, others on each system, and a new Qt adds some. A name nobody looked at is a line less
 * in a log; left out by hand, it would be a person's message in it. A name enters only after every debug and info line Qt's
 * sources write under it was read, on every system, and none can hold what a person writes, reads or names.
 *
 * **One list for the writing and for the sending**: a log already on the disk may come from a version that wrote every category.
 */
class PanicLogCategories
{
public:
  /** @brief The rules for QLoggingCategory::setFilterRules(): debug and info on for the list and off for anything else; warnings as Qt has them. */
  [[nodiscard]] static QString filterRules();
  /** @brief Whether category is in the list; an empty one, a line written without any, is not. */
  [[nodiscard]] static bool holds( QByteArrayView category ) noexcept;
  /** @brief Whether a support file leaves out every line of category, its warnings too: they hold what a person opened. The log on the disk keeps them. */
  [[nodiscard]] static bool isLeftOutWhole( QByteArrayView category ) noexcept;
};

#endif // MM_PANICLOGCATEGORIES_H
