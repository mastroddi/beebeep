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

#include "CloseActionSetting.h"
#include "Log.h"

#include <QSettings>

namespace
{

#if !defined( Q_OS_MACOS ) // no choice on a Mac
constexpr auto c_closeActionKey = "SystemTray/CloseAction";
#endif
// Retired: the switch the choice of three replaced. Removed, never read.
constexpr auto c_retiredMinimizeToTrayKey = "SystemTray/MinimizeToTray";

} // anonymous namespace

CloseActionSetting::CloseActionSetting( QSettings& settings, QObject* parent )
 : QObject( parent ),
   m_settings( settings )
{
  setObjectName( QStringLiteral( "CloseActionSetting" ) );
  if( m_settings.contains( QLatin1String( c_retiredMinimizeToTrayKey ) ) )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "removes the retired" << c_retiredMinimizeToTrayKey
                    << "-- the close button does" << nameOf( action() );
    m_settings.remove( QLatin1String( c_retiredMinimizeToTrayKey ) );
  }
}

CloseAction CloseActionSetting::action() const
{
#if defined( Q_OS_MACOS )
  return CloseAction::HideInTray; // the Mac's rule: closing the window never quits, whatever the settings carry
#else
  return fromName( m_settings.value( QLatin1String( c_closeActionKey ) ).toString() ).value_or( defaultAction() );
#endif
}

QString CloseActionSetting::actionName() const
{
  return nameOf( action() );
}

void CloseActionSetting::setActionName( const QString& name )
{
#if defined( Q_OS_MACOS )
  Q_UNUSED( name ) // no choice on a Mac: nothing to keep
#else
  const std::optional<CloseAction> chosen = fromName( name );
  if( !chosen )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refuses an unknown close action:" << name;
    return;
  }
  if( *chosen == action() && m_settings.contains( QLatin1String( c_closeActionKey ) ) )
    return;
  m_settings.setValue( QLatin1String( c_closeActionKey ), nameOf( *chosen ) );
  emit actionChanged();
#endif
}

CloseAction CloseActionSetting::defaultAction() noexcept
{
#if defined( Q_OS_WIN )
  return CloseAction::Minimize;
#else
  return CloseAction::HideInTray;
#endif
}

QString CloseActionSetting::defaultActionName()
{
  return nameOf( defaultAction() );
}

QString CloseActionSetting::nameOf( CloseAction action )
{
  switch( action )
  {
  case CloseAction::Minimize:   return QStringLiteral( "Minimize" );
  case CloseAction::HideInTray: return QStringLiteral( "HideInTray" );
  case CloseAction::Quit:       return QStringLiteral( "Quit" );
  default:                      return nameOf( defaultAction() );
  }
}

std::optional<CloseAction> CloseActionSetting::fromName( const QString& name )
{
  for( quint8 value = 0; value < static_cast<quint8>( CloseAction::NumCloseAction ); ++value )
  {
    const auto action = static_cast<CloseAction>( value );
    if( name == nameOf( action ) )
      return action;
  }
  return std::nullopt;
}
