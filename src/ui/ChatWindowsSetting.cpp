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

#include "ChatWindowsSetting.h"
#include "Log.h"

#include <QSettings>

namespace
{
constexpr auto c_enabledKey = "ChatWindows/Enabled";
constexpr auto c_everyChatKey = "ChatWindows/EveryChat";
constexpr auto c_restoreLayoutKey = "ChatWindows/RestoreLayout";
} // anonymous namespace

ChatWindowsSetting::ChatWindowsSetting( QSettings& settings, std::optional<bool> rc_enabled, std::optional<bool> rc_every_chat, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_rcEnabled( rc_enabled ),
   m_rcEveryChat( rc_every_chat ),
   m_enabled( settings.value( QLatin1String( c_enabledKey ), false ).toBool() ),
   m_everyChat( settings.value( QLatin1String( c_everyChatKey ), false ).toBool() ),
   m_restoresLayout( settings.value( QLatin1String( c_restoreLayoutKey ), true ).toBool() )
{
  setObjectName( QStringLiteral( "ChatWindowsSetting" ) );
}

void ChatWindowsSetting::setEnabled( bool enabled )
{
  if( isEnabledLocked() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses to change whether a chat may have its own window: the administrator sets it";
    return;
  }
  if( enabled == m_enabled )
    return;

  m_enabled = enabled;
  m_settings.setValue( QLatin1String( c_enabledKey ), enabled );
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( enabled ? "lets a chat have its own window" : "keeps every chat in the main window" );
  emit enabledChanged();
}

void ChatWindowsSetting::setEveryChat( bool every_chat )
{
  if( isEveryChatLocked() )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "refuses to change whether every chat opens in its own window: the administrator sets it";
    return;
  }
  if( every_chat == m_everyChat )
    return;

  m_everyChat = every_chat;
  m_settings.setValue( QLatin1String( c_everyChatKey ), every_chat );
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( every_chat ? "opens every chat in its own window" : "opens a chat in the main window" );
  emit everyChatChanged();
}

void ChatWindowsSetting::setRestoresLayout( bool restores_layout )
{
  if( restores_layout == m_restoresLayout )
    return;

  m_restoresLayout = restores_layout;
  m_settings.setValue( QLatin1String( c_restoreLayoutKey ), restores_layout );
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( restores_layout ? "remembers the detached chats" : "remembers no detached chat" );
  emit restoresLayoutChanged();
}
