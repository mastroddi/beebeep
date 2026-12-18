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

#include "KeepMessagesController.h"
#include "CoreClient.h"
#include "Log.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
constexpr bool c_isMobile = true;
#else
constexpr bool c_isMobile = false;
#endif

const QLatin1String c_asInSettingsWord( "AsInSettings" );
}

KeepMessagesController::KeepMessagesController( CoreClient& core_client, QObject* parent )
 : QObject( parent ),
   m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "KeepMessagesController" ) );
  connect( &m_coreClient, &CoreClient::keepMessagesRulesChanged, this, &KeepMessagesController::rulesChanged );
  connect( &m_coreClient, &CoreClient::chatMerged, this, &KeepMessagesController::rulesChanged );
  connect( &m_coreClient, &CoreClient::dueMessagesCounted, this, &KeepMessagesController::onCounted );
}

bool KeepMessagesController::isLocked() const
{
  return m_coreClient.state().chats().isKeepMessagesLocked();
}

QString KeepMessagesController::rule() const
{
  return MessageRetention::wordOf( effectiveRuleOf( ID_INVALID ) );
}

int KeepMessagesController::chatsWithOwnRule() const
{
  return static_cast<int>( m_coreClient.state().chats().chatKeepMessagesRules().size() );
}

QStringList KeepMessagesController::choices() const
{
  QStringList words;
  for( const MessageRetention::Rule rule : { MessageRetention::Rule::Forever, MessageRetention::Rule::UntilClose, MessageRetention::Rule::OneMonth,
                                             MessageRetention::Rule::SixMonths, MessageRetention::Rule::OneYear } )
  {
    if( MessageRetention::effectiveRule( rule, c_isMobile ) == rule )
      words.append( MessageRetention::wordOf( rule ) );
  }
  return words;
}

QString KeepMessagesController::countingWord() const
{
  return m_pending.has_value() && !m_pending->requestId.isNull() ? m_pending->word : QString();
}

QObject* KeepMessagesController::countingAsker() const
{
  return m_pending.has_value() && !m_pending->requestId.isNull() ? m_pending->asker.data() : nullptr;
}

QString KeepMessagesController::choiceOf( VNumber chat_id ) const
{
  return m_coreClient.state().chats().chatKeepMessagesRules().contains( chat_id ) ? ruleOf( chat_id ) : QString( c_asInSettingsWord );
}

QString KeepMessagesController::ruleOf( VNumber chat_id ) const
{
  return MessageRetention::wordOf( effectiveRuleOf( chat_id ) );
}

bool KeepMessagesController::choose( QObject* asker, VNumber chat_id, const QString& word )
{
  if( isLocked() || m_pending.has_value() )
    return false;
  const bool as_in_settings = word == c_asInSettingsWord;
  if( as_in_settings ? chat_id == ID_INVALID : !choices().contains( word ) )
    return false;
  if( word == ( chat_id == ID_INVALID ? rule() : choiceOf( chat_id ) ) )
    return false;

  PendingChoice choice;
  choice.asker = asker;
  choice.chatId = chat_id;
  if( !as_in_settings )
    choice.rule = MessageRetention::ruleFromWord( word );
  choice.effective = choice.rule.value_or( effectiveRuleOf( ID_INVALID ) );
  choice.word = word;
  if( choice.effective == MessageRetention::Rule::Forever )
  {
    apply( chat_id, choice.rule ); // nothing goes: nothing to ask
    return true;
  }
  choice.requestId = m_coreClient.requestDueMessagesCount( chat_id, choice.effective );
  m_pending = choice;
  emit countingWordChanged();
  return true;
}

void KeepMessagesController::onCounted( const QUuid& request_id, qint64 count )
{
  if( !m_pending.has_value() || m_pending->requestId.isNull() || m_pending->requestId != request_id )
    return; // the console's, or one forgotten meanwhile
  m_pending->requestId = QUuid();
  const PendingChoice choice = *m_pending;
  if( count <= 0 )
    m_pending.reset();
  emit countingWordChanged();

  if( count < 0 )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "the messages could not be counted, the rule stays as it was";
    emit countFailed( choice.asker );
  }
  else if( count == 0 )
    apply( choice.chatId, choice.rule );
  else
    emit confirmationNeeded( choice.asker, MessageRetention::wordOf( choice.effective ), static_cast<int>( std::min<qint64>( count, std::numeric_limits<int>::max() ) ) );
}

void KeepMessagesController::confirm( QObject* asker )
{
  if( !m_pending.has_value() || m_pending->asker != asker || !m_pending->requestId.isNull() )
    return;
  const PendingChoice choice = *std::exchange( m_pending, std::nullopt );
  apply( choice.chatId, choice.rule );
}

void KeepMessagesController::cancel( QObject* asker )
{
  if( !m_pending.has_value() || m_pending->asker != asker )
    return;
  const bool was_counting = !m_pending->requestId.isNull();
  m_pending.reset();
  if( was_counting )
    emit countingWordChanged();
}

void KeepMessagesController::apply( VNumber chat_id, std::optional<MessageRetention::Rule> rule )
{
  if( chat_id != ID_INVALID )
    m_coreClient.setChatKeepMessagesRule( chat_id, rule );
  else if( rule.has_value() )
    m_coreClient.setKeepMessagesRule( *rule );
}

MessageRetention::Rule KeepMessagesController::effectiveRuleOf( VNumber chat_id ) const
{
  const CoreStateChats& chats = m_coreClient.state().chats();
  return MessageRetention::effectiveRule( chats.chatKeepMessagesRules().value( chat_id, chats.keepMessagesRule() ), c_isMobile );
}
