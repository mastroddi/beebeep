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

#include "Core.h"

#include "KeepMessagesStore.h"
#include "Log.h"

#include <QSettings>

namespace
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
constexpr bool c_isMobile = true;
#else
constexpr bool c_isMobile = false;
#endif

constexpr auto c_policyWordSettingsKey = "Cleanup/KeepMessagesPolicy";
constexpr auto c_policyDaySettingsKey = "Cleanup/KeepMessagesPolicyDay";
}

void Core::loadKeepMessagesRules( const QSettings& settings )
{
  m_keepMessagesRule = KeepMessagesStore::loadGeneralRule( settings );
  m_keepMessagesRuleByChatId = KeepMessagesStore::loadChatRules( settings );
  m_messageRetentionClock.load( settings, m_activeDayCalendar.lastCountedDate() );
  m_keepMessagesHold.load( settings );
}

void Core::noteKeepMessagesHeldDay()
{
  if( !m_keepMessagesHold.noteToday( m_activeDayCalendar.today() ) )
    return;
  saveKeepMessagesHold();
  m_keepMessagesHoldBegan = m_keepMessagesHold.isActive();
  if( m_keepMessagesHoldBegan )
    qCInfo( lcCore ) << qPrintable( objectName() ) << "a backup was restored: no message is deleted for its age before the next day of use";
}

void Core::saveKeepMessagesHold()
{
  if( QSettings* settings = writableSettings() )
    m_keepMessagesHold.save( *settings );
}

bool Core::isShorterKeepMessagesRule( MessageRetention::Rule rule, MessageRetention::Rule than )
{
  return MessageRetention::longerOf( rule, than, c_isMobile ) != rule;
}

void Core::setKeepMessagesPolicy( std::optional<MessageRetention::Rule> rule, const QString& warning )
{
  m_keepMessagesPolicy = rule;
  m_keepMessagesPolicyWarning = warning;
  m_keepMessagesPolicyReadDay = 0;
  if( !warning.isEmpty() )
    qCWarning( lcCore ) << qPrintable( objectName() ) << qPrintable( warning );
  if( rule.has_value() )
    qCInfo( lcCore ) << qPrintable( objectName() ) << "the messages are kept:" << MessageRetention::wordOf( *rule ) << "-- the administrator's beebeep.rc sets [Chat] KeepMessages";
  if( mp_settings != Q_NULLPTR )
    noteKeepMessagesPolicy(); // else initializeLocalUser() does, once it has counted the day
  emit keepMessagesRulesChanged();
}

void Core::noteKeepMessagesPolicy()
{
  QSettings* settings = writableSettings();
  if( !m_keepMessagesPolicy.has_value() )
  {
    if( settings != Q_NULLPTR )
    {
      settings->remove( QLatin1String( c_policyWordSettingsKey ) );
      settings->remove( QLatin1String( c_policyDaySettingsKey ) );
    }
    return;
  }

  const int today = m_activeDayCalendar.today();
  const QString word = MessageRetention::wordOf( *m_keepMessagesPolicy );
  const int read_day = mp_settings->value( QLatin1String( c_policyDaySettingsKey ) ).toInt();
  if( mp_settings->value( QLatin1String( c_policyWordSettingsKey ) ).toString() == word && read_day > 0 && read_day <= today )
  {
    m_keepMessagesPolicyReadDay = read_day;
    return;
  }
  m_keepMessagesPolicyReadDay = today;
  if( settings != Q_NULLPTR )
  {
    settings->setValue( QLatin1String( c_policyWordSettingsKey ), word );
    settings->setValue( QLatin1String( c_policyDaySettingsKey ), today );
  }
  qCInfo( lcCore ) << qPrintable( objectName() ) << "the administrator's rule is new here: it deletes nothing before the next day of use";
}

bool Core::mayKeepMessagesPolicyDelete( int today_active_day ) const noexcept
{
  return !m_keepMessagesPolicy.has_value() || ( m_keepMessagesPolicyReadDay > 0 && today_active_day > m_keepMessagesPolicyReadDay );
}

