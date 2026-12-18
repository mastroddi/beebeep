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

#include "KeepMessagesHold.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace
{
constexpr auto c_daySettingsKey = "Cleanup/KeepMessagesHeldDay";
constexpr auto c_choicesSettingsKey = "Cleanup/KeepMessagesHeldDayChoices";
constexpr int c_fromTheNextStart = -1;

const QLatin1String c_generalKey( "general" );
const QLatin1String c_chatsKey( "chats" );
}

void KeepMessagesHold::beginAfterRestore( QSettings& settings )
{
  KeepMessagesHold hold;
  hold.m_day = c_fromTheNextStart;
  hold.save( settings );
}

void KeepMessagesHold::load( const QSettings& settings )
{
  *this = KeepMessagesHold();
  const QVariant saved = settings.value( QLatin1String( c_daySettingsKey ) );
  if( !saved.isValid() )
    return;
  bool ok = false;
  const int day = saved.toInt( &ok );
  m_day = ok && day >= 0 ? day : c_fromTheNextStart; // not readable: a day more, never a message less
  if( !isActive() )
    return;

  const QJsonObject choices = QJsonDocument::fromJson( settings.value( QLatin1String( c_choicesSettingsKey ) ).toByteArray() ).object();
  m_generalRuleIsFree = choices.value( c_generalKey ).toBool();
  const QJsonObject chats = choices.value( c_chatsKey ).toObject();
  for( auto it = chats.constBegin(); it != chats.constEnd(); ++it )
  {
    if( const VNumber chat_id = it.key().toULongLong(); chat_id != ID_INVALID )
      m_mayDeleteByChatId.insert( chat_id, it.value().toBool() );
  }
}

void KeepMessagesHold::save( QSettings& settings ) const
{
  if( !isActive() )
  {
    settings.remove( QLatin1String( c_daySettingsKey ) );
    settings.remove( QLatin1String( c_choicesSettingsKey ) );
    return;
  }
  settings.setValue( QLatin1String( c_daySettingsKey ), m_day );
  if( !m_generalRuleIsFree && m_mayDeleteByChatId.isEmpty() )
  {
    settings.remove( QLatin1String( c_choicesSettingsKey ) );
    return;
  }
  QJsonObject chats;
  for( auto it = m_mayDeleteByChatId.constBegin(); it != m_mayDeleteByChatId.constEnd(); ++it )
    chats.insert( QString::number( it.key() ), it.value() );
  settings.setValue( QLatin1String( c_choicesSettingsKey ),
                     QJsonDocument( QJsonObject{ { c_generalKey, m_generalRuleIsFree }, { c_chatsKey, chats } } ).toJson( QJsonDocument::Compact ) );
}

bool KeepMessagesHold::noteToday( int active_day )
{
  if( !isActive() || m_day == active_day )
    return false;
  if( m_day == c_fromTheNextStart || m_day > active_day )
    m_day = active_day;
  else
    *this = KeepMessagesHold();
  return true;
}

bool KeepMessagesHold::mayAnyRuleDelete( int active_day ) const noexcept
{
  return m_day == 0 || ( m_day > 0 && active_day > m_day );
}

bool KeepMessagesHold::mayGeneralRuleDelete( int active_day ) const noexcept
{
  return mayAnyRuleDelete( active_day ) || m_generalRuleIsFree;
}

bool KeepMessagesHold::mayChatRuleDelete( VNumber chat_id, bool has_own_rule, int active_day ) const noexcept
{
  return mayAnyRuleDelete( active_day ) || isFree( chat_id, has_own_rule );
}

bool KeepMessagesHold::isFree( VNumber chat_id, bool has_own_rule ) const noexcept
{
  return m_mayDeleteByChatId.value( chat_id, !has_own_rule && m_generalRuleIsFree );
}

void KeepMessagesHold::noteGeneralChoice( bool is_free, const QList<VNumber>& chats_with_own_rule )
{
  if( !isActive() )
    return;
  m_generalRuleIsFree = is_free;
  m_mayDeleteByChatId.removeIf( [ &chats_with_own_rule ]( const std::pair<const VNumber&, bool&>& chat ) { return !chats_with_own_rule.contains( chat.first ); } );
}

void KeepMessagesHold::noteChatChoice( VNumber chat_id, bool is_free )
{
  if( isActive() )
    m_mayDeleteByChatId.insert( chat_id, is_free );
}

void KeepMessagesHold::noteChatsMerged( VNumber from_chat_id, bool from_had_own_rule, VNumber to_chat_id, bool to_had_own_rule )
{
  if( !isActive() )
    return;
  const bool is_free = isFree( from_chat_id, from_had_own_rule ) && isFree( to_chat_id, to_had_own_rule );
  m_mayDeleteByChatId.remove( from_chat_id );
  m_mayDeleteByChatId.insert( to_chat_id, is_free );
}
