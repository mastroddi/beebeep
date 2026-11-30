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

#include "WindowsQuietFacts.h"

namespace
{

[[nodiscard]] QString notificationStateName( WindowsQuietFacts::NotificationState state )
{
  switch( state )
  {
  case WindowsQuietFacts::NotificationState::Unread:
    return QStringLiteral( "unread" );
  case WindowsQuietFacts::NotificationState::NotPresent:
    return QStringLiteral( "notPresent" );
  case WindowsQuietFacts::NotificationState::Busy:
    return QStringLiteral( "busy" );
  case WindowsQuietFacts::NotificationState::RunningD3dFullScreen:
    return QStringLiteral( "d3dFullScreen" );
  case WindowsQuietFacts::NotificationState::PresentationMode:
    return QStringLiteral( "presentation" );
  case WindowsQuietFacts::NotificationState::AcceptsNotifications:
    return QStringLiteral( "accepts" );
  case WindowsQuietFacts::NotificationState::QuietTime:
    return QStringLiteral( "quietTime" );
  case WindowsQuietFacts::NotificationState::App:
    return QStringLiteral( "app" );
  }
  return QStringLiteral( "unread" );
}

[[nodiscard]] QString focusProfileName( WindowsQuietFacts::FocusProfile profile )
{
  switch( profile )
  {
  case WindowsQuietFacts::FocusProfile::Unread:
    return QStringLiteral( "unread" );
  case WindowsQuietFacts::FocusProfile::Unrestricted:
    return QStringLiteral( "unrestricted" );
  case WindowsQuietFacts::FocusProfile::PriorityOnly:
    return QStringLiteral( "priorityOnly" );
  case WindowsQuietFacts::FocusProfile::AlarmsOnly:
    return QStringLiteral( "alarmsOnly" );
  case WindowsQuietFacts::FocusProfile::Unknown:
    return QStringLiteral( "unknown" );
  }
  return QStringLiteral( "unread" );
}

} // namespace

WindowsQuietFacts::FocusProfile WindowsQuietFacts::focusProfileFromId( const QString& profile_id )
{
  if( profile_id.endsWith( QLatin1String( ".unrestricted" ), Qt::CaseInsensitive ) )
    return FocusProfile::Unrestricted;
  if( profile_id.endsWith( QLatin1String( ".priorityonly" ), Qt::CaseInsensitive ) )
    return FocusProfile::PriorityOnly;
  if( profile_id.endsWith( QLatin1String( ".alarmsonly" ), Qt::CaseInsensitive ) )
    return FocusProfile::AlarmsOnly;
  return FocusProfile::Unknown;
}

QString WindowsQuietFacts::summary() const
{
  return QStringLiteral( "notification state %1, Focus profile %2%3, session %4" )
    .arg( notificationStateName( notificationState ), focusProfileName( activeProfile ) )
    .arg( allowedByProfile ? QStringLiteral( " (BeeBEEP allowed)" ) : QString() )
    .arg( sessionLocked ? QStringLiteral( "locked" ) : QStringLiteral( "unlocked" ) );
}
