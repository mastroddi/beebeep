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


#include "PluginShownName.h"
#include "NameCollator.h"
#include "PluginId.h"

#include <QVariantMap>

#include <algorithm>

namespace
{

/** @brief What the public name of each of BeeBEEP's games ends with, never translated. */
constexpr auto c_ownNameEnding = " for BeeBEEP";

} // anonymous namespace

QString PluginShownName::mode( const std::optional<PluginManifest>& local, const QString& plugin_id, const QString& mode_id, const QString& sent_mode_name,
                               const QString& sent_plugin_name )
{
  if( local && PluginId::isReserved( plugin_id ) )
  {
    const QString own = local->mode( mode_id ).name;
    if( !own.isEmpty() )
      return own;
  }
  return sent_mode_name.isEmpty() ? sent_plugin_name : sent_mode_name;
}

QString PluginShownName::inList( const QString& plugin_id, const QString& name )
{
  const QLatin1String ending( c_ownNameEnding );
  if( !PluginId::isReserved( plugin_id ) || !name.endsWith( ending ) || name.size() == ending.size() )
    return name;
  return name.chopped( ending.size() );
}

QVariantList PluginShownName::sortedForList( const QVariantList& items, const QString& name_key )
{
  QVariantList sorted = items;
  const QCollator collator = NameCollator::create();
  std::ranges::stable_sort( sorted, [ &collator, &name_key ]( const QVariant& one, const QVariant& other )
  {
    return collator.compare( one.toMap().value( name_key ).toString(), other.toMap().value( name_key ).toString() ) < 0;
  } );
  return sorted;
}
