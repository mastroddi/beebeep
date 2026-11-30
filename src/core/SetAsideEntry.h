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


#ifndef MM_SETASIDEENTRY_H
#define MM_SETASIDEENTRY_H

#include "SetAsideReason.h"

#include <QDateTime>
#include <QString>

/**
 * @struct SetAsideEntry
 * @brief One folder of set-aside/ as SetAside::entries() read it: from its name and a stat of its files, never their content.
 *
 * **Deliberately bare camelCase fields**: a plain data holder.
 */
struct SetAsideEntry
{
  QString name;                                         /**< The folder's name, "20261113-221500-new-keys": what SetAside::remove() takes. */
  QDateTime when;                                       /**< When it was set aside, local time, from the name. */
  SetAsideReason reason{ SetAsideReason::NewKeys };     /**< Why, from the name. */
  qint64 bytes{ 0 };                                    /**< The size of the files in it. */
};

#endif // MM_SETASIDEENTRY_H
