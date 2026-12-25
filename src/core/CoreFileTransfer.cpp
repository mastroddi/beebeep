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

/**
 * @file CoreFileTransfer.cpp
 * @brief Core member implementations for offering a local file as a chat attachment.
 *
 * Split out like CoreChat.cpp/CoreUser.cpp/CoreGroup.cpp/CoreConnection.cpp
 * (see CoreChat.cpp's own file comment) -- same single Core class, same
 * Core.h, no behavior change to anything outside this new feature.
 */

#include "Core.h"
#include "FrameLimits.h"
#include "ChatMessagePayload.h"
#include "DiskSpace.h"
#include "DownloadOriginMark.h"
#include "FileChunkAckPayload.h"
#include "FileChunkPayload.h"
#include "FileMimeType.h"
#include "FileTransferControlPayload.h"
#include "FileTransferDestination.h"
#include "FileTransferPolicyWords.h"
#include "FileTransferPreparationWords.h"
#include "FileTransferPreparer.h"
#include "SmartAutoAccept.h"
#include "SmartForwardSource.h"
#include "SavedFileIdentity.h"
#include "HandedFutureWatcher.h"
#include "FileTransferRequestPayload.h"
#include "LinkCapability.h"
#include "Log.h"
#include "LogText.h"
#include "SignInFolders.h"
#include "SmartVoiceNoteRate.h"
#include "WindowsDroppedEnding.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QMimeDatabase>
#include <QMimeType>
#include <QStandardPaths>
#include <QTimer>
#include <QtConcurrent/QtConcurrent>

#include <algorithm>
#include <limits>

namespace
{
/** How many unanswered FileTransferRequests are kept per user while its key change waits for the person (Core::m_requestsHeldForKeyChange). */
constexpr int c_maxRequestsHeldForKeyChange = 32;

// Chunk streaming tunables.
constexpr auto c_chunkSizeSettingsKey = "FileTransfer/ChunkSize";
constexpr qint64 c_defaultChunkSize = 64 * 1024; // 64 KiB
constexpr qint64 c_minChunkSize = 1024; // and FrameLimits::c_maxFileChunkBytes at the top -- see Core::fileTransferChunkSize()
constexpr auto c_windowSizeSettingsKey = "FileTransfer/WindowSize";
// 64 chunks * 64 KiB = 4 MiB in flight. The window refills on every ack (see
// pumpSendTransfer()'s own doc comment), and 4 MiB gives comfortable headroom
// over any realistic cross-thread ack round trip on a LAN without ballooning
// per-transfer memory.
constexpr int c_defaultWindowSize = 64;
constexpr auto c_bytesPerTickSettingsKey = "FileTransfer/BytesPerTick";
// 4 MiB, shared across every active transfer this tick -- a periodic
// backstop/fairness budget (catch-up after reconnect, many simultaneous
// transfers), not a steady-state throughput limiter: pumpSendTransfer()
// refills a transfer's own window immediately on each ack.
constexpr qint64 c_defaultBytesPerTick = 4 * 1024 * 1024;
constexpr auto c_checkpointIntervalSettingsKey = "FileTransfer/CheckpointInterval";
constexpr int c_defaultCheckpointInterval = 32; // chunks between persisted checkpoints
// How old a completed download may be and still have its final ack sent again
// at a connection (Core::resendFinalFileChunkAcksTo()): the sender's row may
// wait Paused for it across days of a laptop closed. Counted by the database
// on the clock that stamped the row.
constexpr auto c_finalAckResendDaysSettingsKey = "FileTransfer/FinalAckResendDays";
constexpr int c_defaultFinalAckResendDays = 7;
// How many sends this run remembers ended, completed or canceled
// (Core::m_endedSendKeys): a key forgotten costs one row read, never a wrong answer.
constexpr auto c_endedSendsRememberedSettingsKey = "FileTransfer/EndedSendsRemembered";
constexpr int c_defaultEndedSendsRemembered = 1024;
constexpr int c_maxRememberedSameFileAnswers = 64;  ///< Enough for every action under way; past it they are forgotten together.

// Completion and integrity: see
// Core::fileTransferDestinationFolderPath()'s own doc comment.
constexpr auto c_destinationFolderSettingsKey = "FileTransfer/DestinationFolder";
constexpr auto c_receivedFilesFolderName = "file_transfer_received"; // dataFolderPath()-rooted fallback, used only when mp_settings is null (a bare Core in a unit test)

// Concurrency and queueing: see Core::hasFreeFileTransferSlot()'s own
// doc comment.
constexpr auto c_maxConcurrentSettingsKey = "FileTransfer/MaxConcurrent";
constexpr int c_defaultMaxConcurrentFileTransfers = 3;

// Offer expiry: see Core::sweepExpiredFileTransferOffers()'s own doc comment.
constexpr auto c_offerTtlDaysSettingsKey = "FileTransfer/OfferTtlDays";
constexpr int c_defaultOfferTtlDays = 7;

/** True when a file can be created in folder_path: made if missing, then a new file made and removed under probe_path. */
bool canCreateFileIn( const QString& folder_path, const QString& probe_path )
{
  if( !QDir().mkpath( folder_path ) )
    return false;
  QFile probe( probe_path );
  if( !probe.open( QIODevice::WriteOnly | QIODevice::NewOnly ) )
    return false;
  probe.close();
  return probe.remove();
}

}

qint64 Core::fileTransferChunkSize() const
{
  const qint64 configured = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_chunkSizeSettingsKey ), c_defaultChunkSize ).toLongLong() : c_defaultChunkSize;
  return std::clamp( configured, c_minChunkSize, FrameLimits::c_maxFileChunkBytes );
}

QString Core::dataFolderPath() const
{
  return ( mp_settings != Q_NULLPTR )
    ? QFileInfo( mp_settings->fileName() ).absolutePath()
    : QDir::tempPath(); // a bare Core in a unit test has no settings file -- see mp_settings's own doc comment for this established fallback shape
}

void Core::registerLogFolders() const
{
  LogText::setFolder( LogText::Folder::Data, dataFolderPath() );
  LogText::setFolder( LogText::Folder::Downloads, fileTransferDestinationFolderPath() );
}

QString Core::settingsFilePath() const
{
  return ( mp_settings != Q_NULLPTR ) ? QFileInfo( mp_settings->fileName() ).absoluteFilePath() : QString();
}

void Core::setFreeSpaceCheckForTest( const std::function<bool( const QString&, qint64 )>& check )
{
  m_freeSpaceCheck = check;
}

QString Core::receiveFolderPath( const FileTransferRecord& record ) const
{
  return record.isVoiceMessage() ? dataFolderPath() : fileTransferDestinationFolderPath();
}

bool Core::hasRoomToReceive( const QString& folder_path, FileSizeType file_size ) const
{
  const qint64 minimum_free_bytes = file_size + DiskSpace::c_minimumFreeBytes;
  return m_freeSpaceCheck ? m_freeSpaceCheck( folder_path, minimum_free_bytes ) : DiskSpace::hasEnoughFreeSpace( folder_path, minimum_free_bytes );
}

void Core::failReceiveSave( FileTransferRecord record, const QString& folder_path, const char* why )
{
  qCWarning( lcCore ) << qPrintable( objectName() ) << "download" << record.messageId << "cannot be written in" << qPrintable( LogText::path( folder_path ) ) << "--" << why;
  record.state = FileTransferState::Failed;
  record.localPath.clear();
  record.bytesCheckpoint = 0;
  record.updatedAt = m_clockGuard.nowUtc();
  emit fileTransferRecordChanged( record );
  if( !record.isVoiceMessage() )
    emit fileTransferSaveFailed( record.messageId, record.peerUuid, folder_path ); // a voice note's folder is not the person's to choose
  emit fileTransferStateChanged( record.messageId, record.peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
}

QString Core::downloadFolder() const
{
  return fileTransferDestinationFolderPath();
}

bool Core::isDownloadFolderDefault() const
{
  return mp_settings == Q_NULLPTR || mp_settings->value( QLatin1String( c_destinationFolderSettingsKey ), QString() ).toString().isEmpty();
}

bool Core::setDownloadFolder( const QString& folder_path )
{
  if( mp_settings == Q_NULLPTR )
    return false;

  const QString chosen = folder_path.trimmed().isEmpty() ? QString() : QDir::cleanPath( folder_path.trimmed() );
  if( !chosen.isEmpty() && SignInFolders::contains( chosen, SignInFolders::forThisSystem() ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refused" << qPrintable( LogText::path( chosen ) )
                        << "as the download folder -- the system runs what it holds at sign-in";
    return false;
  }
  if( chosen == mp_settings->value( QLatin1String( c_destinationFolderSettingsKey ), QString() ).toString() )
    return false;

  if( chosen.isEmpty() )
    mp_settings->remove( QLatin1String( c_destinationFolderSettingsKey ) );
  else
    mp_settings->setValue( QLatin1String( c_destinationFolderSettingsKey ), chosen );
  registerLogFolders();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "received files now go to" << qPrintable( LogText::path( fileTransferDestinationFolderPath() ) )
                     << ( chosen.isEmpty() ? "(the platform default)" : "" );
  emit downloadFolderChanged();
  return true;
}

QString Core::fileTransferDestinationFolderPath() const
{
  if( mp_settings != Q_NULLPTR )
  {
    const QString configured = mp_settings->value( QLatin1String( c_destinationFolderSettingsKey ), QString() ).toString();
    // A value saved before the rule, or written into the file by hand, is judged again: the platform's folder instead.
    if( !configured.isEmpty() && !SignInFolders::contains( configured, SignInFolders::forThisSystem() ) )
      return configured;
    if( !configured.isEmpty() )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "does not save received files in" << qPrintable( LogText::path( configured ) )
                          << "-- the system runs what it holds at sign-in; the platform's folder instead";
  }
  else
  {
    // A bare Core in a unit test never touches the real, shared, per-machine
    // Downloads folder -- same reasoning as dataFolderPath()'s own no-settings
    // fallback.
    return dataFolderPath() + QLatin1Char( '/' ) + QLatin1String( c_receivedFilesFolderName );
  }

#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  // No native gallery bridge yet -- every attachment lands in the app's
  // own sandboxed documents area, reachable from the system Files app on
  // iOS via UIFileSharingEnabled/LSSupportsOpeningDocumentsInPlace.
  const QString platform_default = QStandardPaths::writableLocation( QStandardPaths::DocumentsLocation );
#else
  const QString platform_default = QStandardPaths::writableLocation( QStandardPaths::DownloadLocation );
#endif

  if( !platform_default.isEmpty() )
    return platform_default;

  qCWarning( lcCore ) << qPrintable( objectName() ) << "QStandardPaths reported no writable location for received files -- falling back under its own data folder";
  return dataFolderPath() + QLatin1Char( '/' ) + QLatin1String( c_receivedFilesFolderName );
}

int Core::maxConcurrentFileTransfers() const
{
  return ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_maxConcurrentSettingsKey ), c_defaultMaxConcurrentFileTransfers ).toInt()
    : c_defaultMaxConcurrentFileTransfers;
}

bool Core::hasFreeFileTransferSlot() const
{
  return ( m_activeSendTransfers.size() + m_activeReceiveTransfers.size() ) < maxConcurrentFileTransfers();
}

bool Core::hasFreeReceiveSlotFor( VNumber peer_id ) const
{
  if( !hasFreeFileTransferSlot() )
    return false;
  // **Deliberately one slot always left to the others**: a peer's downloads hold at most all but one, so one sender
  // that answers nothing (voice notes come without a tap, from anyone) can never stop every other transfer.
  const int per_peer = std::max( 1, maxConcurrentFileTransfers() - 1 );
  int held = 0;
  for( const ActiveReceiveTransfer& transfer : std::as_const( m_activeReceiveTransfers ) )
  {
    if( transfer.peerId == peer_id )
      ++held;
  }
  return held < per_peer;
}

void Core::enqueueFileTransferActivation( const PeerTransferKey& key, VNumber peer_id,
                                           FileTransferRecord::Direction direction, const QString& local_path_to_delete_on_cancel,
                                           std::function<void()> activate )
{
  if( !m_queuedFileTransferActivations.contains( key ) )
    m_queuedFileTransferOrder.append( key );

  m_queuedFileTransferActivations.insert( key,
    QueuedFileTransferActivation{ peer_id, direction, local_path_to_delete_on_cancel, std::move( activate ) } );
}

bool Core::takeQueuedFileTransferActivation( const PeerTransferKey& key, QueuedFileTransferActivation& out )
{
  const auto it = m_queuedFileTransferActivations.find( key );
  if( it == m_queuedFileTransferActivations.end() )
    return false;

  out = it.value();
  m_queuedFileTransferActivations.erase( it );
  m_queuedFileTransferOrder.removeOne( key );
  return true;
}

void Core::promoteQueuedFileTransferIfSlotFree()
{
  if( m_queuedFileTransferOrder.isEmpty() || !hasFreeFileTransferSlot() )
    return;

  // The first in order that may start: a download from a peer already holding its share waits, the next goes.
  auto it = m_queuedFileTransferActivations.end();
  PeerTransferKey key;
  for( qsizetype index = 0; index < m_queuedFileTransferOrder.size(); )
  {
    const PeerTransferKey candidate = m_queuedFileTransferOrder.at( index );
    const auto candidate_it = m_queuedFileTransferActivations.find( candidate );
    if( candidate_it == m_queuedFileTransferActivations.end() )
    {
      m_queuedFileTransferOrder.removeAt( index ); // canceled/paused out of the queue since it was ordered
      continue;
    }
    if( candidate_it.value().direction == FileTransferRecord::Direction::Receive && !hasFreeReceiveSlotFor( candidate_it.value().peerId ) )
    {
      ++index;
      continue;
    }
    m_queuedFileTransferOrder.removeAt( index );
    it = candidate_it;
    key = candidate;
    break;
  }
  if( it == m_queuedFileTransferActivations.end() )
    return;

  const std::function<void()> activate = it.value().activate;
  m_queuedFileTransferActivations.erase( it );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "promoting queued file transfer" << key.first << "for peer" << key.second << "-- a concurrency slot is free";
  activate();
}

Core::PeerTransferKey Core::resolveSendTransferKey( const QUuid& message_id, const QUuid& peer_uuid ) const
{
  if( !peer_uuid.isNull() )
    return PeerTransferKey( message_id, peer_uuid );

  // A Send-side message_id can legitimately have more than one candidate
  // (one per group recipient) -- gathered across every map a Send-side
  // session can currently be in (active, paused, queued) so ambiguity is
  // detected against the *whole* picture, not just one map at a time.
  QSet<QUuid> send_candidates;
  for( auto it = m_activeSendTransfers.constBegin(); it != m_activeSendTransfers.constEnd(); ++it )
    if( it.key().first == message_id )
      send_candidates.insert( it.key().second );

  for( auto it = m_pausedFileTransferKeys.constBegin(); it != m_pausedFileTransferKeys.constEnd(); ++it )
    if( it.key().first == message_id && it.value() == FileTransferRecord::Direction::Send )
      send_candidates.insert( it.key().second );

  for( auto it = m_queuedFileTransferActivations.constBegin(); it != m_queuedFileTransferActivations.constEnd(); ++it )
    if( it.key().first == message_id && it.value().direction == FileTransferRecord::Direction::Send )
      send_candidates.insert( it.key().second );

  if( send_candidates.size() == 1 )
    return PeerTransferKey( message_id, *send_candidates.constBegin() );

  if( !send_candidates.isEmpty() )
    return PeerTransferKey(); // more than one Send-side recipient -- caller must pass peer_uuid explicitly

  // No Send-side candidate at all: a *Receive*-side entry parked in
  // m_pausedFileTransferKeys/the queue (m_activeReceiveTransfers itself is
  // checked directly by the caller, not through this method -- it never
  // needs resolving, being messageId-keyed already) is never ambiguous --
  // a single installation only ever holds one, so it can always be
  // resolved without an explicit peer_uuid, unlike the Send-side case above.
  for( auto it = m_pausedFileTransferKeys.constBegin(); it != m_pausedFileTransferKeys.constEnd(); ++it )
    if( it.key().first == message_id && it.value() == FileTransferRecord::Direction::Receive )
      return it.key();

  for( auto it = m_queuedFileTransferActivations.constBegin(); it != m_queuedFileTransferActivations.constEnd(); ++it )
    if( it.key().first == message_id && it.value().direction == FileTransferRecord::Direction::Receive )
      return it.key();

  return PeerTransferKey(); // not tracked anywhere
}

void Core::setFileTransferPolicy( const FileTransferPolicy& policy )
{
  m_fileTransferPolicy = policy;
  if( policy.restricted )
    qCInfo( lcCore ) << qPrintable( objectName() ) << "file transfer allows only these types:"
                     << qPrintable( ( policy.extensions.join( QStringLiteral( ", " ) ).toUpper() + ( policy.allowsNoExtension ? QStringLiteral( " and files without an extension" ) : QString() ) ).trimmed() );
}

QUuid Core::sendFile( VNumber chat_id, const QString& local_path, bool reduced_for_bluetooth, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id )
{
  return offerFileAttachment( chat_id, local_path, false, 0, QByteArray(), reduced_for_bluetooth, forwarded_from, action_id );
}

SmartAttachmentQuality::Verdict Core::attachmentQualityFor( VNumber chat_id, const QString& local_path, const QStringList& readable_mime_types, bool animated,
                                                           bool converts_unreadable ) const
{
  SmartAttachmentQuality::Facts facts;
  const User peer = ( chat_id == ID_LOCAL_USER || chat_id == ID_DEFAULT_CHAT ) ? User() : m_userManager.findUser( chat_id );
  facts.privateChat = peer.isValid();
  facts.peerOverBluetooth = facts.privateChat && isOverBluetooth( chat_id );
  facts.peerShowsReducedPhotos = facts.privateChat && ( peer.preferences().linkCapabilities() & static_cast<quint32>( LinkCapability::ReducedPhotos ) ) != 0;
  const QFileInfo file_info( local_path );
  if( file_info.isFile() )
  {
    facts.fileSize = file_info.size();
    facts.mimeType = FileMimeType::nameOf( file_info );
  }
  facts.readableMimeTypes = readable_mime_types;
  facts.animated = animated;
  facts.convertsUnreadable = converts_unreadable;
  if( facts.privateChat )
    facts.recipientsReadableMimeTypes.append( peer.preferences().readableImageTypes() );
  else if( const Group group = m_groupManager.findGroup( chat_id ); group.isValid() )
  {
    for( VNumber member_id : group.usersId() )
    {
      if( member_id != ID_LOCAL_USER )
        facts.recipientsReadableMimeTypes.append( m_userManager.findUser( member_id ).preferences().readableImageTypes() ); // one never met: unknown
    }
  }

  const SmartAttachmentQuality::Verdict verdict = SmartAttachmentQuality::decide( facts, m_meshConfig );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "attachment quality for" << qPrintable( LogText::file( QUuid(), file_info.fileName() ) ) << "(" << facts.fileSize << "bytes," << facts.mimeType
                    << ") to chat id" << chat_id << ":" << qPrintable( SmartAttachmentQuality::reasonName( verdict.reason ) );
  return verdict;
}

int Core::voiceNoteBitrateFor( VNumber chat_id, int configured_bitrate_bps ) const
{
  SmartVoiceNoteRate::Facts facts;
  facts.configuredBitrateBps = configured_bitrate_bps;
  if( const Group group = m_groupManager.findGroup( chat_id ); group.isValid() )
  {
    for( VNumber member_id : group.usersId() )
    {
      if( member_id != ID_LOCAL_USER && isOverBluetooth( member_id ) )
        facts.recipientOverBluetooth = true;
    }
  }
  else if( chat_id != ID_LOCAL_USER && chat_id != ID_DEFAULT_CHAT )
  {
    facts.recipientOverBluetooth = isOverBluetooth( chat_id );
  }
  const int bitrate_bps = SmartVoiceNoteRate::decide( facts, m_meshConfig );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "a voice note to chat id" << chat_id << "is recorded at" << bitrate_bps << "bit/s"
                    << ( facts.recipientOverBluetooth ? "(a recipient over Bluetooth only)" : "" );
  return bitrate_bps;
}

QUuid Core::sendVoiceMessage( VNumber chat_id, const QString& local_path, qint64 duration_ms, const QByteArray& waveform )
{
  const QFileInfo file_info( local_path );
  if( !file_info.isFile() || !file_info.isReadable() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to offer unreadable voice message:" << qPrintable( LogText::path( local_path ) );
    return QUuid(); // our own recording: its failure is said where it is made
  }
  return offerCreatedAttachment( chat_id, file_info.fileName(), QByteArray(), local_path, VaultKind::Voice, duration_ms, waveform, false, std::nullopt, QUuid(), QString() );
}

QUuid Core::sendCreatedFile( VNumber chat_id, const QString& file_name, const QByteArray& bytes, VaultKind kind, qint64 duration_ms, const QByteArray& waveform,
                             bool reduced_for_bluetooth, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id, const QString& original_path )
{
  if( bytes.isEmpty() )
  {
    // Whatever should have been made could not be (a recording that would not read): said, never dropped in silence.
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to offer" << qPrintable( LogText::file( QUuid(), file_name ) ) << "-- no bytes";
    emit fileTransferError( QUuid(), chat_id, kind == VaultKind::Voice ? FileTransferPreparationWords::voiceMessageNotSent()
                                                                       : FileTransferPreparationWords::reasonFor( FileTransferPreparationResult::Failure::Unreadable, file_name ) );
    return QUuid();
  }
  const bool made_of_an_original = kind == VaultKind::Reduced || kind == VaultKind::Converted;
  return offerCreatedAttachment( chat_id, file_name, bytes, QString(), kind, duration_ms, waveform, reduced_for_bluetooth, forwarded_from, action_id,
                                 made_of_an_original ? original_path : QString() );
}

QUuid Core::offerCreatedAttachment( VNumber chat_id, const QString& file_name, const QByteArray& bytes, const QString& local_path, VaultKind kind, qint64 duration_ms,
                                   const QByteArray& waveform, bool reduced_for_bluetooth, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id,
                                   const QString& original_path )
{
  const bool is_voice_message = kind == VaultKind::Voice;
  if( !isKnownVaultKind( kind ) )
    return QUuid();
  if( is_voice_message && !mayRecordVoiceMessages() )
  {
    qCInfo( lcCore ) << qPrintable( objectName() ) << "refusing to send a voice note -- the administrator's beebeep.rc sets [Chat] VoiceMessages=false";
    emit fileTransferError( QUuid(), chat_id, FileTransferPreparationWords::voiceMessageNotSent() );
    return QUuid();
  }

  QUuid group_uuid;
  VNumberSet recipients;
  if( !resolveAttachmentRecipients( chat_id, is_voice_message, &group_uuid, &recipients ) )
    return QUuid();

  // The administrator's file types: every file a person sends, a voice note excepted (its file is our own recording).
  const QString offered_name = forwarded_from && !forwarded_from->fileName.isEmpty() ? forwarded_from->fileName : file_name;
  if( !is_voice_message && !m_fileTransferPolicy.allows( offered_name ) )
  {
    qCInfo( lcCore ) << qPrintable( objectName() ) << "refusing to offer" << qPrintable( LogText::file( QUuid(), offered_name ) ) << "-- not a file type the administrator's beebeep.rc allows";
    emit fileTransferError( QUuid(), chat_id, FileTransferPolicyWords::refusedHere( offered_name ) );
    return QUuid();
  }

  const QUuid message_id = QUuid::createUuid();
  const QString mime_type = forwarded_from && !forwarded_from->mimeType.isEmpty() ? forwarded_from->mimeType
                                                                                  : QMimeDatabase().mimeTypeForFile( offered_name, QMimeDatabase::MatchExtension ).name();

  // Its place in the chat's queue is taken now, as a file's is before its hashing.
  m_queuedFileOffersByChat[ chat_id ].append( QueuedFileOffer{ message_id, std::nullopt } );

  PendingCreatedFile pending;
  pending.chatId = chat_id;
  pending.groupUuid = group_uuid;
  pending.recipients = recipients;
  pending.fileName = offered_name;
  pending.mimeType = mime_type;
  pending.durationMs = is_voice_message ? duration_ms : 0;
  pending.waveform = is_voice_message ? waveform : QByteArray();
  pending.reducedForBluetooth = reduced_for_bluetooth;
  pending.forwardedFrom = forwarded_from;
  pending.actionId = action_id;
  pending.originalPath = original_path;

  // Read (a named recording) and hashed off this thread; the bytes go on to the vault with their hash.
  using Hashed = std::pair<FileTransferPreparationResult, QByteArray>;
  auto* watcher = new HandedFutureWatcher<Hashed>( this );
  connect( watcher, &QFutureWatcher<Hashed>::finished, this, [ this, watcher, message_id, kind, pending ]() mutable
  {
    watcher->handed().acquire();
    auto [ result, hashed_bytes ] = watcher->result();
    watcher->deleteLater();
    result.vaultKind = kind;
    result.sourcePath = pending.originalPath; // a reduced or converted picture's original: opened, never served
    pending.preparation = result;
    if( !result.ok )
    {
      finishSendingFile( message_id, pending.chatId, pending.groupUuid, pending.recipients, pending.fileName, pending.mimeType, result, kind == VaultKind::Voice,
                         pending.durationMs, pending.waveform, pending.reducedForBluetooth, pending.forwardedFrom, pending.actionId );
      return;
    }
    m_pendingCreatedFiles.insert( message_id, pending );
    emit createdFileVaultStoreRequested( message_id, result.contentHash, hashed_bytes, kind );
  } );

  using Promise = QPromise<Hashed>;
  watcher->setFuture( QtConcurrent::run( ThreadHandOff::wrapTask<Promise>( [ handed = watcher->handed(), bytes, local_path ]( Promise& promise )
  {
    QByteArray content = bytes;
    FileTransferPreparationResult result;
    if( !local_path.isEmpty() )
    {
      QFile file( local_path );
      if( file.open( QIODevice::ReadOnly ) )
        content = file.readAll();
      else
        result.errorMessage = file.errorString();
    }
    result.ok = !content.isEmpty();
    if( result.ok )
    {
      result.contentHash = QCryptographicHash::hash( content, QCryptographicHash::Sha256 );
      result.fileSize = content.size();
    }
    else
    {
      result.failure = FileTransferPreparationResult::Failure::Unreadable;
      if( result.errorMessage.isEmpty() )
        result.errorMessage = QStringLiteral( "no bytes" );
    }
    promise.addResult( Hashed( result, result.ok ? content : QByteArray() ) );
    handed.release();
  } ) ) );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "preparing to offer" << ( is_voice_message ? "voice message" : "a file BeeBEEP made" ) << qPrintable( LogText::file( message_id, offered_name ) )
                    << "of kind" << static_cast<int>( kind ) << "as message" << message_id << "to chat id" << chat_id;
  return message_id;
}