bool Core::noteDateForMessageRetention( const QDateTime& now )
{
  if( clockLooksWrong() )
    return false;
  if( m_messageRetentionClock.noteToday( now.toLocalTime().date() ) )
  {
    if( QSettings* settings = writableSettings() )
      m_messageRetentionClock.save( *settings );
    if( !m_messageRetentionClock.isTrusted() )
      qCInfo( lcCore ) << qPrintable( objectName() ) << "no message is old yet: the date must go forward on" << m_messageRetentionClock.datesStillNeeded() << "more day(s) of use";
  }
  return m_messageRetentionClock.isTrusted();
}

void Core::setKeepMessagesRule( MessageRetention::Rule rule, bool was_asked )
{
  if( isKeepMessagesLocked() || rule >= MessageRetention::Rule::NumRules || rule == m_keepMessagesRule )
    return;
  if( m_keepMessagesHold.isActive() )
  {
    m_keepMessagesHold.noteGeneralChoice( was_asked || isShorterKeepMessagesRule( rule, m_keepMessagesRule ), m_keepMessagesRuleByChatId.keys() );
    saveKeepMessagesHold();
  }
  m_keepMessagesRule = rule;
  if( QSettings* settings = writableSettings() )
    KeepMessagesStore::saveGeneralRule( *settings, rule );
  qCInfo( lcCore ) << qPrintable( objectName() ) << "the messages are kept:" << MessageRetention::wordOf( rule );
  emit keepMessagesRulesChanged();
  sweepDueMessages();
}

std::optional<MessageRetention::Rule> Core::chatKeepMessagesRule( VNumber chat_id ) const
{
  return isKeepMessagesLocked() ? std::nullopt : ownChatKeepMessagesRule( chat_id );
}

std::optional<MessageRetention::Rule> Core::ownChatKeepMessagesRule( VNumber chat_id ) const
{
  const auto it = m_keepMessagesRuleByChatId.constFind( chat_id );
  return it != m_keepMessagesRuleByChatId.constEnd() ? std::optional( it.value() ) : std::nullopt;
}

bool Core::storeChatKeepMessagesRule( VNumber chat_id, std::optional<MessageRetention::Rule> rule )
{
  if( chat_id == ID_INVALID || ownChatKeepMessagesRule( chat_id ) == rule || ( rule.has_value() && *rule >= MessageRetention::Rule::NumRules ) )
    return false;
  if( rule.has_value() )
    m_keepMessagesRuleByChatId.insert( chat_id, *rule );
  else
    m_keepMessagesRuleByChatId.remove( chat_id );
  if( QSettings* settings = writableSettings() )
    KeepMessagesStore::saveChatRules( *settings, m_keepMessagesRuleByChatId );
  qCInfo( lcCore ) << qPrintable( objectName() ) << "the messages of chat" << chat_id << "are kept:" << ( rule.has_value() ? MessageRetention::wordOf( *rule ) : QStringLiteral( "as in the settings" ) );
  emit keepMessagesRulesChanged();
  return true;
}

void Core::setChatKeepMessagesRule( VNumber chat_id, std::optional<MessageRetention::Rule> rule, bool was_asked )
{
  if( isKeepMessagesLocked() )
    return;
  const std::optional<MessageRetention::Rule> rule_before = ownChatKeepMessagesRule( chat_id );
  if( !storeChatKeepMessagesRule( chat_id, rule ) )
    return;
  if( m_keepMessagesHold.isActive() )
  {
    m_keepMessagesHold.noteChatChoice( chat_id, was_asked || isShorterKeepMessagesRule( rule.value_or( m_keepMessagesRule ), rule_before.value_or( m_keepMessagesRule ) ) );
    saveKeepMessagesHold();
  }
  sweepDueMessages();
}

