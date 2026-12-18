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

#include "InChatNotice.h"
#include "Log.h"

InChatNotice::InChatNotice( QObject* parent, int shown_msecs )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "InChatNotice" ) );
  m_timer.setSingleShot( true );
  m_timer.setInterval( shown_msecs );
  connect( &m_timer, &QTimer::timeout, this, &InChatNotice::hide );
}

void InChatNotice::show( const ChatNotice& notice )
{
  if( notice.messageUuid.isNull() )
    return;
  m_chatId = notice.chatId;
  m_messageUuid = notice.messageUuid;
  m_text = lineFor( notice );
  m_timer.start();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "says a message of chat" << m_chatId << "inside the open one";
  emit changed();
  emit said( m_text );
}

void InChatNotice::withdrawChat( VNumber chat_id )
{
  if( isShown() && m_chatId == chat_id )
    hide();
}

void InChatNotice::withdraw( const QUuid& message_uuid )
{
  if( isShown() && m_messageUuid == message_uuid )
    hide();
}

void InChatNotice::open()
{
  if( !isShown() )
    return;
  const VNumber chat_id = m_chatId;
  const QUuid message_uuid = m_messageUuid;
  hide();
  emit openRequested( chat_id, message_uuid );
}

QString InChatNotice::lineFor( const ChatNotice& notice )
{
  QString who = notice.title;
  if( notice.title == notice.conversationTitle && notice.isGroupChat && !notice.senderName.isEmpty() )
    //: On top of an open chat, who wrote in another one that is a group: %1 is the group, %2 the person ("Sales - Laura").
    who = tr( "%1 - %2" ).arg( notice.conversationTitle, notice.senderName );
  //: On top of an open chat, a message of another one: %1 is who wrote ("Laura", "Sales - Laura"), %2 the message's text.
  return tr( "%1: %2" ).arg( who, notice.text.left( c_maxTextLength ).simplified() );
}

void InChatNotice::hide()
{
  m_timer.stop();
  m_chatId = ID_INVALID;
  m_messageUuid = QUuid();
  // The text stays until the next one: the line fades out with its words.
  emit changed();
}