void Core::onCreatedFileVaultStoreCompleted( const QUuid& message_id, bool ok )
{
  const auto it = m_pendingCreatedFiles.find( message_id );
  if( it == m_pendingCreatedFiles.end() )
    return;
  const PendingCreatedFile pending = it.value();
  m_pendingCreatedFiles.erase( it );

  FileTransferPreparationResult result = pending.preparation;
  if( !ok )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the vault declined" << qPrintable( LogText::file( message_id, pending.fileName, result.fileSize ) ) << "-- not offered";
    result.ok = false;
    result.failure = FileTransferPreparationResult::Failure::NoSpace;
    result.errorMessage = QStringLiteral( "the vault declined it" );
  }
  finishSendingFile( message_id, pending.chatId, pending.groupUuid, pending.recipients, pending.fileName, pending.mimeType, result, result.vaultKind == VaultKind::Voice,
                     pending.durationMs, pending.waveform, pending.reducedForBluetooth, pending.forwardedFrom, pending.actionId );
}

bool Core::resolveAttachmentRecipients( VNumber chat_id, bool is_voice_message, QUuid* group_uuid, VNumberSet* recipients )
{
  const char* attachment_kind = is_voice_message ? "voice message" : "file";

  if( chat_id == ID_LOCAL_USER )
    return false; // same rejection as sendChatMessage(), see this method's own doc comment

  if( chat_id == ID_DEFAULT_CHAT )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to offer a" << attachment_kind << "in the Default Chat -- no persisted membership to hold a durable offer against";
    return false;
  }

  if( !resolveChatParticipants( chat_id, group_uuid, recipients ) || recipients->isEmpty() )
    return false;

  // Proactive filter using each recipient's own last-synced
  // UserPreferences (acceptsFileTransfers()/acceptsVoiceMessages() both
  // ride the same unconditional-on-connect UserPreferences message, see
  // Core::onUserPreferencesMessageReceived()) -- mirrors how
  // Core::updateDefaultGroupMembership() already uses the sibling
  // participatesInDefaultChat() preference the same way, rather than
  // finding out only after a wasted hash/cache/offer round trip. This
  // is deliberately not the only gate: the receiver-side reactive
  // auto-reply (mirroring the existing authorization
  // pattern) is still the authoritative check for a preference that
  // changed since this installation's last sync with that peer. A voice
  // message is gated on acceptsVoiceMessages() here, never
  // acceptsFileTransfers() -- the two are independent, gossiped
  // preferences on purpose.
  VNumberSet accepting_recipients;
  for( VNumber recipient_id : *recipients )
  {
    const User recipient = m_userManager.findUser( recipient_id );
    if( !recipient.isValid() )
      continue;
    const bool accepts = is_voice_message ? recipient.preferences().acceptsVoiceMessages() : recipient.preferences().acceptsFileTransfers();
    if( accepts )
      accepting_recipients.add( recipient_id );
  }
  *recipients = accepting_recipients;

  if( recipients->isEmpty() )
  {
    reportAttachmentRefused( chat_id, is_voice_message );
    return false;
  }
  return true;
}

void Core::reportAttachmentRefused( VNumber chat_id, bool is_voice_message )
{
  qCDebug( lcCore ) << qPrintable( objectName() ) << "refusing to offer a" << ( is_voice_message ? "voice message" : "file" ) << "to chat id" << chat_id << "-- no recipient currently accepts" << ( is_voice_message ? "voice messages" : "file transfers" );
  const QString chat_name = chatNameOf( chat_id );
  emit fileTransferWarning( chat_id, is_voice_message ? TranslatableText( "Core", QT_TRANSLATE_NOOP( "Core", "%1 does not accept voice messages." ), { chat_name } )
                                                      : TranslatableText( "Core", QT_TRANSLATE_NOOP( "Core", "%1 does not accept files." ), { chat_name } ) );
}

QUuid Core::offerFileAttachment( VNumber chat_id, const QString& local_path, bool is_voice_message, qint64 duration_ms, const QByteArray& waveform, bool reduced_for_bluetooth,
                                const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id )
{
  const char* attachment_kind = is_voice_message ? "voice message" : "file";

  QUuid group_uuid;
  VNumberSet recipients;
  if( !resolveAttachmentRecipients( chat_id, is_voice_message, &group_uuid, &recipients ) )
    return QUuid();

  const QFileInfo file_info( local_path );
  // The administrator's file types: every file a person sends, a voice note excepted (its file is our own recording).
  const QString offered_name = forwarded_from && !forwarded_from->fileName.isEmpty() ? forwarded_from->fileName : file_info.fileName();
  if( !is_voice_message && !m_fileTransferPolicy.allows( offered_name ) )
  {
    qCInfo( lcCore ) << qPrintable( objectName() ) << "refusing to offer" << qPrintable( LogText::file( QUuid(), offered_name ) ) << "-- not a file type the administrator's beebeep.rc allows";
    emit fileTransferError( QUuid(), chat_id, FileTransferPolicyWords::refusedHere( offered_name ) );
    return QUuid();
  }
  // First, before anything is opened: Windows would read another file for it, and its bytes would go under this name.
  if( WindowsDroppedEnding::misleadsHere( local_path ) || !file_info.isFile() || !file_info.isReadable() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing to offer unreadable" << attachment_kind << ":" << qPrintable( LogText::path( local_path ) );
    // A file the person chose is told, never dropped in silence; a voice note's file is our own recording, its failure said where it is made.
    if( !is_voice_message )
      emit fileTransferError( QUuid(), chat_id, FileTransferPreparationWords::reasonFor( FileTransferPreparationResult::Failure::Unreadable, file_info.fileName().isEmpty() ? local_path : file_info.fileName() ) );
    return QUuid();
  }

  const QUuid message_id = QUuid::createUuid();
  const QString original_file_name = forwarded_from && !forwarded_from->fileName.isEmpty() ? forwarded_from->fileName : file_info.fileName();
  const QString mime_type = forwarded_from && !forwarded_from->mimeType.isEmpty() ? forwarded_from->mimeType : FileMimeType::nameOf( file_info );
  const qint64 file_size = file_info.size();

  // Its place in the chat's queue is taken now, in the order the files
  // were picked: the hashing below finishes in any order.
  m_queuedFileOffersByChat[ chat_id ].append( QueuedFileOffer{ message_id, std::nullopt } );

  auto* watcher = new HandedFutureWatcher<FileTransferPreparationResult>( this );
  connect( watcher, &QFutureWatcher<FileTransferPreparationResult>::finished, this,
    [ this, watcher, message_id, chat_id, group_uuid, recipients, original_file_name, mime_type, is_voice_message, duration_ms, waveform, reduced_for_bluetooth, forwarded_from, action_id ]()
  {
    watcher->handed().acquire();
    finishSendingFile( message_id, chat_id, group_uuid, recipients, original_file_name, mime_type, watcher->result(), is_voice_message, duration_ms, waveform, reduced_for_bluetooth, forwarded_from, action_id );
    watcher->deleteLater();
  } );

  using Promise = QPromise<FileTransferPreparationResult>;
  watcher->setFuture( QtConcurrent::run( ThreadHandOff::wrapTask<Promise>( [ handed = watcher->handed(), local_path ]( Promise& promise )
  {
    promise.addResult( FileTransferPreparer::prepare( local_path ) );
    handed.release();
  } ) ) );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "preparing to offer" << attachment_kind << qPrintable( LogText::file( message_id, original_file_name ) ) << "(" << file_size << "bytes) as message" << message_id << "to chat id" << chat_id;

  return message_id;
}

void Core::finishSendingFile( const QUuid& message_id, VNumber chat_id, const QUuid& group_uuid, const VNumberSet& recipients,
                               const QString& original_file_name, const QString& mime_type, const FileTransferPreparationResult& result,
                               bool is_voice_message, qint64 duration_ms, const QByteArray& waveform, bool reduced_for_bluetooth,
                               const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id )
{
  // What is at the path is not what the chat shows any more: it was edited since, and forwarding it would pass off another content.
  if( result.ok && forwarded_from && !forwarded_from->expectedContentHash.isEmpty() && result.contentHash != forwarded_from->expectedContentHash )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "not forwarding" << qPrintable( LogText::file( message_id, original_file_name ) ) << "as message" << message_id << "-- its file has changed since";
    abandonForwardOffer( message_id, chat_id, original_file_name );
    return;
  }

  QList<QueuedFileOffer>& queue = m_queuedFileOffersByChat[ chat_id ];
  auto entry = std::find_if( queue.begin(), queue.end(), [ &message_id ]( const QueuedFileOffer& queued ) { return queued.messageId == message_id; } );

  if( !result.ok )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "failed to prepare file" << qPrintable( LogText::file( message_id, original_file_name ) ) << "for sending:" << result.errorMessage;
    if( entry != queue.end() )
      queue.erase( entry );
    emit fileTransferError( message_id, chat_id, is_voice_message ? FileTransferPreparationWords::voiceMessageNotSent()
                                                                  : FileTransferPreparationWords::reasonFor( result.failure, original_file_name ) );
    drainQueuedFileOffers( chat_id ); // the ones behind it may be hashed already
    return;
  }

  if( entry == queue.end() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "file" << qPrintable( LogText::file( message_id, original_file_name ) ) << "of message" << message_id << "was in no queue of chat id" << chat_id << "-- offered after the ones queued";
    queue.append( QueuedFileOffer{ message_id, std::nullopt } );
    entry = std::prev( queue.end() );
  }

  // The content hash is known only now: before offering, the database is
  // asked whether this very content is still on its way in this same chat
  // -- in the chat's order, once the ones before it are hashed.
  PreparedFileOffer offer;
  offer.messageId = message_id;
  offer.chatId = chat_id;
  offer.groupUuid = group_uuid;
  offer.recipients = recipients;
  offer.fileName = original_file_name;
  offer.mimeType = mime_type;
  offer.preparation = result;
  offer.isVoiceMessage = is_voice_message;
  offer.durationMs = duration_ms;
  offer.waveform = waveform;
  offer.reducedForBluetooth = reduced_for_bluetooth;
  offer.forwardedFrom = forwarded_from;
  offer.actionId = action_id.isNull() ? message_id : action_id; // a send alone is an action of its own
  entry->offer = offer;
  drainQueuedFileOffers( chat_id );
}

void Core::drainQueuedFileOffers( VNumber chat_id )
{
  // Looked up again each round: the duplicate check may answer at once
  // and offer, which may queue another file.
  for( ;; )
  {
    const auto it = m_queuedFileOffersByChat.find( chat_id );
    if( it == m_queuedFileOffersByChat.end() )
      return;
    if( it->isEmpty() )
    {
      m_queuedFileOffersByChat.erase( it );
      return;
    }
    if( !it->first().offer.has_value() )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "chat id" << chat_id << "waits for message" << it->first().messageId << "to be hashed --" << ( it->size() - 1 ) << "file(s) behind it";
      return;
    }
    const PreparedFileOffer offer = *it->first().offer;
    it->removeFirst();
    m_preparedFileOffers.insert( offer.messageId, offer );
    emit fileTransferSendDuplicateCheckRequested( offer.messageId, offer.preparation.contentHash, offer.chatId );
  }
}

void Core::onFileTransferSendDuplicateCheckCompleted( const QUuid& message_id, const QList<FileTransferRecord>& unfinished_send_records )
{
  const auto it = m_preparedFileOffers.find( message_id );
  if( it == m_preparedFileOffers.end() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a send duplicate check outcome for an untracked message" << message_id;
    return;
  }
  const PreparedFileOffer offer = it.value();
  m_preparedFileOffers.erase( it );

  // **Nothing is refused for being the same content**: another chat never
  // reaches here (the query reads this chat's rows), and in this chat the
  // person answers. A 5.x recipient is left out: it has no message that
  // withdraws an offer, so its copy could not be cancelled, and it takes
  // each offer on its own.
  QSet<QUuid> recipient_uuids;
  for( VNumber recipient_id : offer.recipients )
  {
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    if( isLegacyPeer( recipient_id ) )
      continue;
#endif
    const User recipient = m_userManager.findUser( recipient_id );
    if( recipient.isValid() )
      recipient_uuids.insert( recipient.privateUuid() );
  }
  QList<FileTransferRecord> previous;
  std::ranges::copy_if( unfinished_send_records, std::back_inserter( previous ), [ &recipient_uuids ]( const FileTransferRecord& record ) { return recipient_uuids.contains( record.peerUuid ); } );
  if( previous.isEmpty() )
  {
    offerPreparedFile( offer );
    return;
  }

  const SameFileActionKey action_key( offer.actionId, offer.chatId );
  if( const auto answer = m_sameFileAnswers.constFind( action_key ); answer != m_sameFileAnswers.constEnd() )
  {
    settleHeldSameFile( { offer, previous }, answer.value() );
    return;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "holding" << qPrintable( LogText::file( offer.messageId, offer.fileName, offer.preparation.fileSize ) ) << "as message" << message_id << "-- the same content is still on its way in chat id" << offer.chatId;
  auto question = std::ranges::find_if( m_sameFileQuestions, [ &action_key ]( const SameFileQuestion& open ) { return open.key == action_key; } );
  if( question == m_sameFileQuestions.end() )
  {
    m_sameFileQuestions.append( SameFileQuestion{ action_key, {} } );
    question = std::prev( m_sameFileQuestions.end() );
  }
  question->held.append( { offer, previous } );
  emit fileTransferOfferHeld( message_id );
  if( question == m_sameFileQuestions.begin() )
    askFirstSameFileQuestion();
}

void Core::askFirstSameFileQuestion()
{
  if( m_sameFileQuestions.isEmpty() )
    return;
  const SameFileQuestion& question = m_sameFileQuestions.first();
  QStringList file_names;
  for( const HeldSameFile& held : question.held )
    file_names.append( held.offer.fileName );
  file_names.removeDuplicates();
  emit fileTransferSameFileAsked( question.key.first, question.key.second, chatNameOf( question.key.second ), file_names );
}

void Core::answerSameFileQuestion( const QUuid& action_id, VNumber chat_id, bool cancel_previous )
{
  const SameFileActionKey key( action_id, chat_id );
  const auto question = std::ranges::find_if( m_sameFileQuestions, [ &key ]( const SameFileQuestion& open ) { return open.key == key; } );
  if( question == m_sameFileQuestions.end() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring an answer for a same-file question not open:" << action_id << "chat id" << chat_id;
    return;
  }

  const bool was_first = question == m_sameFileQuestions.begin();
  const QList<HeldSameFile> held_offers = question->held;
  m_sameFileQuestions.erase( question );

  // The files of this action still being hashed take the same answer: one question per action.
  if( m_sameFileAnswers.size() >= c_maxRememberedSameFileAnswers )
    m_sameFileAnswers.clear();
  m_sameFileAnswers.insert( key, cancel_previous );

  for( const HeldSameFile& held : held_offers )
    settleHeldSameFile( held, cancel_previous );
  if( was_first )
    askFirstSameFileQuestion();
}

void Core::settleHeldSameFile( const HeldSameFile& held, bool cancel_previous )
{
  if( !cancel_previous )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not sending" << qPrintable( LogText::file( held.offer.messageId, held.offer.fileName, held.offer.preparation.fileSize ) ) << "again as message" << held.offer.messageId << "-- the person kept the earlier send";
    return;
  }

  // The new offer first: its row then keeps the cached copy the cancels below ask about.
  offerPreparedFile( held.offer );
  for( const FileTransferRecord& record : held.previous )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cancelling the earlier send of" << qPrintable( LogText::file( held.offer.messageId, held.offer.fileName, held.offer.preparation.fileSize ) ) << "as message" << record.messageId << "-- replaced by message" << held.offer.messageId;
    static_cast<void>( cancelFileTransfer( record.messageId, record.peerUuid ) );
  }
}

QString Core::chatNameOf( VNumber chat_id ) const
{
  const Group group = m_groupManager.findGroup( chat_id );
  return group.isValid() && group.groupType() == Group::CustomGroup ? group.name() : m_userManager.findUser( chat_id ).profile().displayName();
}

void Core::offerPreparedFile( const PreparedFileOffer& offer )
{
  const QUuid& message_id = offer.messageId;
  const VNumber chat_id = offer.chatId;
  const QUuid& group_uuid = offer.groupUuid;
  const VNumberSet& recipients = offer.recipients;
  const QString& original_file_name = offer.fileName;
  const QString& mime_type = offer.mimeType;
  const FileTransferPreparationResult& result = offer.preparation;
  const bool is_voice_message = offer.isVoiceMessage;
  const qint64 duration_ms = offer.durationMs;
  const QByteArray& waveform = offer.waveform;

  ChatMessageAttachment attachment;
  attachment.fileName = original_file_name;
  attachment.fileSize = result.fileSize;
  attachment.contentHash = result.contentHash;
  attachment.mimeType = mime_type;
  attachment.isVoiceMessage = is_voice_message;
  attachment.durationMs = is_voice_message ? duration_ms : 0;
  if( is_voice_message )
    attachment.waveform = waveform.left( ChatMessageAttachment::c_maxVoiceWaveformBars );
  attachment.reducedForBluetooth = offer.reducedForBluetooth;

  ChatMessage message;
  message.setMessageUuid( message_id );
  message.setGroupId( chat_id );
  message.setSenderId( ID_LOCAL_USER );
  message.setTimestamp( m_chatMessagePlacement.placeWritten( chat_id, m_clockGuard.now() ) );
  message.setAttachment( attachment );
  message.addRecipients( recipients );

  ChatMessagePayload payload( message_id, QString(), group_uuid, message.timestamp(), false, attachment );
  if( offer.forwardedFrom )
  {
    message.setForwardedFromSenderId( offer.forwardedFrom->senderId );
    message.setForwardedFromSenderName( offer.forwardedFrom->senderName );
    payload.setForwardedFrom( m_userManager.findUser( offer.forwardedFrom->senderId ).privateUuid(), offer.forwardedFrom->senderName );
  }
  const Message wire_message( Message::Type::ChatMessage, payload.toByteArray() );

  const QDateTime now = m_clockGuard.nowUtc();
  for( VNumber recipient_id : recipients )
  {
    const User recipient = m_userManager.findUser( recipient_id );
    if( !recipient.isValid() )
    {
      // Shouldn't happen -- recipients was just resolved from live
      // UserManager/GroupManager state -- but never persist a record keyed
      // by a null peer uuid. The announcement still goes below, as for any
      // recipient m_pendingDeliveryAcks counts.
      continue;
    }

    FileTransferRecord record;
    record.messageId = message_id;
    record.peerUuid = recipient.privateUuid();
    record.direction = FileTransferRecord::Direction::Send;
    record.localPath = result.resolvedLocalPath;
    record.fileName = original_file_name;
    record.contentHash = result.contentHash;
    record.fileSize = result.fileSize;
    record.bytesCheckpoint = 0;
    record.state = FileTransferState::Offered;
    record.updatedAt = now;
    record.offeredActiveDay = m_activeDayCalendar.today(); // what the TTL sweep counts, never updatedAt -- see FileTransferRecord::offeredActiveDay
    record.vaultKind = result.vaultKind; // a file BeeBEEP made: served from the vault, no path
    record.sourcePath = result.sourcePath; // a vault row's is a reduced or converted picture's original, never served
    if( !result.vaultKind )
      record.sourceModifiedMsecs = result.modifiedMsecs;
    emit fileTransferRecordChanged( record );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    if( isLegacyPeer( recipient_id ) )
    {
      // The engine must hold the old-protocol offer before the translator
      // sees this message, or it drops the attachment and no BEE-FILE
      // leaves. Both reach the network thread through queued connections
      // from this thread, so in emission order: the offer is emitted
      // here, the message posted below.
      m_legacySendOffers.insert( PeerTransferKey( message_id, record.peerUuid ), record );
      // A voice note's offer is made by the drain toward that peer (holdsForLegacyVoiceOffers()).
      if( !is_voice_message )
        emit legacyFileOffered( message_id, record.peerUuid, result.resolvedLocalPath, attachment );
    }
#endif
  }

  trackOutgoingChatMessage( message, recipients );

  // Announced before posted, as finishOutgoingChatMessage() does: a Fresh
  // post leaves at once and marks a reachable recipient Sent, a receipt the
  // UI must not hear before the message itself. Posted last, after every
  // record and legacy offer above.
  emit chatMessageAdded( message );

  for( VNumber recipient_id : recipients )
    post( recipient_id, wire_message, SmartOutbox::Kind::Fresh );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "offered file" << qPrintable( LogText::file( message_id, original_file_name, result.fileSize ) ) << "as message" << message_id
                     << "to" << recipients.size() << "recipient(s)";

  refreshWaitingMessages();

  // The person's own file is served from where it is: said only when the
  // offer will wait for someone offline, never on every send.
  const bool waits_for_someone = std::ranges::any_of( recipients, [ this ]( VNumber recipient_id ) { return m_userManager.findUser( recipient_id ).status() != User::Online; } );
  if( !result.vaultKind && waits_for_someone )
    emit fileTransferWarning( chat_id, TranslatableText( "Core", QT_TRANSLATE_NOOP( "Core", "Do not move or delete '%1' until the transfer completes." ), { original_file_name } ) );
}

void Core::processIncomingAttachment( const ChatMessage& chat_message )
{
  const ChatMessageAttachment& attachment = chat_message.attachment();

  // A voice message is gated on acceptsVoiceMessages(), never
  // acceptsFileTransfers() -- the two are independent, gossiped
  // preferences on purpose, same reasoning offerFileAttachment()'s own
  // send-side pre-filter already documents.
  const bool locally_accepted = attachment.isVoiceMessage
    ? m_userManager.localUser().preferences().acceptsVoiceMessages()
    : m_userManager.localUser().preferences().acceptsFileTransfers();

  if( !locally_accepted )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "declining" << ( attachment.isVoiceMessage ? "voice message" : "file" ) << "attachment" << qPrintable( LogText::file( chat_message.messageUuid(), attachment.fileName, attachment.fileSize ) )
                       << "in message" << qPrintable( chat_message.messageUuid().toString( QUuid::WithoutBraces ) )
                       << "--" << ( attachment.isVoiceMessage ? "voice messages" : "file transfers" ) << "are disabled locally";

    // No FileTransferRecord/pending offer is ever created on this side for
    // an attachment declined this early -- but the sender's own Send-side
    // row still needs to be told, or it sits at Offered forever with
    // nothing to ever resolve it. Reason::LocalPolicyBlocked carries no
    // privacy concern (unlike Reason::LocalError, see that enumerator's
    // own comment) -- sent as-is.
    const FileTransferControlPayload control_payload( chat_message.messageUuid(), FileTransferControlPayload::Action::Reject, FileTransferControlPayload::Reason::LocalPolicyBlocked );
    post( chat_message.senderId(), Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );

    sendAutoResponseChatMessage( chat_message.groupId(), resolveOutgoingChatUuid( chat_message.groupId() ), chat_message.senderId(),
      attachment.isVoiceMessage
        //: Sent as the person, in the first person: keep it gender-neutral. 'This one' is the voice message.
        ? tr( "I have disabled voice messages, so I can't download this one." )
        //: Sent as the person, in the first person: keep it gender-neutral.
        : tr( "I have disabled file transfers, so I can't download \"%1\"." ).arg( attachment.fileName ) );
    return;
  }

  // The administrator's file types: refused at once, never looked up nor
  // downloaded, a voice note excepted. The sender learns it apart from "accepts no
  // files", Reason::FileTypeNotAllowed, and words the type from its own
  // file: the extension is never sent. The Receive record keeps the
  // reason, as a reject for lack of room does: the file's bubble says it
  // where the file was offered, never a notification over whatever screen
  // is open.
  if( !attachment.isVoiceMessage && !m_fileTransferPolicy.allows( attachment.fileName ) )
  {
    qCInfo( lcCore ) << qPrintable( objectName() ) << "refusing" << qPrintable( LogText::file( chat_message.messageUuid(), attachment.fileName, attachment.fileSize ) )
                     << "-- not a file type the administrator's beebeep.rc allows";
    const User sender = m_userManager.findUser( chat_message.senderId() );
    FileTransferRecord record;
    record.messageId = chat_message.messageUuid();
    record.peerUuid = sender.isValid() ? sender.privateUuid() : QUuid();
    record.direction = FileTransferRecord::Direction::Receive;
    record.fileName = attachment.fileName;
    record.contentHash = attachment.contentHash;
    record.fileSize = attachment.fileSize;
    record.state = FileTransferState::Rejected;
    record.rejectReason = FileTransferControlPayload::Reason::FileTypeNotAllowed;
    record.updatedAt = m_clockGuard.nowUtc();
    emit fileTransferRecordChanged( record );
    const FileTransferControlPayload control_payload( chat_message.messageUuid(), FileTransferControlPayload::Action::Reject, FileTransferControlPayload::Reason::FileTypeNotAllowed );
    post( chat_message.senderId(), Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );
    return;
  }

  m_pendingIncomingAttachmentChecks.insert( chat_message.messageUuid(), chat_message );
  // Only the sender's own rows: whether this person holds a file is never
  // answered to anyone else. A voice note's vault reuse answers nobody and
  // looks at every sender's.
  const QUuid sender_uuid = attachment.isVoiceMessage ? QUuid() : m_userManager.findUser( chat_message.senderId() ).privateUuid();
  emit fileTransferDedupCheckRequested( chat_message.messageUuid(), attachment.contentHash, sender_uuid );
}

