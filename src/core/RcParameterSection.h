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

#ifndef MM_RCPARAMETERSECTION_H
#define MM_RCPARAMETERSECTION_H

#include <QStringList>

/**
 * @struct RcParameterSection
 * @brief A section of beebeep.rc that holds named parameters: its name and the store's list of them.
 *
 * The names are the store's own (its parameterNames()), the ones --param
 * and the console's set_parameter take: the rc sets them by name through
 * Core::setNamedParameter(), only in their own section.
 */
struct RcParameterSection
{
  const char* section;      /**< "Scaling", "Groups", ... as written in the rc. */
  QStringList ( *names )(); /**< The store's parameterNames(). */
};

#endif // MM_RCPARAMETERSECTION_H
