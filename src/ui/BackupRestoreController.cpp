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

#include "BackupRestoreController.h"
#include "CoreClient.h"
#include "Log.h"

#include <QLocale>

#include <algorithm>

namespace
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
constexpr bool c_isMobile = true;
#else
constexpr bool c_isMobile = false;
#endif
}

BackupRestoreController::BackupRestoreController( CoreClient& core_client, QObject* parent ) :
    QObject( parent ),
    m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "BackupRestoreController" ) );
}

QString BackupRestoreController::sentenceFor( BackupRestoreResult result, qint64 needed_bytes )
{
  switch( result )
  {
  case BackupRestoreResult::Done:
    break;
  case BackupRestoreResult::Damaged:
    return tr( "This file is damaged or is not a BeeBEEP backup." );
  case BackupRestoreResult::NewerBuild:
    return tr( "This backup was made by a newer version of BeeBEEP. Install the latest version to restore it." );
  case BackupRestoreResult::WrongPassword:
    return tr( "The password is not right." );
  case BackupRestoreResult::NotEnoughSpace:
    //: %1 is an amount of disk space, such as "3.2 GB".
    return tr( "There is not enough free space: %1 are needed." ).arg( QLocale().formattedDataSize( needed_bytes ) );
  case BackupRestoreResult::Failed:
  case BackupRestoreResult::FailedNothingMoved:
    return tr( "The backup could not be restored because of an unexpected error. Your data is as it was." );
  }
  return QString();
}

QString BackupRestoreController::heldMessagesSentence() const
{
  const CoreStateChats& chats = m_coreClient.state().chats();
  if( !chats.keepMessagesHoldBegan() )
    return QString();
  const auto deletes = []( MessageRetention::Rule rule ) { return MessageRetention::effectiveRule( rule, c_isMobile ) != MessageRetention::Rule::Forever; };
  if( chats.isKeepMessagesLocked() )
    return deletes( chats.keepMessagesRule() ) ? tr( "Your administrator has chosen to delete messages automatically: they will be deleted again from the next day you use BeeBEEP." ) : QString();
  const QHash<VNumber, MessageRetention::Rule>& chat_rules = chats.chatKeepMessagesRules();
  if( deletes( chats.keepMessagesRule() ) || std::any_of( chat_rules.cbegin(), chat_rules.cend(), deletes ) )
    //: Shown once after a restore. "Settings > Data" is the page's path, as its titles say it; "details" as in "View details".
    return tr( "The messages you chose to delete automatically will be deleted again from the next day you use BeeBEEP. To keep them, change the choice in Settings > Data or in the chat's details." );
  return QString();
}

void BackupRestoreController::setStartOutcome( BackupRestoreResult result, qint64 needed_bytes, bool undone )
{
  // A restore put back says so even when this start asked for none; one made, what its rules will delete.
  const QString notice = result != BackupRestoreResult::Done ? sentenceFor( result, needed_bytes )
                         : undone                            ? sentenceFor( BackupRestoreResult::Failed, 0 )
                                                             : heldMessagesSentence();
  if( notice == m_startNotice )
    return;
  m_startNotice = notice;
  if( result == BackupRestoreResult::Done && !undone )
    qCInfo( lcUi ) << qPrintable( objectName() ) << "says the messages go again from the next day of use: a backup was restored";
  emit startNoticeChanged();
}

void BackupRestoreController::restore( const QString& password )
{
  if( m_busy || !m_canTry )
    return;
  m_busy = true;
  m_sentence.clear();
  emit stateChanged();
  m_coreClient.restoreBackup( password, this, [ this ]( BackupRestoreResult result, qint64 needed_bytes ) { onAnswer( result, needed_bytes ); } );
}

void BackupRestoreController::onAnswer( BackupRestoreResult result, qint64 needed_bytes )
{
  m_busy = false;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the restore answered:" << int( result );
  if( result == BackupRestoreResult::Done || result == BackupRestoreResult::Failed )
  {
    // Made, or put back: the next start reads the folder afresh, and says so when it was put back.
    emit stateChanged();
    emit relaunchRequested();
    return;
  }
  m_canTry = result == BackupRestoreResult::WrongPassword;
  m_sentence = sentenceFor( result, needed_bytes );
  emit stateChanged();
}

void BackupRestoreController::cancel()
{
  if( m_busy )
    return; // a restore under way ends by itself, and starts BeeBEEP again
  emit relaunchRequested();
}

void BackupRestoreController::dismissStartNotice()
{
  if( m_startNotice.isEmpty() )
    return;
  m_startNotice.clear();
  emit startNoticeChanged();
}