void Core::onFileTransferDedupCheckCompleted( const QUuid& message_id, const FileTransferRecord& existing_completed_record )
{
  const auto pending = m_pendingIncomingAttachmentChecks.constFind( message_id );
  if( pending == m_pendingIncomingAttachmentChecks.constEnd() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a dedup check outcome for an untracked message" << message_id;
    return;
  }
  const ChatMessageAttachment attachment = pending.value().attachment();
  const User sender = m_userManager.findUser( pending.value().senderId() );

  // **Hashed again before the answer**: an ordinary file from the same
  // sender, still the file that was saved (its size, last change and id),
  // is read once more off this thread, and only the same bytes answer
  // AlreadyReceived -- the answer tells the sender this person holds the
  // file, and a file id may be reused, a file written over in place may
  // keep its last change.
  const bool may_be_here = !attachment.isVoiceMessage && existing_completed_record.state == FileTransferState::Completed
    && sender.isValid() && existing_completed_record.peerUuid == sender.privateUuid()
    && SavedFileIdentity::isStillTheSavedFile( existing_completed_record.localPath, attachment.fileSize,
                                               existing_completed_record.savedModifiedMsecs, existing_completed_record.savedFileId );
  if( !may_be_here )
  {
    settleIncomingAttachment( message_id, existing_completed_record, false );
    return;
  }

  auto* watcher = new QFutureWatcher<FileTransferPreparationResult>( this );
  connect( watcher, &QFutureWatcher<FileTransferPreparationResult>::finished, this, [ this, watcher, message_id, existing_completed_record, attachment ]()
  {
    const FileTransferPreparationResult result = watcher->result();
    watcher->deleteLater();
    const bool same_bytes = result.ok && result.contentHash == attachment.contentHash
      && SavedFileIdentity::isStillTheSavedFile( existing_completed_record.localPath, attachment.fileSize,
                                                 existing_completed_record.savedModifiedMsecs, existing_completed_record.savedFileId );
    if( !same_bytes )
      qCDebug( lcCore ) << qPrintable( objectName() ) << "message" << message_id << "matches saved message" << existing_completed_record.messageId
                         << "whose file no longer holds the same bytes -- offered as new";
    settleIncomingAttachment( message_id, existing_completed_record, same_bytes );
  } );
  watcher->setFuture( QtConcurrent::run( &FileTransferPreparer::prepare, existing_completed_record.localPath ) );
}

void Core::settleIncomingAttachment( const QUuid& message_id, const FileTransferRecord& existing_completed_record, bool already_here )
{
  const ChatMessage chat_message = m_pendingIncomingAttachmentChecks.take( message_id );
  if( !chat_message.isValid() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "message" << message_id << "was removed while its attachment was checked -- nothing to settle";
    return;
  }

  const ChatMessageAttachment& attachment = chat_message.attachment();
  const User sender = m_userManager.findUser( chat_message.senderId() );

  FileTransferRecord record;
  record.messageId = message_id;
  record.peerUuid = sender.isValid() ? sender.privateUuid() : QUuid();
  record.direction = FileTransferRecord::Direction::Receive;
  record.fileName = attachment.fileName;
  record.contentHash = attachment.contentHash;
  record.fileSize = attachment.fileSize;
  record.updatedAt = m_clockGuard.nowUtc();
  if( attachment.isVoiceMessage )
    record.vaultKind = VaultKind::Voice;

  // **Every offer stands alone**: another transfer of this content, under
  // way or undecided, changes nothing, as each writes a partial of its own.
  // Only an ordinary file of the same sender already here, where it was
  // saved, still itself and hashed again, is not fetched again: this
  // message opens it, and the sender learns it has arrived. A voice note
  // lives in the encrypted vault and keeps the plain reuse below.
  if( already_here )
  {
    record.localPath = existing_completed_record.localPath;
    // The bytes were just read again: this row knows the file as it is now, an older row's unknowns included.
    record.savedModifiedMsecs = SavedFileIdentity::modifiedMsecsOf( existing_completed_record.localPath );
    record.savedFileId = SavedFileIdentity::fileIdOf( existing_completed_record.localPath );
    record.bytesCheckpoint = attachment.fileSize;
    record.state = FileTransferState::Completed;
    emit fileTransferRecordChanged( record );

    const FileTransferControlPayload control_payload( message_id, FileTransferControlPayload::Action::Reject, FileTransferControlPayload::Reason::AlreadyReceived );
    post( chat_message.senderId(), Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );

    qCDebug( lcCore ) << qPrintable( objectName() ) << "attachment" << qPrintable( LogText::file( message_id, attachment.fileName, attachment.fileSize ) ) << "in message" << message_id << "is already here as message" << existing_completed_record.messageId << "-- no download";
    return;
  }

  if( existing_completed_record.state == FileTransferState::Completed && attachment.isVoiceMessage )
  {
    record.localPath = existing_completed_record.localPath;
    record.bytesCheckpoint = attachment.fileSize;
    record.state = FileTransferState::Completed;
    emit fileTransferRecordChanged( record );

    qCDebug( lcCore ) << qPrintable( objectName() ) << "attachment" << qPrintable( LogText::file( message_id, attachment.fileName, attachment.fileSize ) ) << "in message" << message_id
                       << "already available locally (matching content hash) -- no download needed";
  }
  else
  {
    record.localPath.clear();
    record.bytesCheckpoint = 0;
    record.state = FileTransferState::Offered;
    m_pendingIncomingFileOffers.insert( message_id, record );
    emit fileTransferRecordChanged( record );

    qCDebug( lcCore ) << qPrintable( objectName() ) << "new" << ( attachment.isVoiceMessage ? "voice message" : "file" ) << "offer:" << qPrintable( LogText::file( message_id, attachment.fileName ) ) << "(" << attachment.fileSize
                       << "bytes) from user id" << chat_message.senderId() << "as message" << message_id;

    // Downloaded with no tap or left for the person: SmartAutoAccept
    // decides (a voice note, already through acceptsVoiceMessages(); a
    // Contact's file within the limit and of a type that does not run).
    // A Contact counts only while its key change is confirmed: nothing is
    // accepted on an unconfirmed key's word alone. Reuses
    // acceptFileTransfer() verbatim (same disk-space check, same
    // concurrency-cap queuing): the offer just recorded above is where
    // that method expects it.
    const bool from_contact = effectiveRelationship( chat_message.senderId() ) == User::Contact
                              && !m_userManager.findUser( chat_message.senderId() ).isE2eKeyChangeUnconfirmed();
    switch( SmartAutoAccept::decide( attachment.fileName, static_cast<qint64>( attachment.fileSize ), attachment.isVoiceMessage, from_contact,
                                     m_autoAcceptMaxSizeMiB ) )
    {
    case SmartAutoAccept::Decision::Download:
      acceptFileTransfer( message_id );
      break;
    case SmartAutoAccept::Decision::WaitTooLarge:
      qCDebug( lcCore ) << qPrintable( objectName() ) << "not downloading message" << message_id << "automatically -- over the"
                         << m_autoAcceptMaxSizeMiB << "MiB limit";
      break;
    case SmartAutoAccept::Decision::WaitType:
      qCDebug( lcCore ) << qPrintable( objectName() ) << "not downloading message" << message_id << "automatically -- a type that waits for a tap";
      break;
    case SmartAutoAccept::Decision::WaitStranger:
      break;
    }
  }

  emit fileTransferOfferReceived( message_id, chat_message.senderId(), attachment );
}

bool Core::acceptFileTransfer( const QUuid& message_id )
{
  const auto it = m_pendingIncomingFileOffers.find( message_id );
  if( it == m_pendingIncomingFileOffers.end() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot accept file transfer for message" << message_id << "-- no such pending offer";
    return false;
  }

  FileTransferRecord record = it.value();
  m_pendingIncomingFileOffers.erase( it );

  const VNumber sender_id = resolveOrMintUserId( record.peerUuid );

  // Proactive: better to decline now than discover mid-transfer that a
  // single chunk write failed for lack of room. Checked in the folder the
  // bytes are written to, the download folder, where the partial sits
  // beside the file it becomes -- the data folder for a voice note, which
  // the vault keeps there (receiveFolderPath()). The low-disk floor kept on top of the
  // file's own size is the same DiskSpace::c_minimumFreeBytes every other
  // BeeBEEP write already respects -- one shared mental model, not a
  // second threshold system.
  const QString receive_folder_path = receiveFolderPath( record );
  if( !hasRoomToReceive( receive_folder_path, record.fileSize ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "declining file transfer for message" << message_id << "-- not enough free disk space to receive it";

    // The Receive record keeps the reason its own reject named: the file's
    // bubble says it where the file was offered, the result where it was
    // asked, never a notification over whatever screen is open.
    record.state = FileTransferState::Rejected;
    record.rejectReason = FileTransferControlPayload::Reason::LocalError;
    record.updatedAt = m_clockGuard.nowUtc();
    emit fileTransferRecordChanged( record );

    // Reason::LocalError, deliberately generic on the wire -- the real
    // detail (which local resource, how much space was needed) can leak
    // information about this installation's own filesystem to the sender,
    // so it never leaves this process; see FileTransferControlPayload::Reason's
    // own class comment. The bubble words the detail locally, never the
    // peer's chat text.
    const FileTransferControlPayload control_payload( message_id, FileTransferControlPayload::Action::Reject, FileTransferControlPayload::Reason::LocalError );
    post( sender_id, Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );

    // Addressed to the sender's own private chat, not any group the offer
    // may have gone through, the same simplification
    // onFileTransferOfferSweepLoaded()'s own doc comment already made and
    // for the same reason (FileTransferRecord carries no chat_id/groupId
    // of its own).
    sendAutoResponseChatMessage( sender_id, QUuid(), sender_id, tr( "An error occurred during the transfer." ) );

    return false;
  }

  // A folder that takes no file fails now, saying which, and the sender
  // keeps its offer: another folder chosen, Try again asks it. A voice note
  // is received in memory and goes to the vault: no folder to probe.
  if( !record.isVoiceMessage() && !canCreateFileIn( receive_folder_path, FileTransferDestination::partialPathFor( receive_folder_path + QLatin1Char( '/' ) + message_id.toString( QUuid::WithoutBraces ) ) ) )
  {
    failReceiveSave( record, receive_folder_path, "a file cannot be created there" );
    return false;
  }

  if( !hasFreeReceiveSlotFor( sender_id ) )
  {
    // Accepted, not Requesting: this is exactly the state that
    // distinction exists for, a download the user has agreed to but
    // that hasn't started requesting bytes yet. No destination file
    // allocated either, deliberately deferred to
    // activateReceiveTransfer() itself once a slot actually frees.
    record.state = FileTransferState::Accepted;
    record.updatedAt = m_clockGuard.nowUtc();
    emit fileTransferRecordChanged( record );

    enqueueFileTransferActivation( PeerTransferKey( message_id, record.peerUuid ), sender_id, FileTransferRecord::Direction::Receive, QString(),
      [ this, record, sender_id ]() { activateReceiveTransfer( record, sender_id ); } );

    qCDebug( lcCore ) << qPrintable( objectName() ) << "accepted file transfer for message" << message_id << "-- queued, concurrency cap reached";
    return true;
  }

  return activateReceiveTransfer( record, sender_id );
}

bool Core::activateReceiveTransfer( const FileTransferRecord& record, VNumber sender_id )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A legacy sender's bytes come through the engine's own partial, reported on
  // completion; no file is opened here.
  const bool is_legacy = isLegacyPeer( sender_id );
#else
  const bool is_legacy = false;
#endif
  if( record.isVoiceMessage() && !is_legacy )
  {
    activateReceiveInMemory( record, sender_id );
    return true;
  }
  // A 5.x's voice note downloads into the engine's memory: no folder, no partial.
  QString destination_path;
  if( !record.isVoiceMessage() )
  {
    // Named now, at activation, never at accept: a download waiting for a
    // slot holds no name. Checked again here, since the folder may have
    // filled or closed while it waited.
    const QString folder_path = receiveFolderPath( record );
    if( !hasRoomToReceive( folder_path, record.fileSize ) )
    {
      failReceiveSave( record, folder_path, "not enough free disk space" );
      promoteQueuedFileTransferIfSlotFree();
      return false;
    }
    QDir().mkpath( folder_path );
    const QString final_path = FileTransferDestination::uniquePath( folder_path, record.fileName );
    if( final_path.isEmpty() )
    {
      // A name no sanitizing made safe, or a folder that is not there: refused, never written elsewhere.
      qCWarning( lcCore ) << qPrintable( objectName() ) << "download" << record.messageId << "has no name inside" << qPrintable( LogText::path( folder_path ) ) << "-- refused";
      FileTransferRecord failed_record = record;
      failed_record.state = FileTransferState::Failed;
      failed_record.updatedAt = m_clockGuard.nowUtc();
      emit fileTransferRecordChanged( failed_record );
      emit fileTransferStateChanged( record.messageId, record.peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
      promoteQueuedFileTransferIfSlotFree();
      return false;
    }
    destination_path = FileTransferDestination::partialPathFor( final_path );
    // **Created here, empty, not by the worker's open**: the next download
    // of the same name, activated in this same tick, finds it and takes
    // another name. A 5.x sender's engine names its own partial: the folder
    // is only probed for it.
    bool created = false;
    if( is_legacy )
      created = canCreateFileIn( folder_path, destination_path );
    else
    {
      QFile partial( destination_path );
      created = partial.open( QIODevice::WriteOnly | QIODevice::NewOnly );
    }
    if( !created )
    {
      failReceiveSave( record, folder_path, "a file cannot be created there" );
      promoteQueuedFileTransferIfSlotFree();
      return false;
    }
    if( is_legacy )
      destination_path.clear();
  }

  FileTransferRecord updated_record = record;
  updated_record.localPath = destination_path;
  updated_record.state = FileTransferState::Requesting;
  updated_record.updatedAt = m_clockGuard.nowUtc();
  emit fileTransferRecordChanged( updated_record );

  // Populated now, not lazily on the first FileChunk -- the sender's
  // own FileTransferRequest reply could arrive on the very next tick,
  // and onFileChunkMessageReceived() must already have an entry to
  // write against. No QFile handle here -- see FileTransferIOWorker's
  // own class comment; opening it is requested below, asynchronously, a
  // failure surfacing later via onReceiveFileOpenFailed().
  ActiveReceiveTransfer active_transfer;
  active_transfer.peerUuid = record.peerUuid;
  active_transfer.peerId = sender_id;
  active_transfer.fileSize = record.fileSize;
  active_transfer.expectedContentHash = record.contentHash;
  active_transfer.localPath = destination_path;
  active_transfer.fileName = record.fileName;
  active_transfer.isVoiceMessage = record.isVoiceMessage();
  active_transfer.isLegacy = is_legacy;
  m_activeReceiveTransfers.insert( record.messageId, active_transfer );

  if( !is_legacy )
    emit openReceiveFileRequested( record.messageId, destination_path );

  const FileTransferRequestPayload request_payload( record.messageId, 0 );
  post( sender_id, Message( Message::Type::FileTransferRequest, request_payload.toByteArray() ), SmartOutbox::Kind::Fresh );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "activated file transfer for message" << record.messageId << "-- requesting from user id" << sender_id;

  return true;
}

bool Core::rejectFileTransfer( const QUuid& message_id )
{
  const auto it = m_pendingIncomingFileOffers.find( message_id );
  if( it == m_pendingIncomingFileOffers.end() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot reject file transfer for message" << message_id << "-- no such pending offer";
    return false;
  }

  FileTransferRecord record = it.value();
  m_pendingIncomingFileOffers.erase( it );

  const VNumber sender_id = resolveOrMintUserId( record.peerUuid );

  record.state = FileTransferState::Rejected;
  record.updatedAt = m_clockGuard.nowUtc();
  emit fileTransferRecordChanged( record );

  const FileTransferControlPayload control_payload( message_id, FileTransferControlPayload::Action::Reject, FileTransferControlPayload::Reason::UserDeclined );
  post( sender_id, Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "rejected file transfer for message" << message_id << "-- notifying user id" << sender_id;

  return true;
}

void Core::onFileTransferRequestMessageReceived( VNumber requester_user_id, const Message& message )
{
  bool ok = false;
  const FileTransferRequestPayload request = FileTransferRequestPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( requester_user_id, message.type() );
    return;
  }

  const User requester = m_userManager.findUser( requester_user_id );
  if( !requester.isValid() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a FileTransferRequest from unknown user id" << requester_user_id;
    return;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << requester_user_id << "requested file transfer for message" << request.messageId()
                     << "at offset" << request.requestedOffset();
  dropTriesOfEndedTransfers();
  m_sendsAskedSinceLostLink.insert( PeerTransferKey( request.messageId(), requester.privateUuid() ) ); // a try of the receiver's, counted when the link goes
  m_requestsNotedAtLinkLoss.insert( PeerTransferKey( request.messageId(), requester.privateUuid() ), m_linkLossesOf.value( requester_user_id ) );

  // **Deliberately unanswered, not refused**: whoever holds the new key
  // may know an offer's id from before the change. A refusal would end the
  // download for good on the real peer's side; silence lets its next
  // request, after the person confirms, be served.
  if( requester.isE2eKeyChangeUnconfirmed() )
  {
    QList<Message>& held = m_requestsHeldForKeyChange[ requester_user_id ];
    if( held.size() < c_maxRequestsHeldForKeyChange )
      held.append( message ); // served if the person confirms (confirmE2EKeyChange())
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not serving message" << request.messageId() << "to user id" << requester_user_id
                       << "-- its key change is not confirmed";
    return;
  }

  // A retry also needs the message's own state (deleted for everyone,
  // gone) and is served whatever the row says: its own round trip.
  if( request.isRetry() )
  {
    emit fileTransferRetryRequestLookupRequested( request.messageId(), requester.privateUuid(), requester_user_id, request.requestedOffset() );
    return;
  }

  // Core keeps no resident copy of this row's localPath/fileSize once
  // finishSendingFile() first persisted it -- see fileTransferLookupRequested()'s
  // own doc comment. onFileTransferSendLookupCompleted() actually starts
  // streaming once this round trip returns.
  emit fileTransferLookupRequested( request.messageId(), requester.privateUuid(), FileTransferRecord::Direction::Send, requester_user_id, request.requestedOffset() );
}

bool Core::toldPausedByThisPerson( const FileTransferRecord& record, VNumber requester_id )
{
  if( record.state != FileTransferState::Paused || record.heldBy != FileTransferHold::ThisPerson )
    return false;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "not sending message" << record.messageId << "to user id" << requester_id << "-- the person here paused it";
  const FileTransferControlPayload control_payload( record.messageId, FileTransferControlPayload::Action::Pause );
  post( requester_id, Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );
  return true;
}

void Core::onFileTransferSendLookupCompleted( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( requester_id ) )
  {
    // Looked up for the engine's report, not for a native request: the old
    // peer is already being served on the file port (legacySendTransferIsActive()).
    if( record.state == FileTransferState::None )
    {
      m_pendingLegacySendReports.remove( PeerTransferKey( record.messageId, record.peerUuid ) );
      qCWarning( lcCore ) << qPrintable( objectName() ) << "legacy engine reports on a Send row that no longer exists for user id" << requester_id;
      return;
    }
    activateLegacySendTransfer( record, requester_id );
    return;
  }
#endif
  if( record.state == FileTransferState::None )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot start streaming for user id" << requester_id << "-- no such Send-side file transfer record";
    return;
  }

  // A request arriving after the transfer ended -- typically a failover
  // re-request crossing the final ack
  // (rerequestActiveReceiveTransfersFrom()) -- must not reopen it: a
  // Completed row would end up Failed. Failed stays requestable, that is how
  // a transfer is retried. The row alone is not enough: read before
  // finishSentFile()'s Completed was written, it still says Transferring,
  // and the reopened send streams to a receiver that finished -- this run's
  // memory of the completion decides first.
  if( record.state == FileTransferState::Completed || record.state == FileTransferState::Rejected || record.state == FileTransferState::Canceled
      || m_endedSendKeys.contains( PeerTransferKey( record.messageId, record.peerUuid ) ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a FileTransferRequest from user id" << requester_id << "for message" << record.messageId
                       << "-- the transfer already ended, state" << static_cast<int>( record.state );
    return;
  }

  // **The sender's person paused it, and that Pause died with the link**:
  // the receiver asks at the reconnect, and is told again. Their own Resume
  // gets the same answer: this pause is this side's to end.
  if( toldPausedByThisPerson( record, requester_id ) )
    return;

  serveFileTransferRequest( record, requester_id, requested_offset );
}

void Core::serveFileTransferRequest( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset )
{
  // **A request is served on the link it came on, or not at all**: it
  // waits for its row, read on another thread, and maybe for the original
  // hashed again or the vault, and its link may be lost meanwhile -- over
  // Bluetooth as over the network, since both reach pauseFileTransfersOf().
  // Served on the next link, it would stream what nobody asked for there:
  // this side Transferring, the receiver Paused and throwing every chunk
  // away. Refused, the row stays as the loss left it, and the receiver asks
  // again on the new link if it still wants the file. A serve with no
  // request behind it (a stream opened again after a read failure) has no
  // note and goes on.
  const PeerTransferKey noted_key( record.messageId, record.peerUuid );
  const auto noted = m_requestsNotedAtLinkLoss.constFind( noted_key );
  if( noted != m_requestsNotedAtLinkLoss.constEnd() )
  {
    const quint64 losses_at_request = noted.value();
    m_requestsNotedAtLinkLoss.erase( noted );
    if( losses_at_request != m_linkLossesOf.value( requester_id ) )
    {
      qCDebug( lcCore ) << qPrintable( objectName() ) << "not serving message" << record.messageId << "to user id" << requester_id
                         << "-- the request came over a link lost since";
      return;
    }
  }

  emit fileTransferStateChanged( record.messageId, record.peerUuid, FileTransferRecord::Direction::Send, FileTransferState::Requesting );

  if( requested_offset < 0 || requested_offset > record.fileSize )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing FileTransferRequest with out-of-range offset" << requested_offset << "for message" << record.messageId;
    return;
  }

  // Keyed by (messageId, peerUuid), not messageId alone: a group send has
  // one independent session per recipient sharing the same messageId --
  // see PeerTransferKey's own doc comment.
  const PeerTransferKey key( record.messageId, record.peerUuid );

  // The request supersedes a pause, whether it streams now or waits for a slot:
  // a stale paused key would let resumeFileTransfer() "resume" a live row, and
  // a cancel take the paused branch and miss the queued one.
  m_pausedFileTransferKeys.remove( key );

  // A re-request for a (message, peer) pair that already occupies a slot
  // (e.g. a reconnect re-issuing FileTransferRequest) replaces its own
  // session in place, below -- it needs no *new* slot, so it is never
  // queued behind itself even when every slot is otherwise taken.
  if( !hasFreeFileTransferSlot() && !m_activeSendTransfers.contains( key ) )
  {
    enqueueFileTransferActivation( key, requester_id, FileTransferRecord::Direction::Send, QString(),
      [ this, record, requester_id, requested_offset ]() { activateSendTransfer( record, requester_id, requested_offset ); } );

    qCDebug( lcCore ) << qPrintable( objectName() ) << "queued file transfer for message" << qPrintable( record.messageId.toString( QUuid::WithoutBraces ) ) << "to peer" << qPrintable( record.peerUuid.toString( QUuid::WithoutBraces ) ) << "-- concurrency cap reached";
    return;
  }

  activateSendTransfer( record, requester_id, requested_offset );
}

void Core::activateSendTransfer( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset )
{
  const PeerTransferKey key( record.messageId, record.peerUuid );

  // A file BeeBEEP made streams from its bytes in memory: found in the vault first when Core holds none.
  if( record.vaultKind && !openVaultSend( record, requester_id, requested_offset ) )
    return;

  // Replaces any previous active session for the same (message, peer) pair (e.g. a re-request).
  if( const auto existing_it = m_activeSendTransfers.find( key ); existing_it != m_activeSendTransfers.end() )
  {
    emit closeSendFileRequested( key.first, key.second );
    m_activeSendTransfers.erase( existing_it );
  }

  ActiveSendTransfer transfer;
  transfer.peerUuid = record.peerUuid;
  transfer.peerId = requester_id;
  transfer.fileSize = record.fileSize;
  transfer.nextOffsetToSend = requested_offset;
  transfer.lastAckedOffset = requested_offset;
  transfer.ackedAtStart = requested_offset;
  transfer.contentHash = record.contentHash;
  transfer.localPath = record.localPath;
  transfer.fileName = record.fileName;
  transfer.vaultKind = record.vaultKind;
  transfer.sourcePath = record.sourcePath;
  transfer.sourceModifiedMsecs = record.sourceModifiedMsecs;
  m_activeSendTransfers.insert( key, transfer );

  emit fileTransferStateChanged( record.messageId, record.peerUuid, FileTransferRecord::Direction::Send, FileTransferState::Transferring );

  // The chunks wait for a direct link (streamActiveSendTransfers()): said so, never "over link 0".
  const quint64 link_id = m_peerLinks.primaryLinkId( requester_id );
  if( link_id != 0 )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "streaming message" << record.messageId << "to user id" << requester_id << "from offset" << requested_offset << "over link" << link_id;
  else
    qCDebug( lcCore ) << qPrintable( objectName() ) << "streaming message" << record.messageId << "to user id" << requester_id << "from offset" << requested_offset << "once a direct link is up";

  // No QFile handle here -- see FileTransferIOWorker's own class comment;
  // opening it is requested here, asynchronously, a failure surfacing later
  // via onSendFileOpenFailed(). readChunkRequested() calls issued by
  // pumpSendTransfer() just below are still guaranteed to reach
  // FileTransferIOWorker *after* this open request, since it processes its
  // own queue strictly in the order Core emitted to it.
  if( record.vaultKind )
    emit openSendBytesRequested( record.messageId, record.peerUuid, record.contentHash, m_vaultBytes.value( record.contentHash ) );
  else
    emit openSendFileRequested( record.messageId, record.peerUuid, record.localPath, record.fileSize, record.sourceModifiedMsecs );

  // Fills the initial window right away rather than waiting for
  // onTickEvent()'s next streamActiveSendTransfers() sweep (up to ~1s
  // away) -- see pumpSendTransfer()'s own doc comment for why that wait was
  // the actual throughput bottleneck.
  const qint64 chunk_size = fileTransferChunkSize();
  const int window_size = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_windowSizeSettingsKey ), c_defaultWindowSize ).toInt() : c_defaultWindowSize;
  qint64 unbounded_budget = std::numeric_limits<qint64>::max(); // the sliding window itself is what should bound this call, not a tick's shared byte budget
  pumpSendTransfer( key, chunk_size, window_size, unbounded_budget );
}