void Core::mergeChatKeepMessagesRules( VNumber from_chat_id, VNumber to_chat_id )
{
  // Nobody is asked: the rule that keeps longer wins, or the messages of
  // one chat would go by the other's. The person's own rules, also under
  // the administrator's: they count again without it. No sweep: the rows have not moved yet.
  const MessageRetention::Rule kept = MessageRetention::longerOf( ownChatKeepMessagesRule( from_chat_id ).value_or( m_keepMessagesRule ),
                                                                  ownChatKeepMessagesRule( to_chat_id ).value_or( m_keepMessagesRule ), c_isMobile );
  if( m_keepMessagesHold.isActive() )
  {
    m_keepMessagesHold.noteChatsMerged( from_chat_id, ownChatKeepMessagesRule( from_chat_id ).has_value(), to_chat_id, ownChatKeepMessagesRule( to_chat_id ).has_value() );
    saveKeepMessagesHold();
  }
  static_cast<void>( storeChatKeepMessagesRule( from_chat_id, std::nullopt ) );
  static_cast<void>( storeChatKeepMessagesRule( to_chat_id, kept == m_keepMessagesRule ? std::nullopt : std::optional( kept ) ) );
}

MessageRetentionSweep Core::messageRetentionSweep( MessageRetention::Moment moment ) const
{
  return messageRetentionSweepAt( moment, m_clockGuard.nowUtc(), m_activeDayCalendar.today() );
}

MessageRetentionSweep Core::messageRetentionSweepAt( MessageRetention::Moment moment, const QDateTime& now, int today_active_day ) const
{
  const auto due_before = [ & ]( MessageRetention::Rule rule, bool may_delete )
  { return MessageRetention::dueBeforeMsecs( MessageRetention::effectiveRule( may_delete ? rule : MessageRetention::Rule::Forever, c_isMobile ), moment, now ); };
  MessageRetentionSweep sweep;
  if( isKeepMessagesLocked() )
    sweep.dueBeforeMsecs = due_before( keepMessagesRule(), m_keepMessagesHold.mayAnyRuleDelete( today_active_day ) && mayKeepMessagesPolicyDelete( today_active_day ) );
  else
  {
    sweep.dueBeforeMsecs = due_before( m_keepMessagesRule, m_keepMessagesHold.mayGeneralRuleDelete( today_active_day ) );
    const QList<VNumber> chats_apart = m_keepMessagesHold.chatsApart();
    for( const VNumber chat_id : chats_apart )
      sweep.dueBeforeMsecsByChatId.insert( chat_id, due_before( m_keepMessagesRule, m_keepMessagesHold.mayChatRuleDelete( chat_id, false, today_active_day ) ) );
    for( auto it = m_keepMessagesRuleByChatId.constBegin(); it != m_keepMessagesRuleByChatId.constEnd(); ++it )
      sweep.dueBeforeMsecsByChatId.insert( it.key(), due_before( it.value(), m_keepMessagesHold.mayChatRuleDelete( it.key(), true, today_active_day ) ) );
  }
  sweep.pinnedMessageUuids = QSet<QUuid>( m_pinnedMessageByChatId.cbegin(), m_pinnedMessageByChatId.cend() );
  sweep.nowMsecs = now.toMSecsSinceEpoch();
  sweep.todayActiveDay = today_active_day;
  sweep.pendingTermActiveDays = m_databaseConfig.queuedCopyMaxActiveDays;
  return sweep;
}

void Core::sweepDueMessages()
{
  m_dueMessagesSweepDaysLater.reset();
  startDueMessagesSweep();
}

void Core::runDueMessagesSweepForTest( int days_later )
{
  m_dueMessagesSweepDaysLater = std::max( 0, days_later );
  startDueMessagesSweep();
}

void Core::startDueMessagesSweep()
{
  ++m_dueMessagesSweepId; // one still running goes on no further: this one begins from the first chat, under the rules of now
  m_dueMessagesSwept = 0;
  static_cast<void>( requestDueMessagesBatch( MessageRetentionCursor() ) );
}

bool Core::requestDueMessagesBatch( const MessageRetentionCursor& from )
{
  // The date is looked at here, not only once an hour: a clock moved a
  // minute ago would make every message old. The rules and the pins are
  // those of now too.
  const QDateTime now = m_clockGuard.nowUtc();
  const int days_later = m_dueMessagesSweepDaysLater.value_or( 0 );
  if( !m_dueMessagesSweepDaysLater.has_value() && !noteDateForMessageRetention( now ) )
    return false;
  const MessageRetentionSweep sweep = messageRetentionSweepAt( MessageRetention::Moment::Running, now.addDays( days_later ), m_activeDayCalendar.today() + days_later );
  if( sweep.isEmpty() )
    return false;
  emit dueMessagesSweepRequested( m_dueMessagesSweepId, sweep, from, m_databaseConfig.keepMessagesBatchRows );
  return true;
}

