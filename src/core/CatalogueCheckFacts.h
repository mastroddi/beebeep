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

#ifndef MM_CATALOGUECHECKFACTS_H
#define MM_CATALOGUECHECKFACTS_H

#include <QDate>

/**
 * @struct CatalogueCheckFacts
 * @brief What SmartCatalogueCheck decides from: the state of this BeeBEEP at the moment of a daily read of the catalogue.
 */
struct CatalogueCheckFacts
{
  bool catalogueOffered{ false };  /**< There is a catalogue, it may be fetched, and it lists Mini Apps on this platform (CataloguePolicy). */
  bool updateChecksOn{ false };    /**< The administrator lets BeeBEEP look for newer versions (UpdatePolicy::checks). */
  bool gamesOn{ false };           /**< Mini Apps allowed and the games turned on: with them off the catalogue lists none. */
  bool everRead{ false };          /**< A read succeeded here before, an empty list's too: the person has opened the catalogue. */
  bool listKnown{ false };         /**< The last list read has entries, which say what it lists. */
  bool listedInstalled{ false };   /**< At least one Mini App of that list is installed here. */
  bool miniAppInstalled{ false };  /**< At least one Mini App is installed here, listed or not. */
  QDate today;                     /**< Invalid when the clock cannot be believed. */
  QDate lastReadDay;               /**< The local day of the last good read, whoever asked for it; invalid before any. */
};

#endif // MM_CATALOGUECHECKFACTS_H