bool Core::openVaultSend( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset )
{
  if( !m_vaultBytes.contains( record.contentHash ) )
  {
    const auto fetched = m_fetchedVaultBytes.constFind( record.contentHash );
    if( fetched == m_fetchedVaultBytes.constEnd() )
    {
      recoverSendBytes( record, requester_id, requested_offset );
      return false;
    }
    m_vaultBytes.insert( record.contentHash, fetched.value() ); // held from here until the worker lets its buffers go
  }
  return true;
}

void Core::onSendBytesReleased( const QByteArray& content_hash )
{
  // A send opened after the worker's last close holds its own copy there; Core finds them again if asked.
  if( m_vaultBytes.remove( content_hash ) )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no send streams the content" << content_hash.toHex().left( 16 ) << "any more -- its bytes let go";
}

void Core::onFileChunkAckMessageReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const FileChunkAckPayload ack = FileChunkAckPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const User sender = m_userManager.findUser( sender_user_id );
  if( !sender.isValid() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a FileChunkAck from unknown user id" << sender_user_id;
    return;
  }

  // Keyed by (messageId, peerUuid( sender_user_id )), not messageId alone -- an
  // ack from one group recipient must only ever touch *that* recipient's own
  // session, never another's sharing the same messageId.
  const auto it = m_activeSendTransfers.find( PeerTransferKey( ack.messageId(), sender.privateUuid() ) );
  if( it == m_activeSendTransfers.end() )
  {
    // No session: paused by a lost link or by a user, left by a restart, or
    // already finished. The row decides, read with the other acks of this
    // burst -- a receiver acknowledging every byte completes it; a send
    // this run knows Completed costs nothing.
    const PeerTransferKey key( ack.messageId(), sender.privateUuid() );
    if( m_endedSendKeys.contains( key ) )
      return;
    collectFileTransferLookup( sender_user_id, FileTransferRecord::Direction::Send, ack.messageId(), ack.ackedUpToOffset() );
    return;
  }

  ActiveSendTransfer& transfer = it.value();
  if( ack.ackedUpToOffset() <= transfer.lastAckedOffset )
    return; // stale/duplicate ack, nothing new

  transfer.lastAckedOffset = std::min( ack.ackedUpToOffset(), transfer.fileSize );
  const FileSizeType last_acked_offset = transfer.lastAckedOffset;
  const FileSizeType file_size = transfer.fileSize;
  const QUuid peer_uuid = transfer.peerUuid;
  const PeerTransferKey key = it.key();
  const ActiveSendTransfer sent = transfer; // finishSentFile() below needs it whole, and `transfer` may not outlive the emit

  emit fileTransferProgress( ack.messageId(), peer_uuid, FileTransferRecord::Direction::Send, last_acked_offset, file_size );
  // `it`/`transfer` are not touched again below -- the emit above could
  // already have reentered synchronously in a same-thread (test) context;
  // see pumpSendTransfer()'s own doc comment for the full reasoning.

  if( last_acked_offset >= file_size )
  {
    finishSentFile( key, sent, sender_user_id ); // which removes the entry `transfer` pointed into
    return;
  }

  const qint64 chunk_size = fileTransferChunkSize();
  const int window_size = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_windowSizeSettingsKey ), c_defaultWindowSize ).toInt() : c_defaultWindowSize;
  qint64 unbounded_budget = std::numeric_limits<qint64>::max(); // the window itself bounds this call, not a tick's shared byte budget
  pumpSendTransfer( key, chunk_size, window_size, unbounded_budget );
}

void Core::pumpSendTransfer( const PeerTransferKey& key, qint64 chunk_size, int window_size, qint64& bytes_budget )
{
  while( bytes_budget > 0 )
  {
    // Re-looked-up fresh every iteration, deliberately -- see this method's
    // own doc comment on why a reference held across the emit below would
    // be unsafe under a same-thread (test) connection.
    const auto it = m_activeSendTransfers.find( key );
    if( it == m_activeSendTransfers.end() )
      return;

    ActiveSendTransfer& transfer = it.value();
    if( transfer.isLegacy )
      return;

    // Checked here, inside the shared loop, rather than repeated at every
    // call site (streamActiveSendTransfers()'s sweep, an ack, or
    // activateSendTransfer()'s own initial burst): no chunk for a peer
    // reachable only through a relay, or only over Bluetooth for a file
    // over c_maxBluetoothFileTransferBytes. Silently makes no progress; a
    // network link coming back resumes it.
    if( !fileTransferCanRunNow( transfer.peerId, transfer.fileSize ) )
      return;

    const FileSizeType in_flight = transfer.nextOffsetToSend - transfer.lastAckedOffset;
    if( in_flight >= static_cast<FileSizeType>( window_size ) * chunk_size )
      return; // window full, wait for more acks

    if( transfer.nextOffsetToSend >= transfer.fileSize )
      return; // nothing left to request, waiting for the final ack

    const qint64 remaining = transfer.fileSize - transfer.nextOffsetToSend;
    const qint64 this_chunk_size = std::min( chunk_size, remaining );
    const FileSizeType offset_to_request = transfer.nextOffsetToSend;
    const QUuid peer_uuid = transfer.peerUuid;
    const FileSizeType file_size = transfer.fileSize;

    // Every local needed below is already captured above -- `it`/`transfer`
    // must not be touched past this point.
    transfer.nextOffsetToSend += this_chunk_size;
    bytes_budget -= this_chunk_size;

    emit fileTransferProgress( key.first, peer_uuid, FileTransferRecord::Direction::Send, offset_to_request + this_chunk_size, file_size );
    emit readChunkRequested( key.first, key.second, offset_to_request, this_chunk_size );
  }
}

void Core::onChunkReadCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileSizeType offset, const QByteArray& data, bool ok )
{
  const PeerTransferKey key( message_id, peer_uuid );
  const auto it = m_activeSendTransfers.find( key );
  if( it == m_activeSendTransfers.end() )
    return; // stale completion for a paused/canceled/completed/rejected transfer -- nothing left to do

  if( !ok )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "failed to read expected chunk at offset" << offset << "for message" << message_id << "-- failing this transfer";
    const VNumber peer_id = it.value().peerId;
    const bool is_legacy = it.value().isLegacy;
    emit fileTransferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Send, FileTransferState::Failed );
    emit closeSendFileRequested( key.first, key.second );
    m_activeSendTransfers.remove( key );
    if( !is_legacy )
      sendFileTransferUnavailable( peer_id, message_id ); // the file changed or went away under the stream: what was sent is no longer it
    return;
  }

  const ActiveSendTransfer& transfer = it.value();
  const bool is_last = ( offset + data.size() ) >= transfer.fileSize;
  const FileChunkPayload chunk_payload( message_id, offset, data, is_last );
  sendToReachablePeer( transfer.peerId, Message( Message::Type::FileChunk, chunk_payload.toByteArray() ) );
}

void Core::onSendFileOpenFailed( const QUuid& message_id, const QUuid& peer_uuid, const QString& error_message )
{
  const PeerTransferKey key( message_id, peer_uuid );
  if( !m_activeSendTransfers.contains( key ) )
    return;

  qCWarning( lcCore ) << qPrintable( objectName() ) << "failed to open send-side file for message" << message_id << ":" << error_message;
  const ActiveSendTransfer transfer = m_activeSendTransfers.take( key );
  emit fileTransferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Send, FileTransferState::Failed );

  if( transfer.isLegacy )
    return;
  // The receiver is waiting for these bytes, and is told they are gone: the
  // person's own file is read from where it is, never copied, so gone from
  // there it is gone (a file BeeBEEP made streams from memory, never a file).
  endSendForSource( key, transfer.peerId, FileTransferControlPayload::Reason::NoLongerAvailable );
}

void Core::onSendSourceChanged( const QUuid& message_id, const QUuid& peer_uuid )
{
  const PeerTransferKey key( message_id, peer_uuid );
  const auto it = m_activeSendTransfers.constFind( key );
  if( it == m_activeSendTransfers.constEnd() )
    return;
  const ActiveSendTransfer transfer = it.value();
  // **The same size: hashed once before it is called changed** -- a file
  // only touched (saved unchanged, copied back, synced) has a new last
  // change and the content offered, and is served (recoverSendBytes(),
  // off this thread). Another size cannot be the content offered.
  if( !transfer.isLegacy && !transfer.sourcePath.isEmpty() && QFileInfo( transfer.sourcePath ).size() == transfer.fileSize )
  {
    m_activeSendTransfers.remove( key );
    emit closeSendFileRequested( key.first, key.second );
    FileTransferRecord record;
    record.messageId = message_id;
    record.peerUuid = peer_uuid;
    record.direction = FileTransferRecord::Direction::Send;
    record.state = FileTransferState::Transferring;
    record.fileSize = transfer.fileSize;
    record.contentHash = transfer.contentHash;
    record.localPath = transfer.sourcePath;
    record.sourcePath = transfer.sourcePath;
    record.sourceModifiedMsecs = transfer.sourceModifiedMsecs;
    record.fileName = transfer.fileName;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the original of message" << message_id << "has a new last change at its size -- hashing it again before serving";
    recoverSendBytes( record, transfer.peerId, transfer.lastAckedOffset );
    return;
  }
  qCWarning( lcCore ) << qPrintable( objectName() ) << "the original of message" << message_id << "was changed after it was offered -- not sent";
  endSendForSource( key, transfer.isLegacy ? ID_INVALID : transfer.peerId, FileTransferControlPayload::Reason::SourceChanged );
}

void Core::endSendForSource( const PeerTransferKey& key, VNumber peer_id, FileTransferControlPayload::Reason reason )
{
  if( m_activeSendTransfers.remove( key ) )
    emit closeSendFileRequested( key.first, key.second );
  emit fileTransferStateChanged( key.first, key.second, FileTransferRecord::Direction::Send, FileTransferState::Failed );
  emit fileTransferSourceEnded( key.first, key.second, reason );
  if( peer_id != ID_INVALID )
    sendFileTransferUnavailable( peer_id, key.first );
}

void Core::streamActiveSendTransfers()
{
  if( m_activeSendTransfers.isEmpty() )
    return;

  const qint64 chunk_size = fileTransferChunkSize();
  const int window_size = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_windowSizeSettingsKey ), c_defaultWindowSize ).toInt() : c_defaultWindowSize;
  qint64 bytes_budget = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_bytesPerTickSettingsKey ), c_defaultBytesPerTick ).toLongLong() : c_defaultBytesPerTick;

  // A snapshot of keys, not a live iterator -- pumpSendTransfer() can
  // synchronously erase entries (a same-thread failed read, or even a
  // fully-acked completion) via its own reentrant emit, which a live QHash
  // iterator wouldn't survive.
  const QList<PeerTransferKey> keys = m_activeSendTransfers.keys();

  for( const PeerTransferKey& key : keys )
  {
    if( bytes_budget <= 0 )
      break;

    if( !m_activeSendTransfers.contains( key ) || m_activeSendTransfers.value( key ).isLegacy )
      continue; // a legacy one is the engine's to move, see ActiveSendTransfer::isLegacy

    // Network-only reachability is checked once, centrally, inside
    // pumpSendTransfer() itself -- see its own doc comment.
    pumpSendTransfer( key, chunk_size, window_size, bytes_budget );
  }
}

void Core::onFileChunkMessageReceived( VNumber sender_user_id, const Message& message )
{
  // For an active download the ack's addressee is transfer.peerId,
  // resolved in onChunkWriteCompleted() once the write actually lands;
  // sender_user_id only answers a chunk with no download active.
  bool ok = false;
  const FileChunkPayload chunk = FileChunkPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const auto it = m_activeReceiveTransfers.find( chunk.messageId() );
  if( it == m_activeReceiveTransfers.end() )
  {
    // A sender streaming a download this side already completed waits for
    // a final ack that nothing else will send: its row answers. One read
    // per transfer, not per chunk, bounded per peer.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no active receive transfer for FileChunk" << chunk.messageId() << "-- asking its row";
    collectFileTransferLookup( sender_user_id, FileTransferRecord::Direction::Receive, chunk.messageId(), 0 );
    return;
  }

  if( sender_user_id != it.value().peerId || it.value().isLegacy )
  {
    // Only the download's own sender writes into it: in a group every
    // member knows the id of a file the others are fetching.
    m_networkStats.noteFileChunkFromAnotherPeer();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a FileChunk for" << chunk.messageId() << "from user id" << sender_user_id
                       << "-- the download's sender is user id" << it.value().peerId;
    return;
  }

  if( it.value().fileClosed )
    return; // the final chunk already arrived and closed the file; a retransmitted duplicate is a harmless no-op

  // **Within the declared size, or the download fails**: the free-space
  // check and the automatic download both judged the size the offer
  // declared, so a chunk past it would let a small offer fill the disk.
  const FileSizeType file_size = it.value().fileSize;
  const FileSizeType data_size = static_cast<FileSizeType>( chunk.data().size() );
  const bool out_of_bounds = chunk.byteOffset() > file_size || data_size > file_size - chunk.byteOffset()
                             || ( chunk.isLast() && chunk.byteOffset() + data_size != file_size );
  if( out_of_bounds )
  {
    m_networkStats.noteFileChunkOutOfBounds();
    qCWarning( lcCore ) << qPrintable( objectName() ) << "FileChunk for" << chunk.messageId() << "from user id" << sender_user_id << "at offset"
                         << chunk.byteOffset() << "with" << data_size << "bytes" << ( chunk.isLast() ? "(last)" : "" )
                         << "is outside the offered" << file_size << "bytes";
    failReceiveTransfer( chunk.messageId(), "a chunk outside the offered size" );
    return;
  }

  it.value().lastChunkAtMsecs = m_monotonicClock.elapsed(); // its arrival, not its write: a slow disk is no stall
  it.value().stallWaitMsecs = 0;
  it.value().stallAsks = 0;
  if( it.value().dyingForTest )
    return; // testing only: the process is about to end right after its checkpoint (dieAfterReceiveCheckpointForTest())

  emit writeChunkRequested( chunk.messageId(), chunk.byteOffset(), chunk.data(), chunk.isLast() );
}

void Core::failReceiveTransfer( const QUuid& message_id, const char* why )
{
  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() )
    return;

  const QUuid peer_uuid = it.value().peerUuid;
  const QString local_path = it.value().localPath;
  m_activeReceiveTransfers.erase( it );
  qCWarning( lcCore ) << qPrintable( objectName() ) << "download" << message_id << "failed --" << why << "-- its partial file goes";

  // The worker closes and removes it on its own thread, behind any write
  // still queued: a file open there cannot be removed on every system.
  emit discardReceiveFileRequested( message_id, local_path );
  emit fileTransferCheckpointChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, 0 );
  emit fileTransferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
}

void Core::onChunkWriteCompleted( const QUuid& message_id, FileSizeType offset, qint64 bytes_written, bool ok, bool is_last )
{
  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() )
    return; // stale completion for a paused/canceled/already-failed transfer -- nothing left to do

  ActiveReceiveTransfer& transfer = it.value();
  if( transfer.fileClosed )
    return; // a retransmitted duplicate's write completing after the final chunk already closed the file -- harmless no-op
  if( transfer.dyingForTest )
    return; // testing only: a write queued before the armed checkpoint fired -- never acked (dieAfterReceiveCheckpointForTest())

  if( !ok )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "failed to write chunk at offset" << offset << "for message" << message_id << "-- failing this transfer";
    const QUuid peer_uuid = transfer.peerUuid; // a copy: the slots below may reach back into Core
    transfer.fileClosed = true;
    emit fileTransferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
    emit closeReceiveFileRequested( message_id );
    m_activeReceiveTransfers.remove( message_id );
    return;
  }

  const bool first_chunk = !transfer.firstChunkSeen;
  transfer.firstChunkSeen = true;

  // **Gap-aware, never past a missing chunk**: the ack is cumulative, so
  // taking the end of whatever chunk just landed would also acknowledge the
  // bytes before it that never arrived (lost with a dying connection while
  // a later chunk came over another). A chunk past a gap is written but kept
  // aside until the gap fills; the sender resumes from bytesReceived.
  const FileSizeType chunk_end = offset + static_cast<FileSizeType>( bytes_written );
  if( offset > transfer.bytesReceived )
  {
    FileSizeType& range_end = transfer.writtenBeyondGap[ offset ];
    range_end = std::max( range_end, chunk_end );
  }
  else
  {
    transfer.bytesReceived = std::max( transfer.bytesReceived, chunk_end );
  }
  for( auto range = transfer.writtenBeyondGap.begin(); range != transfer.writtenBeyondGap.end() && range.key() <= transfer.bytesReceived; )
  {
    transfer.bytesReceived = std::max( transfer.bytesReceived, range.value() );
    range = transfer.writtenBeyondGap.erase( range );
  }
  if( is_last )
    transfer.lastChunkEnd = chunk_end;
  const bool file_complete = transfer.lastChunkEnd >= 0 && transfer.bytesReceived >= transfer.lastChunkEnd;

  const int checkpoint_interval = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_checkpointIntervalSettingsKey ), c_defaultCheckpointInterval ).toInt() : c_defaultCheckpointInterval;
  ++transfer.chunksSinceLastCheckpoint;
  // Memory is never durable: an in-memory note saves no checkpoint, a restart asks it again from 0.
  const bool in_memory = transfer.inMemory;
  const bool makes_checkpoint = !in_memory && ( file_complete || transfer.chunksSinceLastCheckpoint >= checkpoint_interval );
  // Testing only (dieAfterReceiveCheckpointForTest()): that chunk stays unacked and no later one is written or acked, so nothing pushes it out before the crash.
  const bool dies_after_checkpoint = makes_checkpoint && !file_complete && message_id == m_dieAfterReceiveCheckpointForTest;
  if( dies_after_checkpoint )
  {
    m_dieAfterReceiveCheckpointForTest = QUuid();
    transfer.dyingForTest = true;
  }
  if( makes_checkpoint )
  {
    transfer.chunksSinceLastCheckpoint = 0;
    transfer.bytesCheckpointed = transfer.bytesReceived;
  }
  // Not erased here -- onFileTransferReceiveVerificationCompleted() does,
  // once the async hash check this kicks off actually finishes; the
  // entry (and its localPath/expectedContentHash) is still needed then.
  if( file_complete )
    transfer.fileClosed = true;

  // **Deliberately every write above, then only copies**: a slot of the
  // signals below may reach back into Core and add or drop a transfer,
  // which moves every entry of the hash -- `transfer` is not used again.
  const QUuid peer_uuid = transfer.peerUuid;
  const VNumber peer_id = transfer.peerId;
  const FileSizeType bytes_received = transfer.bytesReceived;
  const FileSizeType file_size = transfer.fileSize;

  if( first_chunk )
    emit fileTransferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, FileTransferState::Transferring );
  // An in-memory note's last ack waits until the vault holds it: a crash
  // before leaves the sender asking, never Completed over nothing.
  if( !dies_after_checkpoint && !( in_memory && file_complete ) )
  {
    const FileChunkAckPayload ack_payload( message_id, bytes_received );
    sendToReachablePeer( peer_id, Message( Message::Type::FileChunkAck, ack_payload.toByteArray() ) );
  }
  emit fileTransferProgress( message_id, peer_uuid, FileTransferRecord::Direction::Receive, bytes_received, file_size );
  if( makes_checkpoint )
  {
    emit fileTransferCheckpointChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, bytes_received );
    if( dies_after_checkpoint )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "dies, as armed, once receive checkpoint" << bytes_received << "of" << message_id << "is saved";
      emit terminationAfterDatabaseRequestedForTest( bytes_received );
      return;
    }
  }
  if( file_complete && in_memory )
  {
    emit takeReceiveBufferRequested( message_id ); // onReceiveBufferTaken() checks and vaults it
    return;
  }
  if( file_complete )
  {
    emit closeReceiveFileRequested( message_id );
    beginReceiveVerification( message_id );
  }
}

void Core::dieAfterReceiveCheckpointForTest( const QUuid& message_id ) noexcept
{
  m_dieAfterReceiveCheckpointForTest = message_id;
}

void Core::onReceiveFileOpenFailed( const QUuid& message_id, const QString& error_message )
{
  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() )
    return;

  qCWarning( lcCore ) << qPrintable( objectName() ) << "failed to open/reopen receive-side file for message" << message_id << ":" << error_message;
  emit fileTransferStateChanged( message_id, it.value().peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
  m_activeReceiveTransfers.erase( it );
}

void Core::beginReceiveVerification( const QUuid& message_id )
{
  const auto it = m_activeReceiveTransfers.constFind( message_id );
  if( it == m_activeReceiveTransfers.constEnd() )
    return;

  const QString local_path = it.value().localPath;

  auto* watcher = new QFutureWatcher<FileTransferPreparationResult>( this );
  connect( watcher, &QFutureWatcher<FileTransferPreparationResult>::finished, this, [ this, watcher, message_id ]()
  {
    onFileTransferReceiveVerificationCompleted( message_id, watcher->result() );
    watcher->deleteLater();
  } );

  // The same one-pass hash a send takes: the file is already where it rests.
  watcher->setFuture( QtConcurrent::run( &FileTransferPreparer::prepare, local_path ) );
}

void Core::onFileTransferReceiveVerificationCompleted( const QUuid& message_id, const FileTransferPreparationResult& result )
{
  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() )
    return;

  const ActiveReceiveTransfer transfer = it.value();
  m_activeReceiveTransfers.erase( it );

  if( !result.ok || result.contentHash != transfer.expectedContentHash )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "content hash mismatch (or read failure) for received message" << message_id << "-- deleting the corrupt file";
    emit discardReceiveFileRequested( message_id, transfer.localPath );
    // The row's checkpoint must not claim bytes just deleted: a retry would
    // verify a file that is not there, again and again, instead of asking.
    emit fileTransferCheckpointChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, 0 );
    emit fileTransferStateChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
    return;
  }

  finishReceivedFile( message_id, transfer );
}

