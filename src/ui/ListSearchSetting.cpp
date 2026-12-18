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

#include "ListSearchSetting.h"

#include <QSettings>

namespace
{
constexpr auto c_alwaysShowSearchKey = "Appearance/AlwaysShowSearch";
} // anonymous namespace

ListSearchSetting::ListSearchSetting( QSettings& settings, const std::optional<bool>& rc_default, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_default( rc_default.value_or( true ) )
{
  if( const QVariant kept = settings.value( QLatin1String( c_alwaysShowSearchKey ) ); kept.isValid() )
    m_ownChoice = kept.toBool();
  setObjectName( QStringLiteral( "ListSearchSetting" ) );
}

bool ListSearchSetting::isAlwaysShown() const noexcept
{
  return m_ownChoice.value_or( m_default );
}

void ListSearchSetting::setAlwaysShown( bool always_shown )
{
  if( m_ownChoice == always_shown )
    return;

  const bool is_changed = isAlwaysShown() != always_shown;
  m_ownChoice = always_shown;
  m_settings.setValue( QLatin1String( c_alwaysShowSearchKey ), always_shown );
  if( is_changed )
    emit alwaysShownChanged();
}
