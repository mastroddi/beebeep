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


#include "MacUserNotifier.h"

MacUserNotifier::MacUserNotifier( UserNotificationCenterInterface& center, QObject* parent )
 : DesktopNotifier( parent ),
   m_center( center )
{
  setObjectName( QStringLiteral( "MacUserNotifier" ) );
  connect( &m_center, &UserNotificationCenterInterface::activated, this, &DesktopNotifier::clicked );
}

void MacUserNotifier::show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid )
{
  m_center.post( title, text, chat_id, message_uuid, systemSoundForNext() );
}

bool MacUserNotifier::playsItsOwnSound() const noexcept
{
  return false; // posted without a sound: BeeBEEP's beep is the one
}

bool MacUserNotifier::canPlaySystemSound() const noexcept
{
  return true; // UNNotificationSound's default, asked for in post()
}

bool MacUserNotifier::reachesThePerson()
{
  const UserNotificationCenterInterface::Authorization authorization = m_center.authorization();
  if( !isRead( authorization ) )
    return true; // not read yet: handed over, as before any answer
  return m_center.showsAlerts();
}

void MacUserNotifier::withdraw( const QUuid& message_uuid )
{
  m_center.remove( message_uuid );
}

void MacUserNotifier::withdrawChat( VNumber chat_id )
{
  m_center.removeChat( chat_id );
}

NotificationPermission::Status MacUserNotifier::permissionStatus( UserNotificationCenterInterface::Authorization authorization ) noexcept
{
  switch( authorization )
  {
  case UserNotificationCenterInterface::Authorization::NotDetermined:
    return NotificationPermission::Status::NotDetermined;
  case UserNotificationCenterInterface::Authorization::Denied:
    return NotificationPermission::Status::Denied;
  case UserNotificationCenterInterface::Authorization::Unknown:
  case UserNotificationCenterInterface::Authorization::Allowed:
    break;
  }
  return NotificationPermission::Status::Allowed;
}

bool MacUserNotifier::isRead( UserNotificationCenterInterface::Authorization authorization ) noexcept
{
  return authorization != UserNotificationCenterInterface::Authorization::Unknown;
}