void Core::onFileTransferControlMessageReceived( VNumber sender_user_id, const Message& message )
{
  bool ok = false;
  const FileTransferControlPayload control = FileTransferControlPayload::fromByteArray( message.data(), &ok );
  if( !ok )
  {
    warnMalformed( sender_user_id, message.type() );
    return;
  }

  const User peer = m_userManager.findUser( sender_user_id );
  if( !peer.isValid() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "discarding a FileTransferControl from unknown user id" << sender_user_id;
    return;
  }

  // The Send-side resident maps are keyed by (messageId, peerUuid) -- see
  // PeerTransferKey's own doc comment -- and peer (the sender of this very
  // control message) is exactly the peerUuid half of that key, whichever
  // direction this installation turns out to hold for the pair: it's
  // always "the other party in this specific transfer". One key serves
  // both the Send-side active/paused/queued lookups below and the queue
  // lookup (shared across both directions).
  const PeerTransferKey key( control.messageId(), peer.privateUuid() );

  // **Deliberately the receive side by its sender only**: the receive maps are keyed by message id alone, and a group's
  // message id reaches every member, so any of them could otherwise pause or cancel someone else's download.
  const auto is_from_its_sender = [ this, &peer, sender_user_id, &control ]( const QUuid& transfer_peer_uuid )
  {
    if( transfer_peer_uuid == peer.privateUuid() )
      return true;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "ignoring a FileTransferControl from user id" << sender_user_id
                      << "for message" << control.messageId() << "-- that download is another peer's";
    return false;
  };

  switch( control.action() )
  {
  case FileTransferControlPayload::Action::Reject:
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "rejected file transfer for message" << control.messageId()
                       << "reason" << static_cast<int>( control.reason() );
    // **The receiver already had it**: the file has arrived, nothing was refused.
    if( control.reason() == FileTransferControlPayload::Reason::AlreadyReceived )
    {
      rememberEndedSend( key );
      emit fileTransferStateChanged( control.messageId(), peer.privateUuid(), FileTransferRecord::Direction::Send, FileTransferState::Completed );
    }
    else
    {
      emit fileTransferStateChanged( control.messageId(), peer.privateUuid(), FileTransferRecord::Direction::Send, FileTransferState::Rejected );
      emit fileTransferRejected( control.messageId(), peer.privateUuid(), control.reason() );
    }
    emit createdCopyReleaseCheckRequested( control.messageId(), {} ); // after the state, on the same database queue: a reduced copy settled goes

    // Defensive: a reject arriving after streaming had already started
    // (a real race, not the common case) must not leak the open file
    // handle or leave a dead entry blocking window/budget accounting.
    if( const auto send_it = m_activeSendTransfers.find( key ); send_it != m_activeSendTransfers.end() )
    {
      emit closeSendFileRequested( key.first, key.second );
      m_activeSendTransfers.erase( send_it );
    }
    return;

  case FileTransferControlPayload::Action::Pause:
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "paused file transfer for message" << control.messageId();

    FileTransferRecord::Direction affected_direction = FileTransferRecord::Direction::Send;
    bool found = false;

    if( const auto send_it = m_activeSendTransfers.find( key ); send_it != m_activeSendTransfers.end() )
    {
      affected_direction = FileTransferRecord::Direction::Send;
      emit closeSendFileRequested( key.first, key.second );
      m_activeSendTransfers.erase( send_it );
      found = true;
    }
    else if( const auto receive_it = m_activeReceiveTransfers.find( control.messageId() );
             receive_it != m_activeReceiveTransfers.end() && is_from_its_sender( receive_it.value().peerUuid ) )
    {
      affected_direction = FileTransferRecord::Direction::Receive;
      closePausedReceive( control.messageId() );
      found = true;
    }
    else if( QueuedFileTransferActivation queued; takeQueuedFileTransferActivation( key, queued ) )
    {
      // Not yet active. The peer paused a transfer this installation had
      // only queued, waiting for a concurrency slot; converting it to
      // Paused (rather than just dropping it) keeps it resumable, the same
      // as any other pause.
      affected_direction = queued.direction;
      found = true;
    }
    else if( const auto paused_it = m_pausedFileTransferKeys.constFind( key ); paused_it != m_pausedFileTransferKeys.constEnd() )
    {
      // Paused by a lost link here while the peer's person paused it there: their pause, from now on.
      affected_direction = paused_it.value();
      found = true;
    }

    if( found )
    {
      m_pausedFileTransferKeys.insert( key, affected_direction );
      m_transfersPausedByLostLink.remove( key );
      m_downloadsSetAsideByStall.remove( key );
      emit fileTransferStateChanged( control.messageId(), peer.privateUuid(), affected_direction, FileTransferState::Paused, FileTransferHold::OtherPerson );
    }
    return;
  }

  case FileTransferControlPayload::Action::Resume:
    // The peer's own local state-sync half of a resume -- see
    // FileTransferControlPayload::Action::Resume's own doc comment: the
    // actual byte stream only restarts once (or if) a fresh
    // FileTransferRequest arrives, which onFileTransferRequestMessageReceived()
    // already handles like any other request. **Except on a row that
    // peer held**: nothing else would ever ask, so this side does. The
    // row decides: only one at OtherPerson takes it.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "signaled resume for file transfer message" << control.messageId();
    // **One read at a time**: it is said at the tap and again at the link
    // that brings up, and a second answer would no longer count as theirs --
    // the file asked for twice, or against the person here who holds it.
    if( m_pausedFileTransferKeys.value( key, FileTransferRecord::Direction::Send ) == FileTransferRecord::Direction::Receive && !m_resumesAskedByPeer.contains( key ) )
    {
      m_resumesAskedByPeer.insert( key );
      emit fileTransferResumeRequested( control.messageId(), peer.privateUuid(), FileTransferRecord::Direction::Receive );
    }
    return;

  case FileTransferControlPayload::Action::Unavailable:
  {
    // Sender to receiver: the file is gone for good. Ends this side's
    // download wherever it stands; the row keeps why (fileTransferUnavailable()),
    // and a partial file no retry will finish is removed once the row is read.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "can no longer send the file of message" << control.messageId();
    if( const auto receive_it = m_activeReceiveTransfers.find( control.messageId() ); receive_it != m_activeReceiveTransfers.end() )
    {
      if( !is_from_its_sender( receive_it.value().peerUuid ) )
        return;
      emit closeReceiveFileRequested( control.messageId() );
      m_activeReceiveTransfers.erase( receive_it );
    }
    m_pausedFileTransferKeys.remove( key );
    if( QueuedFileTransferActivation queued; takeQueuedFileTransferActivation( key, queued ) )
      qCDebug( lcCore ) << qPrintable( objectName() ) << "dropped the queued download of message" << control.messageId();
    emit fileTransferStateChanged( control.messageId(), peer.privateUuid(), FileTransferRecord::Direction::Receive, FileTransferState::Failed );
    emit fileTransferUnavailable( control.messageId(), peer.privateUuid() );
    promoteQueuedFileTransferIfSlotFree();
    return;
  }

  case FileTransferControlPayload::Action::Cancel:
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << sender_user_id << "canceled file transfer for message" << control.messageId();
    rememberEndedSend( key ); // a final ack whose row is being read must not complete it now

    bool affected_send = false;
    bool affected_receive = false;
    QString local_path_to_delete;

    if( const auto send_it = m_activeSendTransfers.find( key ); send_it != m_activeSendTransfers.end() )
    {
      emit closeSendFileRequested( key.first, key.second );
      m_activeSendTransfers.erase( send_it );
      affected_send = true;
    }

    if( const auto receive_it = m_activeReceiveTransfers.find( control.messageId() );
        receive_it != m_activeReceiveTransfers.end() && is_from_its_sender( receive_it.value().peerUuid ) )
    {
      local_path_to_delete = receive_it.value().localPath; // closed and removed by the worker, below
      m_activeReceiveTransfers.erase( receive_it );
      affected_receive = true;
    }

    if( const auto paused_it = m_pausedFileTransferKeys.find( key ); paused_it != m_pausedFileTransferKeys.end() )
    {
      if( paused_it.value() == FileTransferRecord::Direction::Send )
        affected_send = true;
      else
        affected_receive = true;
      m_pausedFileTransferKeys.erase( paused_it );
    }

    if( const auto offer_it = m_pendingIncomingFileOffers.find( control.messageId() );
        offer_it != m_pendingIncomingFileOffers.end() && is_from_its_sender( offer_it.value().peerUuid ) )
    {
      m_pendingIncomingFileOffers.erase( offer_it );
      affected_receive = true;
    }

    if( QueuedFileTransferActivation queued; takeQueuedFileTransferActivation( key, queued ) )
    {
      // Not yet active. Same cleanup a canceled active/paused transfer
      // gets, just pulled out of the queue instead of a resident map.
      if( local_path_to_delete.isEmpty() )
        local_path_to_delete = queued.localPathToDeleteOnCancel;
      if( queued.direction == FileTransferRecord::Direction::Send )
        affected_send = true;
      else
        affected_receive = true;
    }

    // The worker closes and removes it on its own thread, behind any write still queued: a file open there cannot be
    // removed on every system.
    if( !local_path_to_delete.isEmpty() )
      emit discardReceiveFileRequested( control.messageId(), local_path_to_delete );

    if( affected_send )
      emit fileTransferRecordRemoved( control.messageId(), peer.privateUuid(), FileTransferRecord::Direction::Send );
    if( affected_receive )
      emit fileTransferRecordRemoved( control.messageId(), peer.privateUuid(), FileTransferRecord::Direction::Receive );

    return;
  }

  default:
    return;
  }
}

bool Core::pauseFileTransfer( const QUuid& message_id, const QUuid& peer_uuid )
{
  // m_activeReceiveTransfers is always messageId-keyed and never ambiguous
  // (a single installation only ever receives one copy of a given
  // message) -- checked first, directly, no PeerTransferKey resolution
  // needed. An explicit peer_uuid that doesn't match simply means "not
  // this one", falling through to the Send-side check below.
  if( const auto receive_it = m_activeReceiveTransfers.find( message_id );
      receive_it != m_activeReceiveTransfers.end() && ( peer_uuid.isNull() || peer_uuid == receive_it.value().peerUuid ) )
  {
    if( receive_it.value().fileClosed )
    {
      // Every byte arrived and the local hash check is running -- nothing
      // left to pause.
      qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot pause file transfer for message" << message_id << "-- every byte arrived, it is being verified";
      return false;
    }

    const QUuid resolved_peer_uuid = receive_it.value().peerUuid;
    const VNumber peer_id = receive_it.value().peerId;
    closePausedReceive( message_id );

    m_pausedFileTransferKeys.insert( PeerTransferKey( message_id, resolved_peer_uuid ), FileTransferRecord::Direction::Receive );
    m_transfersPausedByLostLink.remove( PeerTransferKey( message_id, resolved_peer_uuid ) );
    emit fileTransferStateChanged( message_id, resolved_peer_uuid, FileTransferRecord::Direction::Receive, FileTransferState::Paused, FileTransferHold::ThisPerson );

    const FileTransferControlPayload control_payload( message_id, FileTransferControlPayload::Action::Pause );
    post( peer_id, Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );

    qCDebug( lcCore ) << qPrintable( objectName() ) << "paused file transfer for message" << message_id;
    return true;
  }

  const PeerTransferKey key = resolveSendTransferKey( message_id, peer_uuid );
  if( key.first.isNull() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot pause file transfer for message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "-- not tracked, or ambiguous without an explicit peer_uuid";
    return false;
  }

  VNumber peer_id = ID_INVALID;
  FileTransferRecord::Direction direction = FileTransferRecord::Direction::Send;
  bool found = false;

  if( const auto it = m_activeSendTransfers.find( key ); it != m_activeSendTransfers.end() )
  {
    peer_id = it.value().peerId;
    emit closeSendFileRequested( key.first, key.second );
    m_activeSendTransfers.erase( it );
    found = true;
  }
  else if( QueuedFileTransferActivation queued; takeQueuedFileTransferActivation( key, queued ) )
  {
    // Not yet active. Pausing a transfer that was only ever waiting for
    // a concurrency slot simply removes it from that queue in favor of
    // an explicit Paused row -- it needs an explicit
    // resumeFileTransfer() now, same as any other paused transfer,
    // rather than silently re-competing for the next free slot.
    peer_id = queued.peerId;
    direction = queued.direction;
    found = true;
  }

  if( !found )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot pause file transfer for message" << message_id << "-- no active transfer found";
    return false;
  }

  m_pausedFileTransferKeys.insert( key, direction );
  m_transfersPausedByLostLink.remove( key );
  emit fileTransferStateChanged( message_id, key.second, direction, FileTransferState::Paused, FileTransferHold::ThisPerson );

  const FileTransferControlPayload control_payload( message_id, FileTransferControlPayload::Action::Pause );
  post( peer_id, Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "paused file transfer for message" << message_id << "to peer" << key.second;
  return true;
}

bool Core::resumeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid )
{
  const PeerTransferKey key = resolveSendTransferKey( message_id, peer_uuid );
  if( key.first.isNull() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot resume file transfer for message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "-- not tracked, or ambiguous without an explicit peer_uuid";
    return false;
  }

  const auto it = m_pausedFileTransferKeys.find( key );
  if( it == m_pausedFileTransferKeys.end() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot resume file transfer for message" << message_id << "-- no such paused transfer";
    return false;
  }

  const FileTransferRecord::Direction direction = it.value();
  m_pausedFileTransferKeys.erase( it );
  m_fruitlessTries.remove( key );

  emit fileTransferResumeRequested( message_id, key.second, direction );
  return true;
}

bool Core::cancelFileTransfer( const QUuid& message_id, const QUuid& peer_uuid )
{
  // Receive side first -- same reasoning as pauseFileTransfer().
  if( const auto it = m_activeReceiveTransfers.find( message_id );
      it != m_activeReceiveTransfers.end() && ( peer_uuid.isNull() || peer_uuid == it.value().peerUuid ) )
  {
    const QUuid resolved_peer_uuid = it.value().peerUuid;
    const VNumber peer_id = it.value().peerId;
    const QString local_path = it.value().localPath;
    m_activeReceiveTransfers.erase( it );
    finalizeCancelFileTransfer( message_id, resolved_peer_uuid, peer_id, FileTransferRecord::Direction::Receive, local_path ); // the worker closes and removes it
    return true;
  }

  const PeerTransferKey key = resolveSendTransferKey( message_id, peer_uuid );
  if( !key.first.isNull() )
  {
    rememberEndedSend( key ); // a final ack whose row is being read must not complete it now

    if( const auto it = m_activeSendTransfers.find( key ); it != m_activeSendTransfers.end() )
    {
      const VNumber peer_id = it.value().peerId;
      emit closeSendFileRequested( key.first, key.second );
      m_activeSendTransfers.erase( it );
      finalizeCancelFileTransfer( message_id, key.second, peer_id, FileTransferRecord::Direction::Send, QString() );
      return true;
    }

    if( const auto it = m_pausedFileTransferKeys.find( key ); it != m_pausedFileTransferKeys.end() )
    {
      const FileTransferRecord::Direction direction = it.value();
      m_pausedFileTransferKeys.erase( it );
      emit fileTransferCancelRequested( message_id, key.second, direction );
      return true;
    }

    if( QueuedFileTransferActivation queued; takeQueuedFileTransferActivation( key, queued ) )
    {
      // Not yet active. Never ran, so there is no open file handle to
      // close, but the Receive-resume case may still have an existing
      // partial file worth deleting (queued.localPathToDeleteOnCancel).
      finalizeCancelFileTransfer( message_id, key.second, queued.peerId, queued.direction, queued.localPathToDeleteOnCancel );
      return true;
    }
  }

  if( m_pendingIncomingFileOffers.contains( message_id ) )
    return rejectFileTransfer( message_id ); // functionally identical outcome for an undecided offer

  if( message_id.isNull() )
    return false;

  // An offer of ours still undecided on the other side: a database row only.
  qCDebug( lcCore ) << qPrintable( objectName() ) << "nothing tracked in memory for message" << message_id << "-- looking up an offer of ours to cancel";
  emit fileTransferSendOfferCancelRequested( message_id, peer_uuid );
  return true;
}

void Core::onFileTransferSendOfferCancelLookupCompleted( const QUuid& message_id, const QUuid& peer_uuid, const QList<FileTransferRecord>& records )
{
  int canceled = 0;
  for( const FileTransferRecord& record : records )
  {
    if( record.direction != FileTransferRecord::Direction::Send || ( !peer_uuid.isNull() && record.peerUuid != peer_uuid ) )
      continue;
    if( record.state == FileTransferState::None || record.state == FileTransferState::Completed || record.state == FileTransferState::Rejected
        || record.state == FileTransferState::Canceled || record.state == FileTransferState::Failed )
      continue;

    const PeerTransferKey key( record.messageId, record.peerUuid );
    if( m_activeSendTransfers.contains( key ) || m_pausedFileTransferKeys.contains( key ) || m_queuedFileTransferActivations.contains( key ) )
    {
      static_cast<void>( cancelFileTransfer( record.messageId, record.peerUuid ) ); // the peer's request crossed the lookup: the map's own path
      ++canceled;
      continue;
    }

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    m_legacySendOffers.remove( key );
#endif
    finalizeCancelFileTransfer( record.messageId, record.peerUuid, resolveOrMintUserId( record.peerUuid ), FileTransferRecord::Direction::Send, QString() );
    ++canceled;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "canceled" << canceled << "offer(s) of ours for message" << message_id;
}

void Core::finalizeCancelFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, VNumber peer_id,
                                        FileTransferRecord::Direction direction, const QString& local_path_to_delete )
{
  // The worker closes and removes it on its own thread, behind any write still queued: a file open there cannot be
  // removed on every system.
  if( !local_path_to_delete.isEmpty() )
    emit discardReceiveFileRequested( message_id, local_path_to_delete );

  emit fileTransferRecordRemoved( message_id, peer_uuid, direction );

  const FileTransferControlPayload control_payload( message_id, FileTransferControlPayload::Action::Cancel );
  post( peer_id, Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "canceled file transfer for message" << message_id;
}

void Core::onFileTransferResumeLookupCompleted( const FileTransferRecord& record )
{
  const PeerTransferKey resume_key( record.messageId, record.peerUuid );
  if( m_resumesAskedByPeer.remove( resume_key ) )
  {
    // Held by nobody, it resumes by itself: their Resume counts only once it has stopped trying.
    const bool waits_for_them = record.heldBy == FileTransferHold::OtherPerson || ( record.heldBy == FileTransferHold::None && hasSpentItsTries( resume_key ) );
    if( record.state != FileTransferState::Paused || !waits_for_them )
      return; // this side's person holds it, or it moved on: the peer's Resume decides nothing here
    m_fruitlessTries.remove( resume_key );
    m_pausedFileTransferKeys.remove( resume_key );
  }

  if( record.state == FileTransferState::None || record.state == FileTransferState::Canceled )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "cannot resume file transfer -- record no longer exists or was canceled";
    return;
  }

  const VNumber peer_id = resolveOrMintUserId( record.peerUuid );

  if( record.direction == FileTransferRecord::Direction::Send )
  {
    // Nothing to actively restart on this side -- a fresh FileTransferRequest
    // from the peer (onFileTransferRequestMessageReceived()) is what
    // actually resumes the byte stream; this is only the local state/UI
    // sync half of Action::Resume -- see that enumerator's own doc comment.
    emit fileTransferStateChanged( record.messageId, record.peerUuid, record.direction, FileTransferState::Requesting );
    const FileTransferControlPayload control_payload( record.messageId, FileTransferControlPayload::Action::Resume );
    post( peer_id, Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );
    return;
  }

  // Receive side. A restart-survived Accepted row never had a
  // destination file or ActiveReceiveTransfer of its own --
  // record.localPath is still empty, exactly as acceptFileTransfer()
  // left it -- so it takes the same fresh-activation path a first-time
  // accept would, never the truncate-and-reopen one a genuine
  // Paused/Transferring resume needs.
  const bool is_restart_survived_accept = ( record.state == FileTransferState::Accepted );
  const auto activate = [ this, record, peer_id, is_restart_survived_accept ]()
  {
    if( is_restart_survived_accept )
      activateReceiveTransfer( record, peer_id );
    else
      activateResumedReceiveTransfer( record, peer_id );
  };

  // Same re-request/re-resume exception as onFileTransferSendLookupCompleted():
  // a message id already occupying a slot (this defensively re-runs for
  // one, see the "Replaces any leftover previous session" comment below)
  // needs no *new* slot.
  if( !hasFreeReceiveSlotFor( peer_id ) && !m_activeReceiveTransfers.contains( record.messageId ) )
  {
    enqueueFileTransferActivation( PeerTransferKey( record.messageId, record.peerUuid ), peer_id, FileTransferRecord::Direction::Receive, record.localPath, activate );

    qCDebug( lcCore ) << qPrintable( objectName() ) << ( is_restart_survived_accept ? "deferring restart-survived accept of message" : "deferring resume of message" ) << record.messageId << "-- concurrency cap reached";
    return;
  }

  activate();
}

void Core::activateReceiveInMemory( const FileTransferRecord& record, VNumber sender_id )
{
  if( const auto existing_it = m_activeReceiveTransfers.find( record.messageId ); existing_it != m_activeReceiveTransfers.end() )
  {
    emit closeReceiveFileRequested( record.messageId );
    m_activeReceiveTransfers.erase( existing_it );
  }

  FileTransferRecord updated_record = record;
  updated_record.localPath.clear();
  updated_record.bytesCheckpoint = 0; // nothing durable: memory does not outlive the process
  updated_record.state = FileTransferState::Requesting;
  updated_record.updatedAt = m_clockGuard.nowUtc();
  emit fileTransferRecordChanged( updated_record );

  ActiveReceiveTransfer active_transfer;
  active_transfer.peerUuid = record.peerUuid;
  active_transfer.peerId = sender_id;
  active_transfer.fileSize = record.fileSize;
  active_transfer.expectedContentHash = record.contentHash;
  active_transfer.fileName = record.fileName;
  active_transfer.isVoiceMessage = true;
  active_transfer.inMemory = true;
  m_activeReceiveTransfers.insert( record.messageId, active_transfer );

  emit openReceiveBufferRequested( record.messageId, record.fileSize );
  const FileTransferRequestPayload request_payload( record.messageId, 0 );
  post( sender_id, Message( Message::Type::FileTransferRequest, request_payload.toByteArray() ), SmartOutbox::Kind::Fresh );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "receiving voice message" << record.messageId << "in memory," << record.fileSize << "bytes -- requesting from user id" << sender_id;
}

void Core::onReceiveBufferTaken( const QUuid& message_id, const QByteArray& bytes )
{
  const auto it = m_activeReceiveTransfers.constFind( message_id );
  if( it == m_activeReceiveTransfers.constEnd() || !it.value().inMemory )
    return;
  const QByteArray expected_hash = it.value().expectedContentHash;

  // Hashed off this thread, as a file is.
  auto* watcher = new QFutureWatcher<QByteArray>( this );
  connect( watcher, &QFutureWatcher<QByteArray>::finished, this, [ this, watcher, message_id, bytes, expected_hash ]()
  {
    const QByteArray content_hash = watcher->result();
    watcher->deleteLater();
    const auto found = m_activeReceiveTransfers.find( message_id );
    if( found == m_activeReceiveTransfers.end() )
      return;
    const ActiveReceiveTransfer transfer = found.value();
    m_activeReceiveTransfers.erase( found );
    if( bytes.isEmpty() || content_hash != expected_hash )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "content hash mismatch for voice message" << message_id << "received in memory -- dropped";
      emit fileTransferCheckpointChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, 0 );
      emit fileTransferStateChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
      return;
    }
    // The last ack waits for the vault (onVoiceMessageCachePersistCompleted()).
    m_voiceAcksAwaitingVault.insert( message_id, PendingVoiceAck{ transfer.peerId, transfer.fileSize } );
    emit voiceMessageCachePersistRequested( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive,
      transfer.expectedContentHash, transfer.fileName, transfer.fileSize, QString(), bytes );
  } );
  watcher->setFuture( QtConcurrent::run( []( const QByteArray& data ) { return QCryptographicHash::hash( data, QCryptographicHash::Sha256 ); }, bytes ) );
}

