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

#include "KeepMessagesStore.h"

#include "Log.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace
{
constexpr auto c_generalRuleSettingsKey = "Chat/KeepMessages";
constexpr auto c_chatRulesSettingsKey = "Chat/KeepMessagesByChat";

/** The rule of a saved word, with a warning for one not known. */
MessageRetention::Rule ruleOf( const QString& word )
{
  bool ok = false;
  const MessageRetention::Rule rule = MessageRetention::ruleFromWord( word, &ok );
  if( !ok )
    qCWarning( lcCore ) << "KeepMessagesStore: unknown rule" << word << "-- the messages are kept forever";
  return rule;
}
}

namespace KeepMessagesStore
{

MessageRetention::Rule loadGeneralRule( const QSettings& settings )
{
  const QString key = QLatin1String( c_generalRuleSettingsKey );
  return settings.contains( key ) ? ruleOf( settings.value( key ).toString() ) : MessageRetention::Rule::Forever;
}

void saveGeneralRule( QSettings& settings, MessageRetention::Rule rule )
{
  settings.setValue( QLatin1String( c_generalRuleSettingsKey ), MessageRetention::wordOf( rule ) );
}

QHash<VNumber, MessageRetention::Rule> loadChatRules( const QSettings& settings )
{
  QHash<VNumber, MessageRetention::Rule> rule_by_chat_id;
  const QJsonObject json_obj = QJsonDocument::fromJson( settings.value( QLatin1String( c_chatRulesSettingsKey ) ).toByteArray() ).object();
  for( auto it = json_obj.constBegin(); it != json_obj.constEnd(); ++it )
  {
    const VNumber chat_id = static_cast<VNumber>( it.key().toULongLong() );
    if( chat_id != ID_INVALID )
      rule_by_chat_id.insert( chat_id, ruleOf( it.value().toString() ) );
  }
  return rule_by_chat_id;
}

void saveChatRules( QSettings& settings, const QHash<VNumber, MessageRetention::Rule>& rule_by_chat_id )
{
  QJsonObject json_obj; // its keys are sorted: the same rules always write the same text
  for( auto it = rule_by_chat_id.constBegin(); it != rule_by_chat_id.constEnd(); ++it )
    json_obj.insert( QString::number( it.key() ), MessageRetention::wordOf( it.value() ) );
  settings.setValue( QLatin1String( c_chatRulesSettingsKey ), QJsonDocument( json_obj ).toJson( QJsonDocument::Compact ) );
}

} // namespace KeepMessagesStore
