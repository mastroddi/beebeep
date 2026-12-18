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
#include "UserListLayout.h"

#include <QSettings>

namespace
{
constexpr auto c_compactListKey = "Users/CompactList";
constexpr auto c_showDeviceNamesKey = "Users/ShowDeviceNames";
} // anonymous namespace

UserListLayout::UserListLayout( QSettings& settings, const std::optional<bool>& rc_start, const std::optional<bool>& rc_device_names, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_compact( rc_start.value_or( settings.value( QLatin1String( c_compactListKey ), false ).toBool() ) ),
   m_deviceNames( rc_device_names.value_or( settings.value( QLatin1String( c_showDeviceNamesKey ), false ).toBool() ) )
{
  setObjectName( QStringLiteral( "UserListLayout" ) );
}

bool UserListLayout::isCompact() const noexcept
{
  return m_compact;
}

void UserListLayout::setCompact( bool compact )
{
  if( m_compact == compact )
    return;

  m_compact = compact;
  m_settings.setValue( QLatin1String( c_compactListKey ), compact );
  emit compactChanged();
}

bool UserListLayout::showsDeviceNames() const noexcept
{
  return m_deviceNames;
}

void UserListLayout::setDeviceNames( bool shown )
{
  if( m_deviceNames == shown )
    return;

  m_deviceNames = shown;
  m_settings.setValue( QLatin1String( c_showDeviceNamesKey ), shown );
  emit deviceNamesChanged();
}