void Core::activateResumedReceiveTransfer( const FileTransferRecord& record, VNumber peer_id )
{
  if( record.isVoiceMessage() && !isLegacyPeer( peer_id ) )
  {
    // Nothing of it outlived the pause or the restart: asked again from 0.
    activateReceiveInMemory( record, peer_id );
    return;
  }

  // Replaces any leftover previous session for the same message id, the
  // same defensive precedent as onFileTransferSendLookupCompleted().
  if( const auto existing_it = m_activeReceiveTransfers.find( record.messageId ); existing_it != m_activeReceiveTransfers.end() )
  {
    emit closeReceiveFileRequested( record.messageId );
    m_activeReceiveTransfers.erase( existing_it );
  }

  ActiveReceiveTransfer transfer;
  transfer.peerUuid = record.peerUuid;
  transfer.peerId = peer_id;
  transfer.fileSize = record.fileSize;
  transfer.bytesReceived = record.bytesCheckpoint;
  transfer.bytesAtStart = record.bytesCheckpoint;
  transfer.bytesCheckpointed = record.bytesCheckpoint;
  transfer.expectedContentHash = record.contentHash;
  transfer.fileName = record.fileName;
  transfer.firstChunkSeen = true; // already Transferring before the pause, not a fresh Offered->Transferring edge
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  transfer.isLegacy = isLegacyPeer( peer_id ); // the engine resumes from its own partial, see activateReceiveTransfer()
#endif
  transfer.localPath = record.localPath; // where it began, the download folder chosen then: never looked for elsewhere
  // **A checkpoint at the file size is verified here, never
  // re-requested**: the last chunk landed but the hash check did not
  // report before a pause or a crash. The sender has already marked its
  // row Completed and ignores a request for it, so asking would wait
  // for ever.
  if( !transfer.isLegacy && record.fileSize > 0 && record.bytesCheckpoint >= record.fileSize )
  {
    transfer.fileClosed = true;
    m_activeReceiveTransfers.insert( record.messageId, transfer );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "file transfer for message" << record.messageId << "already holds every byte -- verifying it instead of resuming";
    beginReceiveVerification( record.messageId );
    return;
  }

  transfer.awaitingResumeOpen = !transfer.isLegacy; // its request waits for the worker's report, below
  m_activeReceiveTransfers.insert( record.messageId, transfer );

  emit fileTransferStateChanged( record.messageId, record.peerUuid, record.direction, FileTransferState::Requesting );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "resumed file transfer for message" << record.messageId << "from checkpoint" << record.bytesCheckpoint;

  // Truncate the partial file down to the last confirmed checkpoint, or
  // to its own size if smaller, before continuing -- the on-disk tail
  // beyond it was never confirmed durable (see
  // fileTransferCheckpointChanged()'s own doc comment on why
  // bytesCheckpointed lags real writes). The request goes out on the
  // worker's report, from the offset it opened at
  // (onReceiveFileOpenedForResume()); a failure surfaces via
  // onReceiveFileOpenFailed().
  if( !transfer.isLegacy )
  {
    emit openReceiveFileForResumeRequested( record.messageId, transfer.localPath, record.bytesCheckpoint );
    return;
  }

  const FileTransferRequestPayload request_payload( record.messageId, record.bytesCheckpoint );
  post( peer_id, Message( Message::Type::FileTransferRequest, request_payload.toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::onReceiveFileOpenedForResume( const QUuid& message_id, FileSizeType offset )
{
  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() || it.value().fileClosed || !it.value().awaitingResumeOpen )
    return; // paused, canceled, failed or its peer gone meanwhile, or already answered: nothing asks for bytes now

  ActiveReceiveTransfer& transfer = it.value();
  transfer.awaitingResumeOpen = false;
  transfer.bytesReceived = offset;
  transfer.bytesAtStart = offset;
  const bool below_checkpoint = offset < transfer.bytesCheckpointed;
  if( below_checkpoint )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "partial file for message" << message_id << "holds" << offset << "bytes, below its checkpoint"
                        << transfer.bytesCheckpointed << "-- resuming from the bytes on disk";
    transfer.bytesCheckpointed = offset;
  }
  // Copies: a slot of the signals below may reach back into Core and move the hash's entries.
  const QUuid peer_uuid = transfer.peerUuid;
  const VNumber peer_id = transfer.peerId;
  const FileSizeType file_size = transfer.fileSize;

  if( below_checkpoint )
    emit fileTransferCheckpointChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, offset );
  emit fileTransferProgress( message_id, peer_uuid, FileTransferRecord::Direction::Receive, offset, file_size );

  // **Deliberately a retry**: this request comes from a stored row (a
  // retry, a resume after a restart or a reconnect), which the sender may
  // have ended already -- every byte acknowledged while this side's
  // checkpoint lagged, or a failure after the last ack. The sender serves
  // it whatever its row says, or says Unavailable; a plain request is only
  // the failover's live re-request, which must not reopen a finished send.
  FileTransferRequestPayload request_payload( message_id, offset );
  request_payload.setRetry( true );
  post( peer_id, Message( Message::Type::FileTransferRequest, request_payload.toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::onFileTransferCancelLookupCompleted( const FileTransferRecord& record )
{
  if( record.state == FileTransferState::None || record.state == FileTransferState::Canceled )
    return; // already gone, or already canceled -- nothing left to clean up

  const VNumber peer_id = resolveOrMintUserId( record.peerUuid );
  const QString local_path_to_delete = ( record.direction == FileTransferRecord::Direction::Receive ) ? record.localPath : QString();


  finalizeCancelFileTransfer( record.messageId, record.peerUuid, peer_id, record.direction, local_path_to_delete );
}

void Core::onFileTransferActiveRowsForPeerLoaded( VNumber peer_id, const QList<FileTransferRecord>& records )
{
  for( const FileTransferRecord& record : records )
  {
    if( record.direction == FileTransferRecord::Direction::Send && record.state == FileTransferState::Requesting && record.heldBy == FileTransferHold::None )
    {
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
      if( !isLegacyPeer( peer_id ) )
#endif
      {
        // This side's Resume may have died with the link, and a receiver held by it asks no more: said again, a receiver not held ignores it.
        const FileTransferControlPayload control_payload( record.messageId, FileTransferControlPayload::Action::Resume );
        post( peer_id, Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );
      }
    }
    if( record.heldBy != FileTransferHold::None )
      continue; // **A person's pause outlives the link**: it waits for that person
    if( record.direction != FileTransferRecord::Direction::Receive )
    {
      if( !primaryLinkIsBluetooth( peer_id ) )
        m_fruitlessTries.remove( PeerTransferKey( record.messageId, record.peerUuid ) ); // the network: a send's count starts over as a download's
      continue; // only the receiving side re-requests -- see resumeFileTransfer()'s own doc comment; a Send-side row just waits for that fresh request, indistinguishable from a first-time one
    }
    if( m_activeReceiveTransfers.contains( record.messageId ) || m_queuedFileTransferActivations.contains( PeerTransferKey( record.messageId, record.peerUuid ) ) )
      continue; // already streaming or waiting for a slot: a second connection's scan must not restart it from its checkpoint
    if( !fileTransferCanRunNow( peer_id, record.fileSize ) )
      continue; // too large for the Bluetooth link this peer came back on: Paused until a network link, as a disconnect left it
    const PeerTransferKey key( record.messageId, record.peerUuid );
    if( !primaryLinkIsBluetooth( peer_id ) )
      m_fruitlessTries.remove( key );
    else if( hasSpentItsTries( key ) )
      continue; // link after link lost with nothing gained: a person's Resume, or the network

    m_pausedFileTransferKeys.remove( key ); // about to become active again -- onFileTransferResumeLookupCompleted() re-derives everything from `record` itself, not this map
    if( record.state == FileTransferState::Accepted )
      qCDebug( lcCore ) << qPrintable( objectName() ) << "auto-activating restart-survived accepted file transfer" << record.messageId << "with reconnected user id" << peer_id;
    else
      qCDebug( lcCore ) << qPrintable( objectName() ) << "auto-resuming file transfer" << record.messageId << "with reconnected user id" << peer_id << "from checkpoint" << record.bytesCheckpoint;
    onFileTransferResumeLookupCompleted( record );
  }

  // What this side completed lately from the peer, acknowledged again: the
  // final ack may have died unread with the peer's last link, and the
  // sender's row then waits Paused for it. The failover to the links left
  // (failOverToRemainingLinks()) does the same for a link lost while
  // others remain.
  const User peer = m_userManager.findUser( peer_id );
  if( peer.status() != User::Online )
    return; // gone again while the rows were read: what waits for a link goes on asking for one
  resendFinalFileChunkAcksTo( peer_id );
  m_transfersAwaitingBluetooth.removeIf( [ &peer ]( const PeerTransferKey& key ) { return key.second == peer.privateUuid(); } );
}

void Core::askStalledDownloadsAgain()
{
  const qint64 now_msecs = m_monotonicClock.elapsed();
  const qint64 first_wait_msecs = std::max( 1, m_outboxConfig.fileTransferStallMsecs );
  const qint64 longest_wait_msecs = std::max<qint64>( first_wait_msecs, m_outboxConfig.fileTransferStallMaxMsecs );
  QList<QUuid> spent;
  for( auto it = m_activeReceiveTransfers.begin(); it != m_activeReceiveTransfers.end(); ++it )
  {
    ActiveReceiveTransfer& transfer = it.value();
    const bool can_move = !transfer.fileClosed && !transfer.isLegacy && !transfer.awaitingResumeOpen && !transfer.dyingForTest
        && m_userManager.findUser( transfer.peerId ).status() == User::Online && fileTransferCanRunNow( transfer.peerId, transfer.fileSize );
    if( !can_move || transfer.lastChunkAtMsecs < 0 )
    {
      transfer.lastChunkAtMsecs = now_msecs; // the wait starts once it could move
      transfer.stallAsks = 0;               // and so does the count: asks of separate stretches online never add up
      continue;
    }
    if( m_notRespondingUsers.contains( transfer.peerId ) )
      continue; // asked over a silent link it goes nowhere: it waits, its clock running, for a link that answers

    const qint64 wait_msecs = transfer.stallWaitMsecs > 0 ? transfer.stallWaitMsecs : first_wait_msecs;
    const qint64 silent_msecs = now_msecs - transfer.lastChunkAtMsecs;
    if( silent_msecs < wait_msecs )
      continue;

    // **Spent, never failed**: a sender holding the request behind its own
    // concurrency cap answers nothing until a slot frees, and a download
    // waiting behind big files on a slow link is no fault. The asks stop and
    // the download is set aside (setStalledDownloadAside()): Paused, its
    // slot given back, resumed at its peer's next link-up or by its person.
    const int asks_max = std::max( 1, m_outboxConfig.fileTransferStallAsksMax );
    if( transfer.stallAsks >= asks_max )
    {
      m_networkStats.noteFileTransferStallGivenUp();
      qCDebug( lcCore ) << qPrintable( objectName() ) << "download" << it.key() << "from user id" << transfer.peerId << "asked" << asks_max
                         << "times with no chunk -- set aside until a link comes up, its slot given back";
      spent.append( it.key() );
      continue;
    }

    qCDebug( lcCore ) << qPrintable( objectName() ) << "download" << it.key() << "from user id" << transfer.peerId << "had no chunk for"
                       << silent_msecs << "ms at" << transfer.bytesReceived << "of" << transfer.fileSize << "bytes over link"
                       << m_peerLinks.primaryLinkId( transfer.peerId ) << "-- asking again";
    const FileTransferRequestPayload request_payload( it.key(), transfer.bytesReceived );
    post( transfer.peerId, Message( Message::Type::FileTransferRequest, request_payload.toByteArray() ), SmartOutbox::Kind::Backlog );
    m_networkStats.noteFileTransferStallAsked();
    transfer.lastChunkAtMsecs = now_msecs;
    transfer.stallWaitMsecs = std::min( wait_msecs * 2, longest_wait_msecs );
    ++transfer.stallAsks;
  }
  for( const QUuid& message_id : std::as_const( spent ) )
    setStalledDownloadAside( message_id );
  if( !spent.isEmpty() )
    promoteQueuedFileTransferIfSlotFree();
}

void Core::closePausedReceive( const QUuid& message_id )
{
  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() )
    return;
  const ActiveReceiveTransfer& transfer = it.value();
  const QUuid peer_uuid = transfer.peerUuid;
  const FileSizeType bytes_received = transfer.bytesReceived;
  const bool has_news = !transfer.inMemory && !transfer.fileClosed && !transfer.awaitingResumeOpen && bytes_received > transfer.bytesCheckpointed;
  // Erased before the signals: a slot may reach back into Core.
  m_activeReceiveTransfers.erase( it );
  emit closeReceiveFileRequested( message_id );
  if( has_news )
    emit fileTransferCheckpointChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, bytes_received );
}

void Core::setStalledDownloadAside( const QUuid& message_id )
{
  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() )
    return;
  const PeerTransferKey key( message_id, it.value().peerUuid );
  closePausedReceive( message_id );
  m_pausedFileTransferKeys.insert( key, FileTransferRecord::Direction::Receive );
  m_downloadsSetAsideByStall.insert( key );
  // Held by nobody, as a lost link's: it resumes by itself, and a restart resumes it at the peer's reconnect.
  emit fileTransferStateChanged( message_id, key.second, FileTransferRecord::Direction::Receive, FileTransferState::Paused, FileTransferHold::None );
}

void Core::restartStallAsksOf( VNumber peer_id )
{
  for( auto it = m_activeReceiveTransfers.begin(); it != m_activeReceiveTransfers.end(); ++it )
  {
    if( it.value().peerId == peer_id )
      it.value().stallAsks = 0;
  }

  const User peer = m_userManager.findUser( peer_id );
  bool resumes = false;
  for( auto it = m_downloadsSetAsideByStall.begin(); it != m_downloadsSetAsideByStall.end(); )
  {
    if( !m_pausedFileTransferKeys.contains( *it ) )
    {
      it = m_downloadsSetAsideByStall.erase( it ); // resumed, cancelled, failed: set aside no more
      continue;
    }
    if( it->second == peer.privateUuid() )
    {
      resumes = true;
      it = m_downloadsSetAsideByStall.erase( it );
      continue;
    }
    ++it;
  }
  // The scan a reconnect runs: it resumes the rows nobody holds, and never one already streaming or queued.
  if( resumes && peer.isValid() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "a link to user id" << peer_id << "came up -- resuming the downloads set aside by their stall";
    emit fileTransferActiveRowsForPeerRequested( peer_id, peer.privateUuid() );
  }
}

bool Core::fileTransferCanRunNow( VNumber peer_id, FileSizeType file_size ) const
{
  if( isReachedOnlyThroughAnotherKey( peer_id ) )
    return false; // a stream to a link proving another key: none, until the pin's holder or the person's yes
  if( m_userManager.findUser( peer_id ).isE2eKeyChangeUnconfirmed() )
    return false; // nor to a replaced key the person has not confirmed yet
  if( primaryLinkIsBluetooth( peer_id ) )
    return file_size <= c_maxBluetoothFileTransferBytes;
  return m_networkReachableUsers.contains( peer_id );
}

int Core::rerequestActiveReceiveTransfersFrom( VNumber user_id )
{
  int rerequested = 0;
  for( auto it = m_activeReceiveTransfers.cbegin(); it != m_activeReceiveTransfers.cend(); ++it )
  {
    const ActiveReceiveTransfer& transfer = it.value();
    // One awaiting its reopen asks on the worker's report, from the bytes
    // on disk.
    if( transfer.peerId != user_id || transfer.fileClosed || transfer.isLegacy || transfer.awaitingResumeOpen || !fileTransferCanRunNow( user_id, transfer.fileSize ) )
      continue;

    const FileTransferRequestPayload request_payload( it.key(), transfer.bytesReceived );
    post( user_id, Message( Message::Type::FileTransferRequest, request_payload.toByteArray() ), SmartOutbox::Kind::Backlog );
    ++rerequested;
  }
  return rerequested;
}

void Core::resendFinalFileChunkAcksTo( VNumber user_id )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( user_id ) )
    return; // the old engine never reads a FileChunkAck
#endif
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() )
    return;

  const int days = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_finalAckResendDaysSettingsKey ), c_defaultFinalAckResendDays ).toInt() : c_defaultFinalAckResendDays;
  emit fileTransferCompletedDownloadsRequested( user_id, user.privateUuid(), days );
}

void Core::onFileTransferCompletedDownloadsLoaded( VNumber peer_id, const QList<FileTransferRecord>& records )
{
  if( m_userManager.findUser( peer_id ).status() != User::Online )
    return; // gone again: the next connection asks anew

  int acknowledged = 0;
  for( const FileTransferRecord& record : records )
  {
    if( record.direction != FileTransferRecord::Direction::Receive || record.state != FileTransferState::Completed )
      continue;
    sendToReachablePeer( peer_id, Message( Message::Type::FileChunkAck, FileChunkAckPayload( record.messageId, record.fileSize ).toByteArray() ) );
    ++acknowledged;
  }

  if( acknowledged > 0 )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "acknowledging" << acknowledged << "completed download(s) again to user id" << peer_id;
}

void Core::collectFileTransferLookup( VNumber peer_id, FileTransferRecord::Direction direction, const QUuid& message_id, FileSizeType offset )
{
  const bool collecting = m_fileTransferLookups.hasCollected();
  const FileTransferLookupBatcher::Outcome outcome = m_fileTransferLookups.add( peer_id, direction, message_id, offset );
  if( outcome == FileTransferLookupBatcher::Outcome::Dropped )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "too many file transfer row reads pending for user id" << peer_id << "-- not reading message" << message_id
                       << "(" << m_fileTransferLookups.droppedCount() << "dropped so far )";
    return;
  }

  if( outcome == FileTransferLookupBatcher::Outcome::Collected && !collecting )
    QTimer::singleShot( FileTransferLookupBatcher::c_collectWindowMsecs, this, [ this ]() { flushFileTransferLookups(); } );
}

void Core::flushFileTransferLookups()
{
  const QList<FileTransferLookupBatcher::Batch> batches = m_fileTransferLookups.takeCollected();
  for( const FileTransferLookupBatcher::Batch& batch : batches )
  {
    const User user = m_userManager.findUser( batch.peerId );
    if( !user.isValid() )
    {
      static_cast<void>( m_fileTransferLookups.answered( batch.peerId, batch.direction, batch.messageIds ) );
      continue;
    }
    emit fileTransferRowsLookupRequested( batch.peerId, user.privateUuid(), batch.direction, batch.messageIds );
  }
}

void Core::onFileTransferRowsLookupCompleted( VNumber peer_id, FileTransferRecord::Direction direction, const QList<QUuid>& message_ids,
                                              const QList<FileTransferRecord>& records )
{
  const QHash<QUuid, FileSizeType> acked_offsets = m_fileTransferLookups.answered( peer_id, direction, message_ids );

  for( const FileTransferRecord& record : records )
  {
    if( record.direction != direction )
      continue;

    // A chunk for a download this side completed: its sender waits for the
    // final ack.
    if( direction == FileTransferRecord::Direction::Receive )
    {
      if( record.state == FileTransferState::Completed && m_userManager.findUser( peer_id ).status() == User::Online
          && !m_activeReceiveTransfers.contains( record.messageId ) )
      {
        qCDebug( lcCore ) << qPrintable( objectName() ) << "user id" << peer_id << "streams message" << record.messageId << "completed here -- acknowledging it in full again";
        sendToReachablePeer( peer_id, Message( Message::Type::FileChunkAck, FileChunkAckPayload( record.messageId, record.fileSize ).toByteArray() ) );
      }
      continue;
    }

    const PeerTransferKey key( record.messageId, record.peerUuid );
    if( record.state == FileTransferState::Completed )
    {
      rememberEndedSend( key ); // its next ack costs no read
      continue;
    }
    if( m_endedSendKeys.contains( key ) )
      continue; // completed or canceled while its row was read

    // Every byte acknowledged by the receiver, which sends that only for a
    // download it verified: the send is over, however it was paused.
    const bool unfinished = record.state == FileTransferState::Requesting || record.state == FileTransferState::Transferring
                            || record.state == FileTransferState::Paused;
    if( !unfinished || acked_offsets.value( record.messageId, 0 ) < record.fileSize || m_activeSendTransfers.contains( key ) )
      continue; // active again meanwhile: that session's own acks decide

    m_pausedFileTransferKeys.remove( key );
    QueuedFileTransferActivation superseded;
    static_cast<void>( takeQueuedFileTransferActivation( key, superseded ) ); // a request that crossed the ack, queued for a slot, must not reopen it

    ActiveSendTransfer completed;
    completed.peerUuid = record.peerUuid;
    completed.peerId = peer_id;
    completed.fileSize = record.fileSize;
    completed.nextOffsetToSend = record.fileSize;
    completed.lastAckedOffset = record.fileSize;
    completed.contentHash = record.contentHash;
    completed.localPath = record.localPath;
    completed.fileName = record.fileName;
    completed.vaultKind = record.vaultKind;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "message" << record.messageId << "not streaming, acknowledged in full by user id" << peer_id << "-- its row was"
                       << static_cast<int>( record.state );
    emit fileTransferProgress( record.messageId, record.peerUuid, FileTransferRecord::Direction::Send, record.fileSize, record.fileSize );
    finishSentFile( key, completed, peer_id );
  }
}

void Core::rememberEndedSend( const PeerTransferKey& key )
{
  m_sendsAskedSinceLostLink.remove( key );
  m_requestsNotedAtLinkLoss.remove( key );
  m_fruitlessTries.remove( key );
  if( m_endedSendKeys.contains( key ) )
    return;

  const int remembered = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_endedSendsRememberedSettingsKey ), c_defaultEndedSendsRemembered ).toInt() : c_defaultEndedSendsRemembered;
  while( !m_endedSendKeysOrder.isEmpty() && m_endedSendKeysOrder.size() >= remembered )
    m_endedSendKeys.remove( m_endedSendKeysOrder.takeFirst() );
  if( remembered <= 0 )
    return;

  m_endedSendKeys.insert( key );
  m_endedSendKeysOrder.append( key );
}

void Core::pauseFileTransfersForDisconnectedPeer( VNumber user_id )
{
  pauseFileTransfersOf( user_id, true );
}

void Core::pauseFileTransfersOf( VNumber user_id, bool small_ones_go_on_over_bluetooth )
{
  int paused_count = 0;

  // The network is gone, but a small transfer to a peer still linked over
  // Bluetooth keeps going there (re-requested by the failover of its link).
  const bool bluetooth_remains = small_ones_go_on_over_bluetooth && m_bluetoothReachableUsers.contains( user_id );
  const auto continues_over_bluetooth = [ bluetooth_remains ]( FileSizeType file_size )
  {
    return bluetooth_remains && file_size <= c_maxBluetoothFileTransferBytes;
  };

  // A peer still linked over Bluetooth keeps its count: what it asked
  // there can still be served there.
  if( !bluetooth_remains )
    countLinkLossOf( user_id );

  const QList<PeerTransferKey> send_keys = m_activeSendTransfers.keys();
  for( const PeerTransferKey& key : send_keys )
  {
    const auto it = m_activeSendTransfers.find( key );
    if( it == m_activeSendTransfers.end() || it.value().peerId != user_id || continues_over_bluetooth( it.value().fileSize ) )
      continue;

    const FileSizeType file_size = it.value().fileSize;
    if( small_ones_go_on_over_bluetooth )
    {
      // A voice message counts whatever it got: its receiver keeps it in memory and asks from 0 again.
      const bool kept_something = it.value().vaultKind != VaultKind::Voice && it.value().lastAckedOffset > it.value().ackedAtStart;
      if( m_sendsAskedSinceLostLink.remove( key ) || kept_something )
        noteTryOverLostLink( key, kept_something );
    }
    emit closeSendFileRequested( key.first, key.second );
    m_activeSendTransfers.erase( it );
    m_pausedFileTransferKeys.insert( key, FileTransferRecord::Direction::Send );
    if( small_ones_go_on_over_bluetooth )
      notePausedByLostLink( key, file_size );
    emit fileTransferStateChanged( key.first, key.second, FileTransferRecord::Direction::Send, FileTransferState::Paused );
    ++paused_count;
  }

  // **A request is a try, served yet or not**: a request waits while the
  // original is hashed again, and several merge into one serve, so a send
  // active at the loss is not each try of the receiver's. What this peer
  // asked over the link just lost and was not served on it counts here; a
  // send going on over Bluetooth keeps its own.
  if( small_ones_go_on_over_bluetooth )
  {
    const QUuid peer_uuid = m_userManager.findUser( user_id ).privateUuid();
    QList<PeerTransferKey> asked; // taken out first: noteTryOverLostLink() prunes the set
    for( const PeerTransferKey& key : std::as_const( m_sendsAskedSinceLostLink ) )
    {
      if( key.second == peer_uuid && !m_activeSendTransfers.contains( key ) )
        asked.append( key );
    }
    for( const PeerTransferKey& key : asked )
    {
      m_sendsAskedSinceLostLink.remove( key );
      noteTryOverLostLink( key, false );
    }
  }

  const QList<QUuid> receive_message_ids = m_activeReceiveTransfers.keys();
  for( const QUuid& message_id : receive_message_ids )
  {
    const auto it = m_activeReceiveTransfers.find( message_id );
    if( it == m_activeReceiveTransfers.end() || it.value().peerId != user_id || continues_over_bluetooth( it.value().fileSize ) )
      continue;

    // **Deliberately not paused once every byte is on disk**: the hash
    // check that runs now is local and needs no peer, and pausing here
    // would drop its result -- the row would stay Paused at a checkpoint
    // equal to the file size, asking for bytes a sender already Completed.
    if( it.value().fileClosed )
      continue;

    const QUuid peer_uuid = it.value().peerUuid;
    const FileSizeType file_size = it.value().fileSize;
    if( small_ones_go_on_over_bluetooth )
      noteTryOverLostLink( PeerTransferKey( message_id, peer_uuid ), !it.value().inMemory && it.value().bytesReceived > it.value().bytesAtStart );
    closePausedReceive( message_id );
    m_pausedFileTransferKeys.insert( PeerTransferKey( message_id, peer_uuid ), FileTransferRecord::Direction::Receive );
    if( small_ones_go_on_over_bluetooth )
      notePausedByLostLink( PeerTransferKey( message_id, peer_uuid ), file_size );
    emit fileTransferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, FileTransferState::Paused );
    ++paused_count;
  }

  // **Its key changed: the ones waiting for a slot too**, Paused as the peer's own Pause takes a queued one -- promoted
  // at the next free slot they would stream to the new key with no request from it. A lost link's queued ones wait
  // for their slot and their link as before.
  if( !small_ones_go_on_over_bluetooth )
  {
    const QList<PeerTransferKey> queued_keys = m_queuedFileTransferOrder;
    for( const PeerTransferKey& key : queued_keys )
    {
      const auto queued_it = m_queuedFileTransferActivations.constFind( key );
      if( queued_it == m_queuedFileTransferActivations.constEnd() || queued_it.value().peerId != user_id )
        continue;
      QueuedFileTransferActivation queued;
      static_cast<void>( takeQueuedFileTransferActivation( key, queued ) );
      m_pausedFileTransferKeys.insert( key, queued.direction );
      emit fileTransferStateChanged( key.first, key.second, queued.direction, FileTransferState::Paused );
      ++paused_count;
    }
  }

  if( paused_count > 0 )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "auto-paused" << paused_count << "file transfer(s) for user id" << user_id
                       << ( small_ones_go_on_over_bluetooth ? "-- disconnected" : "-- its key changed" );
}

void Core::countLinkLossOf( VNumber user_id )
{
  const quint64 losses = ++m_linkLossesOf[ user_id ];
  // A note older than the link just lost is a request whose row was never
  // served nor refused (no row, a pause of this person's): dropped, unless
  // the original or the vault is still being found for it.
  const QUuid peer_uuid = m_userManager.findUser( user_id ).privateUuid();
  m_requestsNotedAtLinkLoss.removeIf( [ this, &peer_uuid, losses ]( const QHash<PeerTransferKey, quint64>::iterator& noted )
  {
    return noted.key().second == peer_uuid && noted.value() + 1 < losses && !m_sendRecoveries.contains( noted.key() );
  } );
}

void Core::notePausedByLostLink( const PeerTransferKey& key, FileSizeType file_size )
{
  m_transfersPausedByLostLink.insert( key );
  if( file_size <= c_maxBluetoothFileTransferBytes && !hasSpentItsTries( key ) )
    m_transfersAwaitingBluetooth.insert( key );
}

void Core::noteTryOverLostLink( const PeerTransferKey& key, bool kept_something )
{
  dropTriesOfEndedTransfers();
  if( kept_something )
  {
    m_fruitlessTries.remove( key );
    return;
  }
  const int tries = ++m_fruitlessTries[ key ];
  if( hasSpentItsTries( key ) )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "transfer of message" << key.first << "with" << key.second << "lost" << tries << "link(s) in a row with nothing gained -- no more over Bluetooth by itself";
}

void Core::dropTriesOfEndedTransfers()
{
  const auto has_ended = [ this ]( const PeerTransferKey& key )
  {
    return !m_pausedFileTransferKeys.contains( key ) && !m_activeReceiveTransfers.contains( key.first ) && !m_activeSendTransfers.contains( key )
           && !m_sendRecoveries.contains( key );
  };
  m_fruitlessTries.removeIf( [ &has_ended ]( const QHash<PeerTransferKey, int>::iterator& tries ) { return has_ended( tries.key() ); } );
  m_sendsAskedSinceLostLink.removeIf( has_ended );
}

bool Core::hasSpentItsTries( const PeerTransferKey& key ) const
{
  return m_fruitlessTries.value( key, 0 ) >= std::max( 1, m_outboxConfig.fileTransferFruitlessTriesMax );
}