void Core::onDueMessagesSwept( quint64 sweep_id, const MessageRetentionBatch& batch )
{
  // What went is told whoever asked: a sweep replaced meanwhile deleted it all the same.
  onTransfersRemoved( batch.transfers );

  for( auto it = batch.expired.constBegin(); it != batch.expired.constEnd(); ++it )
  {
    const VNumber chat_id = it.key();
    const QList<QUuid>& message_uuids = it.value();
    const QSet<QUuid> gone( message_uuids.cbegin(), message_uuids.cend() );
    for( const QUuid& message_uuid : message_uuids )
    {
      forgetMessageHere( message_uuid );
      m_pendingIncomingAttachmentChecks.remove( message_uuid );
    }
    onChatMessagesRemoved( chat_id, message_uuids );

    // Only when the last one known is among them: one added meanwhile is the last.
    if( const auto last_it = m_lastMessageByChatId.find( chat_id ); last_it != m_lastMessageByChatId.end() && gone.contains( last_it.value().messageUuid() ) )
    {
      const ChatMessage last = batch.lastMessages.value( chat_id );
      if( last.messageUuid().isNull() )
      {
        m_lastMessageByChatId.erase( last_it );
        m_chatIdsWithMessages.remove( chat_id );
      }
      else
        last_it.value() = last;
    }
    if( gone.contains( m_pinnedMessageByChatId.value( chat_id ) ) )
      unpinMessage( chat_id ); // pinned while its batch was on its way

    emit chatMessagesExpired( chat_id, message_uuids );
  }
  if( !batch.expired.isEmpty() )
    refreshWaitingMessages();

  if( sweep_id != m_dueMessagesSweepId )
  {
    emit dueMessagesSweepEnded(); // replaced: the new one may have nothing to delete
    return;
  }
  m_dueMessagesSwept += batch.expiredCount();
  if( batch.ok && !batch.isLast && requestDueMessagesBatch( batch.next ) )
    return;
  const bool is_complete = batch.ok && batch.isLast;
  if( m_dueMessagesSwept > 0 )
    emit dueMessagesSweepEnded();
  if( m_dueMessagesSwept > 0 || !is_complete )
    qCInfo( lcCore ) << qPrintable( objectName() ) << m_dueMessagesSwept << "message(s) past their time deleted here"
                     << ( is_complete ? "" : batch.ok ? "-- stopped, the date is not trusted" : "-- stopped by the database, the rest at the next new day" );
}

QUuid Core::requestDueMessagesCount( VNumber chat_id, MessageRetention::Rule rule, const QUuid& request_uuid )
{
  MessageRetentionSweep sweep = messageRetentionSweep( MessageRetention::Moment::Running );
  const MessageRetention::Rule effective_rule = MessageRetention::effectiveRule( rule, c_isMobile );
  const MessageRetention::Moment moment = effective_rule == MessageRetention::Rule::UntilClose ? MessageRetention::Moment::Closed : MessageRetention::Moment::Running;
  const qint64 due_before = MessageRetention::dueBeforeMsecs( effective_rule, moment, m_clockGuard.nowUtc() );
  if( chat_id != ID_INVALID )
  {
    sweep.onlyListedChats = true;
    sweep.dueBeforeMsecsByChatId = { { chat_id, due_before } };
  }
  else
  {
    sweep.dueBeforeMsecs = due_before;
    sweep.dueBeforeMsecsByChatId.clear();
    const QHash<VNumber, MessageRetention::Rule> chat_rules = chatKeepMessagesRules();
    for( auto it = chat_rules.constBegin(); it != chat_rules.constEnd(); ++it )
      sweep.dueBeforeMsecsByChatId.insert( it.key(), MessageRetention::c_nothingDue ); // the general rule never touches a chat with its own
  }
  const QUuid request_id = request_uuid.isNull() ? QUuid::createUuid() : request_uuid;
  emit dueMessagesCountRequested( request_id, sweep, m_databaseConfig.keepMessagesBatchRows );
  return request_id;
}
