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

#include "ChatWindowModels.h"
#include "ChatWindowServices.h"
#include "EmojiController.h"
#include "UserListModel.h"
#include "UserListSorting.h"

ChatWindowModels::ChatWindowModels( const ChatWindowServices& services )
  : m_messages( services.client ), m_pluginActions( services.client ), m_recipients( services.chats, services.users ),
    m_archiveEntries( services.client, services.archiveImages ), m_context( &services.context )
{
  prepareMessages( m_messages, services.thumbnails, services.emoji );
  prepareGroupCandidates( m_groupCandidates, services.users );
  m_archiveEntries.setVoicePlayer( &services.voicePlayer );

  m_context.setContextProperty( QStringLiteral( "chatMessageListModel" ), &m_messages );
  m_context.setContextProperty( QStringLiteral( "pluginActionsModel" ), &m_pluginActions );
  m_context.setContextProperty( QStringLiteral( "groupCandidateModel" ), &m_groupCandidates );
  m_context.setContextProperty( QStringLiteral( "recipientListModel" ), &m_recipients );
  m_context.setContextProperty( QStringLiteral( "chatArchiveEntryModel" ), &m_archiveEntries );
}

void ChatWindowModels::prepareMessages( ChatMessageListModel& messages, AttachmentThumbnailCache& thumbnails, EmojiController& emoji )
{
  messages.setAttachmentThumbnailCache( &thumbnails );
  messages.setEmojiCatalog( &emoji.catalog() );
  messages.setLargeEmoji( emoji.largeEmoji() );
  QObject::connect( &emoji, &EmojiController::largeEmojiChanged, &messages, &ChatMessageListModel::setLargeEmoji );
}

void ChatWindowModels::prepareGroupCandidates( PrefixFilterProxyModel& candidates, UserListModel& users )
{
  candidates.setSourceModel( &users );
  candidates.setRequiredRoleName( QStringLiteral( "isGroupCandidate" ) );
  candidates.setSortRoleNames( QStringList{ QStringLiteral( "isAddableToGroup" ) } + UserListSorting::byReachRoleNames() );
}