bool Core::hasTransferAwaitingBluetooth( const User& user )
{
  // Resumed, cancelled, failed, or held by a person now: paused by its link no more.
  m_transfersAwaitingBluetooth.removeIf( [ this ]( const PeerTransferKey& key ) { return !m_pausedFileTransferKeys.contains( key ) || !m_transfersPausedByLostLink.contains( key ); } );
  return std::ranges::any_of( m_transfersAwaitingBluetooth, [ &user ]( const PeerTransferKey& key ) { return key.second == user.privateUuid(); } );
}

void Core::askLinkForTransfersPausedByItsLoss( const User& user, const NetworkAddress& heard_address )
{
  if( m_transfersPausedByLostLink.isEmpty() || m_networkReachableUsers.contains( user.id() ) )
    return;

  bool is_wanted = false;
  for( auto it = m_transfersPausedByLostLink.begin(); it != m_transfersPausedByLostLink.end(); )
  {
    if( !m_pausedFileTransferKeys.contains( *it ) )
    {
      it = m_transfersPausedByLostLink.erase( it ); // resumed, cancelled, failed: paused by its link no more
      continue;
    }
    is_wanted = is_wanted || it->second == user.privateUuid();
    ++it;
  }
  if( !is_wanted )
    return;

  // Where it is heard now, fresher than the address of the link that died.
  if( isShareableAddress( heard_address ) )
    m_relayRoutingTable.noteLastAddress( user.privateUuid(), heard_address );
  if( user.status() != User::Online )
    requestDialForQueuedMessages( user.id() );
  else if( !isUserBlocked( user.privateUuid() ) )
    dialLastAddressForQueuedMessages( user ); // online over Bluetooth, which is exactly what this row cannot use
}

void Core::loadPersistedActiveFileTransfers( const QList<FileTransferRecord>& records )
{
  for( const FileTransferRecord& record : records )
  {
    const PeerTransferKey key( record.messageId, record.peerUuid );
    m_pausedFileTransferKeys.insert( key, record.direction );
    if( record.heldBy == FileTransferHold::None )
      notePausedByLostLink( key, record.fileSize ); // a person's pause asks for no link
  }

  if( !records.isEmpty() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded" << records.size() << "in-flight file transfer row(s) from a previous session, resumable once their peer reconnects";
}

void Core::loadPersistedPendingFileOffers( const QList<FileTransferRecord>& records )
{
  for( const FileTransferRecord& record : records )
    m_pendingIncomingFileOffers.insert( record.messageId, record );

  if( !records.isEmpty() )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "loaded" << records.size() << "pending incoming file offer(s) from a previous session";
}

QUuid Core::requestFileTransfers( const QUuid& message_id_filter )
{
  const QUuid request_id = QUuid::createUuid();
  emit fileTransferListRequested( request_id, message_id_filter );
  return request_id;
}

void Core::sweepExpiredFileTransferOffers()
{
  const int ttl_days = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_offerTtlDaysSettingsKey ), c_defaultOfferTtlDays ).toInt()
    : c_defaultOfferTtlDays;

  if( ttl_days <= 0 )
    return; // disabled -- same opt-out convention removeInactiveUsers()'s own inactiveUserDays() already established

  // Active days, not calendar days -- see this method's own doc
  // comment and ActiveDayCalendar's class comment. noteActiveDay()
  // has already run on this same tick, right before
  // removeInactiveUsers() (Core::onTickEvent()).
  emit fileTransferOfferSweepRequested( m_activeDayCalendar.today(), ttl_days );
}

void Core::onFileTransferOfferSweepLoaded( const QList<FileTransferRecord>& expired_records )
{
  QHash<QUuid, QList<QUuid>> expired_copies; // a reduced or converted picture's rows, by message: their copy may go
  for( const FileTransferRecord& record : expired_records )
  {
    if( record.vaultKind == VaultKind::Reduced || record.vaultKind == VaultKind::Converted )
      expired_copies[ record.messageId ].append( record.peerUuid );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "file transfer offer" << qPrintable( record.messageId.toString( QUuid::WithoutBraces ) ) << "to peer" << qPrintable( record.peerUuid.toString( QUuid::WithoutBraces ) ) << "expired -- past its own TTL, never accepted";

    emit fileTransferStateChanged( record.messageId, record.peerUuid, FileTransferRecord::Direction::Send, FileTransferState::Failed );

    // See this method's own doc comment for why the recipient's own
    // private chat, not any group the original offer may have gone
    // through.
    const VNumber recipient_id = resolveOrMintUserId( record.peerUuid );
    sendAutoResponseChatMessage( recipient_id, QUuid(), recipient_id,
      tr( "It was not possible to deliver the file \"%1\" -- the offer has expired." ).arg( record.fileName ) );

  }
  for( auto it = expired_copies.cbegin(); it != expired_copies.cend(); ++it )
    emit createdCopyReleaseCheckRequested( it.key(), it.value() );
}

void Core::onVoiceMessageCachePersistCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction,
  const QByteArray& content_hash, const QString& file_name, FileSizeType file_size, const QString& temp_path_to_remove_on_success, bool ok )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A 5.x's note: its last chunk confirmed only now, kept or not.
  const bool settles_legacy = direction == FileTransferRecord::Direction::Receive && m_legacyVoicesReceivedInMemory.remove( message_id );
  const ChatMessageAttachment legacy_converted = m_legacyVoicesConverted.take( message_id );
  if( settles_legacy )
  {
    if( ok && !legacy_converted.fileName.isEmpty() )
      emit chatMessageVoiceConverted( message_id, legacy_converted );
    emit legacyVoiceReceiveSettled( message_id, peer_uuid, ok );
  }
#endif
  if( !ok )
  {
    m_voiceAcksAwaitingVault.remove( message_id ); // never acknowledged whole: the sender may offer it again
    qCWarning( lcCore ) << qPrintable( objectName() ) << "failed to persist voice message" << message_id << "into beecache.db -- marking Failed";
    if( direction == FileTransferRecord::Direction::Send )
    {
      m_endedSendKeys.remove( PeerTransferKey( message_id, peer_uuid ) ); // Failed stays requestable
      m_endedSendKeysOrder.removeOne( PeerTransferKey( message_id, peer_uuid ) );
    }
    emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Failed );
    return;
  }

  if( !temp_path_to_remove_on_success.isEmpty() )
    QFile::remove( temp_path_to_remove_on_success );
  if( direction == FileTransferRecord::Direction::Receive )
  {
    // An in-memory note acknowledged whole only now that the vault holds it.
    if( const auto pending = m_voiceAcksAwaitingVault.constFind( message_id ); pending != m_voiceAcksAwaitingVault.constEnd() )
    {
      const FileChunkAckPayload ack_payload( message_id, pending.value().fileSize );
      sendToReachablePeer( pending.value().peerId, Message( Message::Type::FileChunkAck, ack_payload.toByteArray() ) );
      m_voiceAcksAwaitingVault.erase( pending );
    }
  }

  FileTransferRecord record;
  record.messageId = message_id;
  record.peerUuid = peer_uuid;
  record.direction = direction;
  record.fileName = file_name;
  record.contentHash = content_hash;
  record.fileSize = file_size;
  record.bytesCheckpoint = file_size;
  record.state = FileTransferState::Completed;
  record.updatedAt = m_clockGuard.nowUtc();
  record.vaultKind = VaultKind::Voice;
  // localPath deliberately left empty -- see FileTransferRecord::vaultKind's
  // own doc comment: once vaulted, there is no real file left on disk to
  // point to, on either side of the transfer; VoicePlaybackController
  // fetches the bytes by content hash instead (requestVoiceMessagePlaybackBytes()).

  emit fileTransferRecordChanged( record );
  if( direction == FileTransferRecord::Direction::Receive )
    emit fileTransferCheckpointChanged( message_id, peer_uuid, direction, file_size );
  emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Completed );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "voice message" << message_id << "persisted to beecache.db and marked Completed";
}

void Core::requestVoiceMessagePlaybackBytes( const QByteArray& content_hash )
{
  emit voiceMessagePlaybackFetchRequested( content_hash );
}

void Core::onVoiceMessagePlaybackFetchCompleted( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok )
{
  emit voiceMessagePlaybackBytesReady( content_hash, plaintext_bytes, ok );
}

void Core::storeAttachmentThumbnail( const QByteArray& content_hash, const QByteArray& thumbnail_bytes )
{
  if( content_hash.isEmpty() || thumbnail_bytes.isEmpty() )
    return;
  emit attachmentThumbnailStoreRequested( content_hash, thumbnail_bytes );
}

void Core::requestAttachmentThumbnail( const QByteArray& content_hash )
{
  emit attachmentThumbnailFetchRequested( content_hash );
}

void Core::onAttachmentThumbnailFetchCompleted( const QByteArray& content_hash, const QByteArray& thumbnail_bytes, bool ok )
{
  emit attachmentThumbnailReady( content_hash, thumbnail_bytes, ok );
}

void Core::finishSentFile( const PeerTransferKey& key, const ActiveSendTransfer& transfer, VNumber peer_user_id )
{
  const QUuid& message_id = key.first;
  rememberEndedSend( key ); // a request or an ack read before Completed is written must not reopen or finish it again
  qCDebug( lcCore ) << qPrintable( objectName() ) << "message" << message_id << "fully acknowledged by user id" << peer_user_id << "-- marking Completed";
  emit fileTransferStateChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Send, FileTransferState::Completed );
  if( transfer.vaultKind == VaultKind::Reduced || transfer.vaultKind == VaultKind::Converted )
    emit createdCopyReleaseCheckRequested( message_id, {} ); // queued behind Completed: the copy goes once every row is settled
  emit closeSendFileRequested( key.first, key.second );
  m_activeSendTransfers.remove( key );
}

void Core::finishReceivedFile( const QUuid& message_id, const ActiveReceiveTransfer& transfer )
{
  if( transfer.isVoiceMessage )
  {
    // Never moved to fileTransferDestinationFolderPath() (Downloads): the
    // whole point of a voice note is that its bytes end up encrypted in
    // beecache.db instead, never sitting in plaintext on the general
    // filesystem. The temp file at transfer.localPath is read once here,
    // then deleted once onVoiceMessageCachePersistCompleted() confirms the
    // vault write actually landed -- left in place on failure.
    QFile source_file( transfer.localPath );
    if( !source_file.open( QIODevice::ReadOnly ) )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "received voice message" << message_id << "could not be reopened for vaulting:" << source_file.errorString();
      emit fileTransferStateChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
      return;
    }
    const QByteArray plaintext_bytes = source_file.readAll();
    source_file.close();
    emit voiceMessageCachePersistRequested( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive,
      transfer.expectedContentHash, transfer.fileName, transfer.fileSize, transfer.localPath, plaintext_bytes );
    return;
  }

  // Renamed in place: the partial is already in the folder it was named
  // for. Its name taken meanwhile by another file, the next free one in
  // the same folder -- one file system still, never a copy.
  QString destination_path = FileTransferDestination::finalPathOf( transfer.localPath );
  if( destination_path.isEmpty() )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "message" << message_id << "completed at" << qPrintable( LogText::path( transfer.localPath ) ) << "-- not a partial, left where it is";
    emit fileTransferStateChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
    return;
  }
  const QString destination_folder = QFileInfo( transfer.localPath ).absolutePath();
  if( QFileInfo::exists( destination_path ) )
    destination_path = FileTransferDestination::uniquePath( destination_folder, transfer.fileName );
  if( destination_path.isEmpty() )
  {
    // A name no sanitizing made safe: refused, never saved elsewhere; the received bytes go with it.
    qCWarning( lcCore ) << qPrintable( objectName() ) << "message" << message_id << "received a file whose name leads outside" << qPrintable( LogText::path( destination_folder ) ) << "-- refused";
    emit discardReceiveFileRequested( message_id, transfer.localPath );
    emit fileTransferStateChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
    return;
  }

  // A rename that fails keeps the known-good bytes where they are for a
  // retry -- a save-location problem is no reason to discard them.
  if( !QFile::rename( transfer.localPath, destination_path ) )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "message" << message_id << "received successfully but could not be renamed to" << qPrintable( LogText::path( destination_path ) );
    emit fileTransferSaveFailed( message_id, transfer.peerUuid, destination_folder );
    emit fileTransferStateChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Failed );
    return;
  }

  qCDebug( lcCore ) << qPrintable( objectName() ) << "message" << message_id << "received successfully -- saved to" << qPrintable( LogText::path( destination_path ) );
  DownloadOriginMark::markFromOutside( destination_path ); // the one place a received file becomes itself

  FileTransferRecord record;
  record.messageId = message_id;
  record.peerUuid = transfer.peerUuid;
  record.direction = FileTransferRecord::Direction::Receive;
  record.localPath = destination_path;
  // Taken after the mark: what tells this file from another put at its path since.
  record.savedModifiedMsecs = SavedFileIdentity::modifiedMsecsOf( destination_path );
  record.savedFileId = SavedFileIdentity::fileIdOf( destination_path );
  record.fileName = transfer.fileName;
  record.contentHash = transfer.expectedContentHash;
  record.fileSize = transfer.fileSize;
  record.bytesCheckpoint = transfer.fileSize;
  record.state = FileTransferState::Completed;
  record.updatedAt = m_clockGuard.nowUtc();
  emit fileTransferRecordChanged( record );
  emit fileTransferCheckpointChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, transfer.fileSize );
  emit fileTransferStateChanged( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, FileTransferState::Completed );
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
bool Core::legacySendTransferIsActive( const PeerTransferKey& key )
{
  if( m_activeSendTransfers.contains( key ) )
    return true;

  const auto offer = m_legacySendOffers.constFind( key );
  if( offer != m_legacySendOffers.constEnd() )
  {
    activateLegacySendTransfer( offer.value(), resolveOrMintUserId( key.second ) );
    return true;
  }

  // After a restart the row is only in the database: one lookup, the
  // reports meanwhile parked in m_pendingLegacySendReports.
  if( !m_pendingLegacySendReports.contains( key ) )
  {
    m_pendingLegacySendReports.insert( key, PendingLegacySendReport() );
    emit fileTransferLookupRequested( key.first, key.second, FileTransferRecord::Direction::Send, resolveOrMintUserId( key.second ), 0 );
  }
  return false;
}

void Core::activateLegacySendTransfer( const FileTransferRecord& record, VNumber requester_id )
{
  const PeerTransferKey key( record.messageId, record.peerUuid );
  m_legacySendOffers.insert( key, record );

  if( !m_activeSendTransfers.contains( key ) )
  {
    ActiveSendTransfer transfer;
    transfer.peerUuid = record.peerUuid;
    transfer.peerId = requester_id;
    transfer.fileSize = record.fileSize;
    transfer.nextOffsetToSend = record.bytesCheckpoint;
    transfer.lastAckedOffset = record.bytesCheckpoint;
    transfer.ackedAtStart = record.bytesCheckpoint;
    transfer.contentHash = record.contentHash;
    transfer.localPath = record.localPath;
    transfer.fileName = record.fileName;
    transfer.vaultKind = record.vaultKind;
    transfer.isLegacy = true;
    m_activeSendTransfers.insert( key, transfer );
    m_pausedFileTransferKeys.remove( key );
    emit fileTransferStateChanged( record.messageId, record.peerUuid, FileTransferRecord::Direction::Send, FileTransferState::Requesting );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "legacy engine serves message" << qPrintable( record.messageId.toString( QUuid::WithoutBraces ) ) << "to user id" << requester_id;
  }

  const auto pending = m_pendingLegacySendReports.find( key );
  if( pending == m_pendingLegacySendReports.end() )
    return;
  const PendingLegacySendReport report = pending.value();
  m_pendingLegacySendReports.erase( pending );
  if( report.state != FileTransferState::None )
    onLegacyFileTransferStateChanged( key.first, key.second, FileTransferRecord::Direction::Send, report.state );
  if( report.bytesTransferred > 0 )
    onLegacyFileTransferProgress( key.first, key.second, FileTransferRecord::Direction::Send, report.bytesTransferred );
  if( report.completed )
    onLegacyFileTransferCompleted( key.first, key.second, FileTransferRecord::Direction::Send, report.completedPath );
}

void Core::onLegacyFileTransferStateChanged( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state )
{
  const PeerTransferKey key( message_id, peer_uuid );
  if( direction == FileTransferRecord::Direction::Send )
  {
    if( !m_activeSendTransfers.contains( key ) )
    {
      if( const auto pending = m_pendingLegacySendReports.find( key ); pending != m_pendingLegacySendReports.end() )
      {
        pending.value().state = state; // the row is being looked up: the latest state wins when it is back
        return;
      }
      // A stop reported for a transfer Core already stopped (its own pause,
      // or a repeated report) activates nothing.
      if( state == FileTransferState::Canceled )
      {
        m_legacySendOffers.remove( key );
        return;
      }
      if( state == FileTransferState::Paused || state == FileTransferState::Failed )
        return;
      if( !legacySendTransferIsActive( key ) )
      {
        m_pendingLegacySendReports[ key ].state = state;
        return;
      }
    }

    switch( state )
    {
    case FileTransferState::Transferring:
      emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Transferring );
      return;
    case FileTransferState::Paused:
      if( m_activeSendTransfers.remove( key ) )
      {
        m_pausedFileTransferKeys.insert( key, direction );
        emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Paused );
        promoteQueuedFileTransferIfSlotFree();
      }
      return;
    case FileTransferState::Failed:
      if( m_activeSendTransfers.remove( key ) )
      {
        emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Failed );
        promoteQueuedFileTransferIfSlotFree();
      }
      return;
    case FileTransferState::Canceled:
      m_activeSendTransfers.remove( key );
      m_legacySendOffers.remove( key );
      promoteQueuedFileTransferIfSlotFree();
      return;
    default:
      return; // Requesting is announced by activateLegacySendTransfer(); Completed comes as onLegacyFileTransferCompleted()
    }
  }

  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() || it.value().peerUuid != peer_uuid || !it.value().isLegacy )
    return;

  switch( state )
  {
  case FileTransferState::Transferring:
    if( !it.value().firstChunkSeen )
    {
      it.value().firstChunkSeen = true;
      emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Transferring );
    }
    return;
  case FileTransferState::Paused:
    m_activeReceiveTransfers.erase( it );
    m_pausedFileTransferKeys.insert( key, direction );
    emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Paused );
    promoteQueuedFileTransferIfSlotFree();
    return;
  case FileTransferState::Failed:
    m_activeReceiveTransfers.erase( it );
    emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Failed );
    promoteQueuedFileTransferIfSlotFree();
    return;
  case FileTransferState::Canceled:
    m_activeReceiveTransfers.erase( it ); // Core's own cancel already removed the row
    promoteQueuedFileTransferIfSlotFree();
    return;
  default:
    return; // Requesting was announced on accept; Completed comes as onLegacyFileTransferCompleted()
  }
}

void Core::onLegacyFileTransferProgress( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, qint64 bytes_transferred )
{
  const PeerTransferKey key( message_id, peer_uuid );
  if( direction == FileTransferRecord::Direction::Send )
  {
    if( !legacySendTransferIsActive( key ) )
    {
      m_pendingLegacySendReports[ key ].bytesTransferred = bytes_transferred;
      return;
    }
    const auto it = m_activeSendTransfers.find( key );
    if( it == m_activeSendTransfers.end() )
      return;
    ActiveSendTransfer& transfer = it.value();
    transfer.lastAckedOffset = std::min( static_cast<FileSizeType>( bytes_transferred ), transfer.fileSize );
    transfer.nextOffsetToSend = transfer.lastAckedOffset;
    emit fileTransferProgress( message_id, peer_uuid, direction, transfer.lastAckedOffset, transfer.fileSize );
    return;
  }

  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() || it.value().peerUuid != peer_uuid || !it.value().isLegacy )
    return;
  ActiveReceiveTransfer& transfer = it.value();
  const bool first_chunk = !transfer.firstChunkSeen;
  transfer.firstChunkSeen = true;
  transfer.bytesReceived = std::min( static_cast<FileSizeType>( bytes_transferred ), transfer.fileSize );

  // The same checkpoint cadence as onChunkWriteCompleted(): the engine's
  // partial is on disk at every report, so only the row lags.
  const int checkpoint_interval = ( mp_settings != Q_NULLPTR )
    ? mp_settings->value( QLatin1String( c_checkpointIntervalSettingsKey ), c_defaultCheckpointInterval ).toInt() : c_defaultCheckpointInterval;
  ++transfer.chunksSinceLastCheckpoint;
  // A voice note downloads into memory and asks again from 0: nothing to checkpoint.
  const bool makes_checkpoint = !transfer.isVoiceMessage && ( transfer.bytesReceived >= transfer.fileSize || transfer.chunksSinceLastCheckpoint >= checkpoint_interval );
  if( makes_checkpoint )
  {
    transfer.chunksSinceLastCheckpoint = 0;
    transfer.bytesCheckpointed = transfer.bytesReceived;
  }
  // Copies: a slot of the signals below may reach back into Core and move the hash's entries.
  const FileSizeType bytes_received = transfer.bytesReceived;
  const FileSizeType file_size = transfer.fileSize;

  if( first_chunk )
    emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Transferring );
  emit fileTransferProgress( message_id, peer_uuid, direction, bytes_received, file_size );
  if( makes_checkpoint )
    emit fileTransferCheckpointChanged( message_id, peer_uuid, direction, bytes_received );
}

void Core::onLegacyFileTransferCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, const QString& local_path )
{
  const PeerTransferKey key( message_id, peer_uuid );
  if( direction == FileTransferRecord::Direction::Send )
  {
    if( !legacySendTransferIsActive( key ) )
    {
      PendingLegacySendReport& report = m_pendingLegacySendReports[ key ];
      report.completed = true;
      report.completedPath = local_path;
      return;
    }
    const auto it = m_activeSendTransfers.find( key );
    if( it == m_activeSendTransfers.end() )
      return;
    ActiveSendTransfer transfer = it.value();
    transfer.lastAckedOffset = transfer.fileSize;
    m_legacySendOffers.remove( key );
    emit fileTransferProgress( message_id, peer_uuid, direction, transfer.fileSize, transfer.fileSize );
    finishSentFile( key, transfer, transfer.peerId );
    markLegacyAttachmentDelivered( message_id, transfer.peerId ); // the old peer confirmed every byte, and sends no BEE-RECV for a BEE-FILE
    promoteQueuedFileTransferIfSlotFree();
    return;
  }

  if( local_path.isEmpty() )
  {
    // A 5.x's voice note downloaded into memory: settled when the vault had it (onLegacyVoiceReceivedInMemory()).
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the 5.x confirmed as delivered the voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) );
    return;
  }
  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() || it.value().peerUuid != peer_uuid || !it.value().isLegacy )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "legacy engine completed a download Core no longer tracks:" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "at" << qPrintable( LogText::path( local_path ) );
    return;
  }
  ActiveReceiveTransfer transfer = it.value();
  m_activeReceiveTransfers.erase( it );
  transfer.localPath = local_path;
  transfer.bytesReceived = transfer.fileSize;
  if( !transfer.firstChunkSeen )
    emit fileTransferStateChanged( message_id, peer_uuid, direction, FileTransferState::Transferring );
  finishReceivedFile( message_id, transfer );
  promoteQueuedFileTransferIfSlotFree();
}
#endif

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
bool Core::holdsForLegacyVoiceOffers( VNumber user_id )
{
  const QUuid peer_uuid = m_userManager.findUser( user_id ).privateUuid();
  bool holds = std::ranges::any_of( m_pendingLegacyVoiceFacts, [ user_id ]( const PendingLegacyVoiceFacts& pending ) { return pending.peerIds.contains( user_id ); } );
  if( m_outbox.countFor( user_id ) == 0 )
    return holds;

  const QList<OutboxEntry> entries = m_outbox.takeEntriesFor( user_id );
  for( const OutboxEntry& entry : entries )
  {
    if( entry.message.type() != Message::Type::ChatMessage )
      continue;
    bool ok = false;
    const ChatMessagePayload payload = ChatMessagePayload::fromByteArray( entry.message.data(), &ok );
    if( !ok || !payload.attachment().isVoiceMessage || payload.attachment().contentHash.isEmpty() )
      continue;
    const QUuid message_id = payload.messageUuid();
    const PeerTransferKey key( message_id, peer_uuid );
    if( m_legacyVoiceOffersMade.contains( key ) )
      continue;

    if( !m_legacyVoiceConversionAvailable )
    {
      m_legacyVoiceOffersMade.insert( key );
      emit legacyVoiceOffered( message_id, peer_uuid, payload.attachment(), 0, QByteArray() );
      continue;
    }

    holds = true;
    auto pending = m_pendingLegacyVoiceFacts.find( message_id );
    if( pending != m_pendingLegacyVoiceFacts.end() )
    {
      pending->peerIds.add( user_id );
      continue;
    }
    PendingLegacyVoiceFacts facts;
    facts.attachment = payload.attachment();
    facts.peerIds.add( user_id );
    facts.serial = m_nextLegacyVoiceFactsSerial++;
    m_pendingLegacyVoiceFacts.insert( message_id, facts );
    const quint64 serial = facts.serial;
    QTimer::singleShot( m_legacyVoiceFactsTimeoutMs, this, [ this, message_id, serial ]()
    {
      const auto waiting = m_pendingLegacyVoiceFacts.constFind( message_id );
      if( waiting == m_pendingLegacyVoiceFacts.constEnd() || waiting->serial != serial )
        return; // answered meanwhile
      qCWarning( lcCore ) << qPrintable( objectName() ) << "no WAV facts for the voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "within"
                          << m_legacyVoiceFactsTimeoutMs << "ms -- offered to the 5.x as recorded";
      releaseLegacyVoiceFacts( message_id, 0, QByteArray() );
    } );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "measuring the WAV of the voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) )
                       << "for 5.x user id" << user_id << "-- its queue waits";
    emit legacyVoiceFactsRequested( message_id, facts.attachment.contentHash );
  }
  m_outbox.requeueFront( user_id, entries );
  return holds;
}

