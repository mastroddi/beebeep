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


#include "AndroidNotifier.h"

#include "Log.h"
#include "NotificationShadeInterface.h"

#include <algorithm>

namespace
{

// The loose notices remembered for withdraw(): the newest, enough for the
// rings and reactions still on screen; an older one stays shown, it is
// only no longer taken back.
constexpr int c_maxNoticeIds = 64;

} // anonymous namespace

AndroidNotifier::AndroidNotifier( NotificationShadeInterface& shade, QObject* parent )
 : DesktopNotifier( parent ),
   m_shade( shade )
{
  setObjectName( QStringLiteral( "AndroidNotifier" ) );
  connect( &m_shade, &NotificationShadeInterface::tapped, this, &DesktopNotifier::clicked );
  connect( &m_shade, &NotificationShadeInterface::markAsReadTapped, this, &AndroidNotifier::markAsReadRequested );
}

void AndroidNotifier::show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid )
{
  // A notice with no id of its own (a plugin's) still needs one in the shade: it is never taken back.
  const QUuid notice_id = message_uuid.isNull() ? QUuid::createUuid() : message_uuid;
  if( !message_uuid.isNull() )
  {
    m_noticeIds.append( notice_id );
    if( m_noticeIds.size() > c_maxNoticeIds )
      m_noticeIds.removeFirst();
  }
  m_shade.postNotice( notice_id, title, text, chat_id, false );
}

void AndroidNotifier::showRing( const QString& title, const QString& text, VNumber chat_id, const QUuid& ring_id )
{
  m_noticeIds.append( ring_id );
  if( m_noticeIds.size() > c_maxNoticeIds )
    m_noticeIds.removeFirst();
  m_shade.postNotice( ring_id, title, text, chat_id, true );
}

void AndroidNotifier::showChatMessage( const ChatNotice& notice )
{
  QList<ChatNotice>& lines = m_linesByChat[ notice.chatId ];
  lines.append( notice );
  if( lines.size() > c_maxLinesPerChat )
    lines.removeFirst();
  m_countByChat[ notice.chatId ]++;
  m_shade.postChat( notice.chatId, lines, numberFor( notice.chatId ), notice.silent );
  updateSummary();
}

void AndroidNotifier::withdraw( const QUuid& message_uuid )
{
  if( m_noticeIds.removeOne( message_uuid ) )
    m_shade.cancelNotice( message_uuid );

  for( auto it = m_linesByChat.begin(); it != m_linesByChat.end(); ++it )
  {
    if( it->removeIf( [ &message_uuid ]( const ChatNotice& line ) { return line.messageUuid == message_uuid; } ) == 0 )
      continue;
    const VNumber chat_id = it.key();
    m_countByChat[ chat_id ]--;
    if( it->isEmpty() )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "takes back the notification of chat" << chat_id << ": its last line was deleted";
      m_linesByChat.erase( it );
      m_countByChat.remove( chat_id );
      m_shade.cancelChat( chat_id );
    }
    else
    {
      m_shade.postChat( chat_id, *it, numberFor( chat_id ), true ); // one line fewer: never a second alert
    }
    updateSummary();
    return; // a message is in one chat
  }
}

void AndroidNotifier::withdrawChat( VNumber chat_id )
{
  m_unreadByChat.remove( chat_id );
  if( m_linesByChat.remove( chat_id ) == 0 )
    return;
  m_countByChat.remove( chat_id );
  m_shade.cancelChat( chat_id );
  updateSummary();
}

void AndroidNotifier::setChatUnreadCount( VNumber chat_id, int unread_count )
{
  const int number_before = numberFor( chat_id );
  m_unreadByChat.insert( chat_id, unread_count );
  const auto lines = m_linesByChat.constFind( chat_id );
  if( lines == m_linesByChat.cend() || numberFor( chat_id ) == number_before )
    return;
  m_shade.postChat( chat_id, *lines, numberFor( chat_id ), true ); // only the badge's number changed: never a second alert
}

void AndroidNotifier::withdrawAll()
{
  m_linesByChat.clear();
  m_countByChat.clear();
  m_unreadByChat.clear();
  m_noticeIds.clear();
  m_summaryShown = false;
  m_shade.cancelAll();
}

void AndroidNotifier::updateSummary()
{
  if( m_linesByChat.size() >= 2 )
  {
    int message_count = 0;
    for( const int count : std::as_const( m_countByChat ) )
      message_count += count;
    m_shade.postSummary( tr( "%n message(s)", "the summary of a phone's chat notifications, from two chats on", message_count ) );
    m_summaryShown = true;
  }
  else if( m_summaryShown )
  {
    // Android takes a group's chats away with its summary: the one left is shown again, without a second alert.
    m_shade.cancelSummary();
    m_summaryShown = false;
    for( auto it = m_linesByChat.cbegin(); it != m_linesByChat.cend(); ++it )
      m_shade.postChat( it.key(), it.value(), numberFor( it.key() ), true );
  }
}

int AndroidNotifier::numberFor( VNumber chat_id ) const
{
  return std::max( m_unreadByChat.value( chat_id ), m_countByChat.value( chat_id ) );
}
