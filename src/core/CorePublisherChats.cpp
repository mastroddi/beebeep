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


#include "CorePublisher.h"
#include "Core.h"
#include "CoreStateChats.h"
#include "Log.h"

void CorePublisher::trackChats()
{
  // Each of these may change one of the domain's containers: the domain is
  // copied again, whole, at the turn's end. A change no signal here tells
  // shows in the verify mode (verifyChats()).
  const auto changed = [ this ]() { noteDirty( Domain::Chats ); };
  connect( &m_core, &Core::savedDataLoaded, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatMessageAdded, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatMessageEdited, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatMessageDeleted, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatMessageReactionChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatMessagesMarkedRead, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::unreadCountChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::unreadMentionCountChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatMutedChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::keepMessagesRulesChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatArchivedChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatDraftChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::pinnedMessageChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::waitingMessagesChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::typingStateChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatSystemLineAdded, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatCleared, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatMessagesExpired, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatMerged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::chatMessageReceiptChanged, this, changed, Qt::DirectConnection ); // an acknowledgment empties copiesLeftBeforeStart()
  connect( &m_core, &Core::messageChangeConfigChanged, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::groupAcceptancePersistRequested, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::groupAcceptanceRemovalRequested, this, changed, Qt::DirectConnection );
  connect( &m_core, &Core::userRemoved, this, changed, Qt::DirectConnection ); // an erased user's chat is neither muted nor archived any more
}

void CorePublisher::rebuildChats( CoreState& state ) const
{
  state.m_chats = CoreStateChats::fromCore( m_core );
}

void CorePublisher::verifyChats( const CoreState& state ) const
{
  const QStringList differences = state.m_chats.differences( CoreStateChats::fromCore( m_core ) );
  if( !differences.isEmpty() )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "chats changed with no signal, the published copy differs from a whole rebuild:"
                        << qPrintable( differences.join( QStringLiteral( ", " ) ) );
}