void Core::onLegacyVoiceFactsReady( const QUuid& message_id, qint64 wav_size, const QByteArray& wav_sha256 )
{
  if( !m_pendingLegacyVoiceFacts.contains( message_id ) )
    return; // given up meanwhile: already offered as recorded
  if( wav_size == c_legacyVoiceTooLong )
  {
    // **Never a voice note a 5.x cannot show**: past its 900 s the note goes as an ordinary file, its Ogg as recorded.
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) )
                        << "plays longer than a 5.x shows -- offered to the 5.x as a file";
    PendingLegacyVoiceFacts& pending = m_pendingLegacyVoiceFacts[ message_id ];
    pending.attachment.isVoiceMessage = false;
    pending.attachment.durationMs = 0;
    pending.attachment.waveform.clear();
    releaseLegacyVoiceFacts( message_id, 0, QByteArray() );
    return;
  }
  if( wav_sha256.isEmpty() )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) )
                        << "makes no WAV -- offered to the 5.x as recorded";
  releaseLegacyVoiceFacts( message_id, wav_size, wav_sha256 );
}

void Core::releaseLegacyVoiceFacts( const QUuid& message_id, qint64 wav_size, const QByteArray& wav_sha256 )
{
  const PendingLegacyVoiceFacts pending = m_pendingLegacyVoiceFacts.take( message_id );
  for( VNumber peer_id : pending.peerIds )
  {
    const QUuid peer_uuid = m_userManager.findUser( peer_id ).privateUuid();
    if( peer_uuid.isNull() )
      continue;
    m_legacyVoiceOffersMade.insert( PeerTransferKey( message_id, peer_uuid ) );
    emit legacyVoiceOffered( message_id, peer_uuid, pending.attachment, wav_size, wav_sha256 );
  }
  // After every offer above: each drain posts behind them, in emission order.
  for( VNumber peer_id : pending.peerIds )
    (void)drainOutboxFor( peer_id );
}
#endif

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void Core::onLegacyVoiceReceivedInMemory( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& bytes )
{
  const auto it = m_activeReceiveTransfers.find( message_id );
  if( it == m_activeReceiveTransfers.end() || it.value().peerUuid != peer_uuid || !it.value().isLegacy || !it.value().isVoiceMessage )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "a 5.x's voice note Core no longer tracks arrived for message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "-- not kept";
    emit legacyVoiceReceiveSettled( message_id, peer_uuid, false );
    return;
  }
  ActiveReceiveTransfer transfer = it.value();
  m_activeReceiveTransfers.erase( it );
  if( !transfer.firstChunkSeen )
    emit fileTransferStateChanged( message_id, peer_uuid, FileTransferRecord::Direction::Receive, FileTransferState::Transferring );
  m_legacyVoicesReceivedInMemory.insert( message_id, transfer );
  promoteQueuedFileTransferIfSlotFree();
  if( !m_legacyVoiceConversionAvailable )
  {
    vaultLegacyVoice( message_id, bytes, false, QByteArray(), 0 );
    return;
  }
  const quint64 serial = m_nextLegacyVoiceConversionSerial++;
  m_pendingLegacyVoiceConversions.insert( message_id, PendingLegacyVoiceConversion{ bytes, serial } );
  QTimer::singleShot( m_legacyVoiceConversionTimeoutMs, this, [ this, message_id, serial ]()
  {
    const auto waiting = m_pendingLegacyVoiceConversions.constFind( message_id );
    if( waiting == m_pendingLegacyVoiceConversions.constEnd() || waiting->serial != serial )
      return; // answered meanwhile
    const QByteArray as_received = m_pendingLegacyVoiceConversions.take( message_id ).bytes;
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the 5.x's voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "was not converted within"
                        << m_legacyVoiceConversionTimeoutMs << "ms -- kept as it came";
    vaultLegacyVoice( message_id, as_received, false, QByteArray(), 0 );
  } );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "turns the 5.x's voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "into Opus (" << bytes.size() << "bytes )";
  emit legacyVoiceConversionRequested( message_id, bytes );
}

void Core::onLegacyVoiceConverted( const QUuid& message_id, const QByteArray& bytes, bool converted, const QByteArray& waveform, qint64 duration_ms )
{
  if( m_pendingLegacyVoiceConversions.remove( message_id ) == 0 )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "a conversion of the 5.x's voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "no longer waited for -- ignored";
    return;
  }
  vaultLegacyVoice( message_id, bytes, converted, waveform, duration_ms );
}

void Core::vaultLegacyVoice( const QUuid& message_id, const QByteArray& bytes, bool converted, const QByteArray& waveform, qint64 duration_ms )
{
  const auto it = m_legacyVoicesReceivedInMemory.constFind( message_id );
  if( it == m_legacyVoicesReceivedInMemory.constEnd() )
    return;
  const ActiveReceiveTransfer& transfer = it.value();
  QString file_name = transfer.fileName;
  if( converted )
  {
    const qsizetype dot = file_name.lastIndexOf( QLatin1Char( '.' ) );
    ChatMessageAttachment voice;
    voice.fileName = ( dot > 0 ? file_name.left( dot ) : file_name ) + QLatin1String( ".ogg" );
    voice.mimeType = QStringLiteral( "audio/ogg" );
    voice.fileSize = bytes.size();
    voice.waveform = waveform;
    voice.durationMs = duration_ms;
    file_name = voice.fileName;
    m_legacyVoicesConverted.insert( message_id, voice );
  }
  else
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "keeps the 5.x's voice note of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "as it came";
    // **Its length is still what this side measured**, 0 when nothing was: never the 5.x's word, which no header backs.
    ChatMessageAttachment kept;
    kept.fileName = file_name;
    kept.fileSize = bytes.size();
    kept.durationMs = duration_ms;
    m_legacyVoicesConverted.insert( message_id, kept );
  }
  // Under the row's identity, whatever the bytes: the vault key a 5.x's re-offer is matched by.
  emit voiceMessageCachePersistRequested( message_id, transfer.peerUuid, FileTransferRecord::Direction::Receive, transfer.expectedContentHash, file_name,
                                          static_cast<FileSizeType>( bytes.size() ), QString(), bytes );
}
#endif

bool Core::retryFileTransfer( const QUuid& message_id )
{
  if( m_activeReceiveTransfers.contains( message_id ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "cannot retry file transfer for message" << message_id << "-- it is running";
    return false;
  }
  emit fileTransferRetryLookupRequested( message_id );
  return true;
}

void Core::onFileTransferRetryLookupCompleted( const QUuid& message_id, const QList<FileTransferRecord>& records )
{
  const auto receive_it = std::ranges::find_if( records, []( const FileTransferRecord& record ) { return record.direction == FileTransferRecord::Direction::Receive; } );
  if( receive_it == records.end() || receive_it->state != FileTransferState::Failed )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "no failed download of message" << message_id << "to retry";
    return;
  }
  FileTransferRecord record = *receive_it;
  if( record.rejectReason == FileTransferControlPayload::Reason::NoLongerAvailable )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not retrying message" << message_id << "-- its sender has the file no more";
    return;
  }
  const VNumber peer_id = resolveOrMintUserId( record.peerUuid );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // **Deliberately not a 5.x sender**: the bridge forgets the old client's
  // offer once its download completed, and a failed one has no partial the
  // old side resumes -- measured against a real 5.8.6, the request never
  // left this side. The bubble offers no "Try again" for its files.
  if( isLegacyPeer( peer_id ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "not retrying message" << message_id << "-- a 5.x sender's offer is not asked again";
    return;
  }
#endif
  if( m_activeReceiveTransfers.contains( message_id ) || m_queuedFileTransferActivations.contains( PeerTransferKey( message_id, record.peerUuid ) ) )
    return; // a retry already running or waiting for a slot

  qCDebug( lcCore ) << qPrintable( objectName() ) << "retrying the download of message" << message_id << "from user id" << peer_id << "-- checkpoint" << record.bytesCheckpoint;
  // A download that failed before its file was ever opened has no partial
  // to resume: it starts as a first accept does.
  if( record.localPath.isEmpty() )
    record.state = FileTransferState::Accepted;
  onFileTransferResumeLookupCompleted( record );
}

void Core::onFileTransferRetryRequestLookupCompleted( const QUuid& message_id, VNumber requester_id, FileSizeType requested_offset, const FileTransferRecord& record,
                                                      bool message_known, bool message_deleted )
{
  if( record.state == FileTransferState::None )
  {
    if( message_known )
    {
      // The message is here and this peer has no row of it: never one of
      // its recipients. Nothing at all, Unavailable neither.
      qCWarning( lcCore ) << qPrintable( objectName() ) << "ignoring a retry from user id" << requester_id << "for message" << message_id << "-- not a recipient of it";
      return;
    }
    sendFileTransferUnavailable( requester_id, message_id );
    return;
  }
  if( !message_known || message_deleted || record.state == FileTransferState::Canceled || record.state == FileTransferState::Rejected )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "retry from user id" << requester_id << "for message" << message_id << "-- not sent again: message"
                       << ( !message_known ? "gone" : message_deleted ? "deleted for everyone" : "kept" ) << "state" << static_cast<int>( record.state );
    sendFileTransferUnavailable( requester_id, message_id );
    return;
  }
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( isLegacyPeer( requester_id ) )
    return; // an old client never sends a retry
#endif
  if( toldPausedByThisPerson( record, requester_id ) )
    return; // a resumed download's request is flagged a retry: the person's pause stands all the same
  if( requested_offset < 0 || requested_offset > record.fileSize )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "refusing a retry with out-of-range offset" << requested_offset << "for message" << message_id;
    return;
  }

  const PeerTransferKey key( record.messageId, record.peerUuid );
  m_endedSendKeys.remove( key ); // asked again on purpose: what ended may be served
  m_endedSendKeysOrder.removeOne( key );

  // An own file asked again is hashed again first (recoverSendBytes()): the
  // receiver may ask because its hash check failed. A file BeeBEEP made is
  // its vault's bytes, checked against their hash at every fetch.
  if( m_activeSendTransfers.contains( key ) || record.vaultKind )
  {
    serveFileTransferRequest( record, requester_id, requested_offset );
    return;
  }
  recoverSendBytes( record, requester_id, requested_offset );
}

void Core::sendFileTransferUnavailable( VNumber peer_id, const QUuid& message_id )
{
  qCDebug( lcCore ) << qPrintable( objectName() ) << "telling user id" << peer_id << "the file of message" << message_id << "is no longer available";
  const FileTransferControlPayload control_payload( message_id, FileTransferControlPayload::Action::Unavailable, FileTransferControlPayload::Reason::NoLongerAvailable );
  post( peer_id, Message( Message::Type::FileTransferControl, control_payload.toByteArray() ), SmartOutbox::Kind::Fresh );
}

void Core::recoverSendBytes( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset )
{
  const PeerTransferKey key( record.messageId, record.peerUuid );
  if( m_sendRecoveries.contains( key ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping a retry for message" << record.messageId << "-- its bytes are being found again already";
    return;
  }

  if( record.vaultKind )
  {
    if( !isKnownVaultKind( *record.vaultKind ) )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "not serving message" << record.messageId << "-- made by a later build as kind" << static_cast<int>( *record.vaultKind )
                          << ", which this one does not know";
      endSendForSource( key, requester_id, FileTransferControlPayload::Reason::NoLongerAvailable );
      return;
    }
    m_sendRecoveries.insert( key, SendBytesRecovery{ record, requester_id, requested_offset } );
    if( m_vaultFetchesInFlight.contains( record.contentHash ) )
      return; // one fetch per content: this row is served with the others when it answers
    m_vaultFetchesInFlight.insert( record.contentHash );
    qCDebug( lcCore ) << qPrintable( objectName() ) << "finding message" << record.messageId << "in the vault, kind" << static_cast<int>( *record.vaultKind );
    emit vaultFetchRequested( record.contentHash );
    return;
  }

  const QString source_key = record.sourcePath + QLatin1Char( '|' ) + QString::fromLatin1( record.contentHash.toHex() );
  if( record.sourcePath.isEmpty() )
  {
    endSendForSource( key, requester_id, FileTransferControlPayload::Reason::NoLongerAvailable );
    return;
  }
  if( m_mismatchedSendSources.contains( source_key ) )
  {
    endSendForSource( key, requester_id, FileTransferControlPayload::Reason::SourceChanged );
    return;
  }

  m_sendRecoveries.insert( key, SendBytesRecovery{ record, requester_id, requested_offset } );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "hashing the original of message" << record.messageId << "again before serving it:" << qPrintable( LogText::path( record.sourcePath ) );
  auto* watcher = new QFutureWatcher<FileTransferPreparationResult>( this );
  connect( watcher, &QFutureWatcher<FileTransferPreparationResult>::finished, this, [ this, watcher, key, source_key ]()
  {
    const FileTransferPreparationResult result = watcher->result();
    watcher->deleteLater();
    const auto it = m_sendRecoveries.find( key );
    if( it == m_sendRecoveries.end() )
      return;
    const SendBytesRecovery recovery = it.value();
    m_sendRecoveries.erase( it );
    if( !result.ok )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "the original of message" << key.first << "cannot be read:" << result.errorMessage;
      endSendForSource( key, recovery.requesterId, FileTransferControlPayload::Reason::NoLongerAvailable );
      return;
    }
    if( result.contentHash != recovery.record.contentHash )
    {
      qCWarning( lcCore ) << qPrintable( objectName() ) << "the original of message" << key.first << "changed since it was offered -- not sent again";
      m_mismatchedSendSources.insert( source_key );
      endSendForSource( key, recovery.requesterId, FileTransferControlPayload::Reason::SourceChanged );
      return;
    }
    // The same content: served, checked from now on against the file as it
    // is (a touch with no edit changes the last change alone).
    FileTransferRecord record = recovery.record;
    record.localPath = record.sourcePath;
    record.sourceModifiedMsecs = result.modifiedMsecs;
    qCDebug( lcCore ) << qPrintable( objectName() ) << "the original of message" << key.first << "is still the file offered -- serving user id" << recovery.requesterId;
    serveFileTransferRequest( record, recovery.requesterId, recovery.requestedOffset );
  } );
  watcher->setFuture( QtConcurrent::run( &FileTransferPreparer::prepare, record.sourcePath ) );
}

void Core::findAttachmentForwardSource( VNumber chat_id, const QUuid& source_message_uuid )
{
  AttachmentForwardRequest request;
  request.chatId = chat_id;
  m_attachmentForwardLookups[ source_message_uuid ].append( request );
  emit attachmentLookupRequested( source_message_uuid );
}

void Core::requestVaultAttachment( const QUuid& message_uuid )
{
  if( message_uuid.isNull() )
  {
    emit vaultAttachmentReady( message_uuid, VaultKind::Voice, QByteArray(), false );
    return;
  }
  for( const QHash<QUuid, VaultKind>& reads : std::as_const( m_vaultReadsByHash ) )
  {
    if( reads.contains( message_uuid ) )
      return; // its vault read is on its way: one answer for both
  }
  if( m_vaultReadLookups.contains( message_uuid ) )
    return;
  m_vaultReadLookups.insert( message_uuid );
  emit attachmentLookupRequested( message_uuid );
}

void Core::finishVaultReadLookup( const QUuid& message_uuid, const QList<FileTransferRecord>& records )
{
  if( !m_vaultReadLookups.remove( message_uuid ) )
    return;
  // Only what this side made and sent, of a kind it knows; a voice note
  // has its own player.
  const auto row = std::find_if( records.cbegin(), records.cend(), []( const FileTransferRecord& record )
  {
    return record.direction == FileTransferRecord::Direction::Send && record.vaultKind && isKnownVaultKind( *record.vaultKind )
           && *record.vaultKind != VaultKind::Voice && !record.contentHash.isEmpty();
  } );
  if( row == records.cend() )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "message" << message_uuid << "has nothing BeeBEEP made to show from the vault";
    emit vaultAttachmentReady( message_uuid, VaultKind::Voice, QByteArray(), false );
    return;
  }
  m_vaultReadsByHash[ row->contentHash ].insert( message_uuid, *row->vaultKind );
  if( !m_vaultFetchesInFlight.contains( row->contentHash ) )
  {
    m_vaultFetchesInFlight.insert( row->contentHash );
    emit vaultFetchRequested( row->contentHash );
  }
}

void Core::finishVaultReads( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool found )
{
  const QHash<QUuid, VaultKind> reads = m_vaultReadsByHash.take( content_hash );
  if( !found && !reads.isEmpty() )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "the content" << content_hash.toHex().left( 16 ) << "is not in the vault --" << reads.size() << "message(s) cannot be shown";
  for( auto it = reads.cbegin(); it != reads.cend(); ++it )
    emit vaultAttachmentReady( it.key(), it.value(), found ? plaintext_bytes : QByteArray(), found );
}

QUuid Core::forwardVaultAttachment( VNumber chat_id, const QUuid& source_message_uuid, VNumber forwarded_from_sender_id, const QString& forwarded_from_sender_name,
                                   bool is_voice_message, const QUuid& action_id )
{
  AttachmentForwardRequest request;
  if( !resolveAttachmentRecipients( chat_id, is_voice_message, &request.groupUuid, &request.recipients ) )
    return QUuid();
  request.chatId = chat_id;
  request.messageId = QUuid::createUuid();
  request.forwardedFromSenderId = forwarded_from_sender_id;
  request.forwardedFromSenderName = forwarded_from_sender_name;
  request.actionId = action_id;
  // Its place in the chat's queue is taken now, as a file's is before its hashing.
  m_queuedFileOffersByChat[ chat_id ].append( QueuedFileOffer{ request.messageId, std::nullopt } );
  m_attachmentForwardLookups[ source_message_uuid ].append( request );
  emit attachmentLookupRequested( source_message_uuid );
  return request.messageId;
}

void Core::onAttachmentLookupCompleted( const QUuid& source_message_uuid, const QList<ChatMessage>& messages, const QList<FileTransferRecord>& records )
{
  finishVaultReadLookup( source_message_uuid, records );
  const QList<AttachmentForwardRequest> requests = m_attachmentForwardLookups.take( source_message_uuid );
  const ChatMessageAttachment attachment = messages.isEmpty() ? ChatMessageAttachment() : messages.first().attachment();

  for( AttachmentForwardRequest request : requests )
  {
    if( !request.messageId.isNull() )
    {
      // Its kind: a voice note's, else what its Send rows say it was made as.
      std::optional<VaultKind> kind;
      if( attachment.isVoiceMessage )
        kind = VaultKind::Voice;
      for( const FileTransferRecord& record : records )
      {
        if( !kind && record.direction == FileTransferRecord::Direction::Send && record.vaultKind && isKnownVaultKind( *record.vaultKind ) )
          kind = record.vaultKind;
      }
      if( !kind )
      {
        abandonForwardOffer( request.messageId, request.chatId, attachment.fileName );
        continue;
      }
      if( *kind != VaultKind::Voice && !m_fileTransferPolicy.allows( attachment.fileName ) )
      {
        QList<QueuedFileOffer>& queue = m_queuedFileOffersByChat[ request.chatId ];
        queue.erase( std::remove_if( queue.begin(), queue.end(), [ &request ]( const QueuedFileOffer& queued ) { return queued.messageId == request.messageId; } ), queue.end() );
        emit fileTransferError( request.messageId, request.chatId, FileTransferPolicyWords::refusedHere( attachment.fileName ) );
        drainQueuedFileOffers( request.chatId );
        continue;
      }
      request.attachment = attachment;
      request.kind = *kind;
      m_vaultForwardsByHash[ attachment.contentHash ].append( request );
      if( !m_vaultFetchesInFlight.contains( attachment.contentHash ) )
      {
        m_vaultFetchesInFlight.insert( attachment.contentHash );
        emit vaultFetchRequested( attachment.contentHash );
      }
      continue;
    }

    AttachmentForwardSource source = SmartForwardSource::choose( records );
    source.sourceMessageUuid = source_message_uuid;
    source.fileName = attachment.fileName;
    source.mimeType = attachment.mimeType;
    source.contentHash = attachment.contentHash;
    if( source.outcome == AttachmentForwardSource::Outcome::NotReceived )
      emit fileTransferWarning( request.chatId, TranslatableText( "Core", QT_TRANSLATE_NOOP( "Core", "You can forward it once it has been downloaded." ) ) );
    else if( source.outcome == AttachmentForwardSource::Outcome::Missing )
      emit fileTransferWarning( request.chatId, TranslatableText( "Core", QT_TRANSLATE_NOOP( "Core", "\"%1\" is no longer on this device: it was not forwarded." ), { attachment.fileName } ) );
    emit attachmentForwardSourceAnswered( request.chatId, source );
  }
}

void Core::abandonForwardOffer( const QUuid& message_id, VNumber chat_id, const QString& file_name )
{
  QList<QueuedFileOffer>& queue = m_queuedFileOffersByChat[ chat_id ];
  queue.erase( std::remove_if( queue.begin(), queue.end(), [ &message_id ]( const QueuedFileOffer& queued ) { return queued.messageId == message_id; } ), queue.end() );
  emit fileTransferError( message_id, chat_id, TranslatableText( "Core", QT_TRANSLATE_NOOP( "Core", "\"%1\" is no longer on this device: it was not forwarded." ), { file_name } ) );
  drainQueuedFileOffers( chat_id ); // the ones behind it may be hashed already
}

void Core::finishVaultForwards( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok )
{
  const QList<AttachmentForwardRequest> forwards = m_vaultForwardsByHash.take( content_hash );
  if( forwards.isEmpty() )
    return;
  if( !ok || QCryptographicHash::hash( plaintext_bytes, QCryptographicHash::Sha256 ) != content_hash )
  {
    qCWarning( lcCore ) << qPrintable( objectName() ) << "a file to forward is not in the vault";
    for( const AttachmentForwardRequest& forward : forwards )
      abandonForwardOffer( forward.messageId, forward.chatId, forward.attachment.fileName );
    return;
  }

  // Each forward is a new offer of the same content and kind, put in the
  // vault first as any file BeeBEEP makes: a note found in an imported
  // archive gets its own vault row, and the vault keeps one row however many
  // times it is forwarded.
  for( const AttachmentForwardRequest& forward : forwards )
  {
    const bool is_voice = forward.kind == VaultKind::Voice;
    FileTransferPreparationResult result;
    result.ok = true;
    result.contentHash = content_hash;
    result.fileSize = plaintext_bytes.size();
    result.vaultKind = forward.kind;
    PendingCreatedFile pending;
    pending.chatId = forward.chatId;
    pending.groupUuid = forward.groupUuid;
    pending.recipients = forward.recipients;
    pending.fileName = forward.attachment.fileName;
    pending.mimeType = forward.attachment.mimeType;
    pending.preparation = result;
    pending.durationMs = is_voice ? forward.attachment.durationMs : 0;
    pending.waveform = is_voice ? forward.attachment.waveform : QByteArray();
    pending.reducedForBluetooth = forward.kind == VaultKind::Reduced;
    ForwardedAttachmentOrigin origin;
    origin.senderId = forward.forwardedFromSenderId;
    origin.senderName = forward.forwardedFromSenderName;
    pending.forwardedFrom = origin;
    pending.actionId = forward.actionId;
    m_pendingCreatedFiles.insert( forward.messageId, pending );
    emit createdFileVaultStoreRequested( forward.messageId, content_hash, plaintext_bytes, forward.kind );
  }
}

void Core::onVaultFetchCompleted( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok )
{
  m_vaultFetchesInFlight.remove( content_hash );
  const bool found = ok && QCryptographicHash::hash( plaintext_bytes, QCryptographicHash::Sha256 ) == content_hash;
  if( found )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "fetched" << plaintext_bytes.size() << "bytes of the content" << content_hash.toHex().left( 16 ) << "from the vault";
  finishVaultForwards( content_hash, plaintext_bytes, found );
  finishVaultReads( content_hash, plaintext_bytes, found );

  QList<PeerTransferKey> keys;
  for( auto it = m_sendRecoveries.cbegin(); it != m_sendRecoveries.cend(); ++it )
  {
    if( it.value().record.vaultKind && it.value().record.contentHash == content_hash )
      keys.append( it.key() );
  }
  if( !found )
  {
    if( !keys.isEmpty() )
      qCWarning( lcCore ) << qPrintable( objectName() ) << "the content" << content_hash.toHex().left( 16 ) << "is not in the vault --" << keys.size() << "send(s) end";
    for( const PeerTransferKey& key : keys )
      endSendForSource( key, m_sendRecoveries.take( key ).requesterId, FileTransferControlPayload::Reason::NoLongerAvailable );
    return;
  }

  // Each row served from these bytes; one that waits for a free slot asks
  // the vault again when it starts, so nothing is held for it meanwhile.
  m_fetchedVaultBytes.insert( content_hash, plaintext_bytes );
  for( const PeerTransferKey& key : keys )
  {
    const SendBytesRecovery recovery = m_sendRecoveries.take( key );
    serveFileTransferRequest( recovery.record, recovery.requesterId, recovery.requestedOffset );
  }
  m_fetchedVaultBytes.remove( content_hash );
}

void Core::onFileTransferUnavailableRowLoaded( const FileTransferRecord& record )
{
  if( record.state == FileTransferState::None || record.state == FileTransferState::Completed || record.localPath.isEmpty() )
    return;
  if( m_activeReceiveTransfers.contains( record.messageId ) )
    return; // a new download of it since: its file is in use
  // Only a partial this side wrote, never a file saved where the user keeps it.
  const QString partial_path = record.localPath;
  if( !FileTransferDestination::isPartialPath( partial_path ) || !QFileInfo::exists( partial_path ) )
    return;
  if( QFile::remove( partial_path ) )
    qCDebug( lcCore ) << qPrintable( objectName() ) << "removed the partial download of message" << record.messageId << "-- its sender has the file no more";
}
