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

#include "CoreClient.h"

#include "Core.h"

void CoreClient::relayTransfers()
{
  // Nothing of the state changes with these: the bytes ride the signal,
  // and App, rebuilt at every publication anyway, is the domain marked.
  constexpr CorePublisher::Domain c_domain = CorePublisher::Domain::App;
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::voiceMessagePlaybackBytesReady, [ this ]( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok )
  {
    emit voiceMessagePlaybackBytesReady( content_hash, plaintext_bytes, ok );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::vaultAttachmentReady, [ this ]( const QUuid& message_uuid, VaultKind kind, const QByteArray& bytes, bool ok )
  {
    emit vaultAttachmentReady( message_uuid, kind, bytes, ok );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferListLoaded, [ this ]( const QUuid& request_id, const QList<FileTransferRecord>& records )
  {
    emit fileTransferListLoaded( request_id, records );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::chatHistoryFileTransfersLoaded, [ this ]( const QUuid& request_id, const QList<FileTransferRecord>& records )
  {
    emit chatHistoryFileTransfersLoaded( request_id, records );
  } );
  // Pictured: a transfer's record, state and progress are the database's; at a picture FileTransferListModel and
  // ChatMessageListModel ask again for every transfer they hold not yet over, and for the active ones.
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::fileTransferRecordChanged, [ this ]( const FileTransferRecord& record ) { emit fileTransferRecordChanged( record ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::fileTransferStateChanged,
                                 [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state, FileTransferHold held_by )
  {
    emit fileTransferStateChanged( message_id, peer_uuid, direction, state, held_by );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferRejected,
                                 [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason )
  {
    emit fileTransferRejected( message_id, peer_uuid, reason );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferSourceEnded,
                                 [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason )
  {
    emit fileTransferSourceEnded( message_id, peer_uuid, reason );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferUnavailable,
                                 [ this ]( const QUuid& message_id, const QUuid& peer_uuid ) { emit fileTransferUnavailable( message_id, peer_uuid ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferSaveFailed,
                                 [ this ]( const QUuid& message_id, const QUuid& peer_uuid, const QString& folder ) { emit fileTransferSaveFailed( message_id, peer_uuid, folder ); } );
  m_relays << m_publisher.relay( CorePublisher::Replay::Pictured, c_domain, &m_core, &Core::fileTransferProgress,
                                 [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileSizeType bytes_transferred, FileSizeType total_bytes )
  {
    emit fileTransferProgress( message_id, peer_uuid, direction, bytes_transferred, total_bytes );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferRecordRemoved,
                                 [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
  {
    emit fileTransferRecordRemoved( message_id, peer_uuid, direction );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferWarning, [ this ]( VNumber chat_id, const TranslatableText& text ) { emit fileTransferWarning( chat_id, text ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferSameFileAsked, [ this ]( const QUuid& action_id, VNumber chat_id, const QString& chat_name, const QStringList& file_names )
  {
    emit fileTransferSameFileAsked( action_id, chat_id, chat_name, file_names );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferOfferHeld, [ this ]( const QUuid& message_id ) { emit fileTransferOfferHeld( message_id ); } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::attachmentForwardSourceAnswered, [ this ]( VNumber chat_id, const AttachmentForwardSource& source )
  {
    emit attachmentForwardSourceAnswered( chat_id, source );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::fileTransferError, [ this ]( const QUuid& message_id, VNumber chat_id, const TranslatableText& reason )
  {
    emit fileTransferError( message_id, chat_id, reason );
  } );
  m_relays << m_publisher.relay( c_domain, &m_core, &Core::attachmentThumbnailReady, [ this ]( const QByteArray& content_hash, const QByteArray& thumbnail_bytes, bool ok )
  {
    emit attachmentThumbnailReady( content_hash, thumbnail_bytes, ok );
  } );
}

void CoreClient::requestVaultAttachment( const QUuid& message_uuid )
{
  // An image provider asks from QML's loader thread: post() is the UI thread's.
  QMetaObject::invokeMethod( this, [ this, message_uuid ]()
  {
    post( [ message_uuid ]( Core& core ) { core.requestVaultAttachment( message_uuid ); } );
  } );
}

void CoreClient::requestVoiceMessagePlaybackBytes( const QByteArray& content_hash )
{
  post( [ content_hash ]( Core& core ) { core.requestVoiceMessagePlaybackBytes( content_hash ); } );
}

void CoreClient::askAttachmentQuality( VNumber chat_id, const QString& local_path, const QStringList& readable_mime_types, bool animated, bool converts_unreadable,
                                       QObject* context, std::function<void( SmartAttachmentQuality::Verdict )> then )
{
  ask<SmartAttachmentQuality::Verdict>( [ chat_id, local_path, readable_mime_types, animated, converts_unreadable ]( Core& core )
  {
    return core.attachmentQualityFor( chat_id, local_path, readable_mime_types, animated, converts_unreadable );
  }, context, std::move( then ) );
}

void CoreClient::askVoiceNoteBitrate( VNumber chat_id, int configured_bitrate_bps, QObject* context, std::function<void( int )> then )
{
  ask<int>( [ chat_id, configured_bitrate_bps ]( Core& core ) { return core.voiceNoteBitrateFor( chat_id, configured_bitrate_bps ); }, context, std::move( then ) );
}

void CoreClient::sendFile( VNumber chat_id, const QString& local_path, bool reduced_for_bluetooth, QObject* context, std::function<void( QUuid )> then,
                           const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id )
{
  ask<QUuid>( [ chat_id, local_path, reduced_for_bluetooth, forwarded_from, action_id ]( Core& core ) { return core.sendFile( chat_id, local_path, reduced_for_bluetooth, forwarded_from, action_id ); }, context, std::move( then ) );
}

void CoreClient::answerSameFileQuestion( const QUuid& action_id, VNumber chat_id, bool cancel_previous )
{
  post( [ action_id, chat_id, cancel_previous ]( Core& core ) { core.answerSameFileQuestion( action_id, chat_id, cancel_previous ); } );
}

void CoreClient::findAttachmentForwardSource( VNumber chat_id, const QUuid& source_message_uuid )
{
  post( [ chat_id, source_message_uuid ]( Core& core ) { core.findAttachmentForwardSource( chat_id, source_message_uuid ); } );
}

void CoreClient::forwardVaultAttachment( VNumber chat_id, const QUuid& source_message_uuid, VNumber forwarded_from_sender_id, const QString& forwarded_from_sender_name,
                                         bool is_voice_message, QObject* context, std::function<void( QUuid )> then, const QUuid& action_id )
{
  ask<QUuid>( [ chat_id, source_message_uuid, forwarded_from_sender_id, forwarded_from_sender_name, is_voice_message, action_id ]( Core& core )
  {
    return core.forwardVaultAttachment( chat_id, source_message_uuid, forwarded_from_sender_id, forwarded_from_sender_name, is_voice_message, action_id );
  }, context, std::move( then ) );
}

void CoreClient::sendVoiceMessage( VNumber chat_id, const QString& local_path, qint64 duration_ms, const QByteArray& waveform )
{
  post( [ chat_id, local_path, duration_ms, waveform ]( Core& core ) { (void)core.sendVoiceMessage( chat_id, local_path, duration_ms, waveform ); } );
}

void CoreClient::sendCreatedFile( VNumber chat_id, const QString& file_name, const QByteArray& bytes, VaultKind kind, qint64 duration_ms, const QByteArray& waveform,
                                  bool reduced_for_bluetooth, QObject* context, std::function<void( QUuid )> then, const std::optional<ForwardedAttachmentOrigin>& forwarded_from,
                                  const QUuid& action_id, const QString& original_path )
{
  ask<QUuid>( [ chat_id, file_name, bytes, kind, duration_ms, waveform, reduced_for_bluetooth, forwarded_from, action_id, original_path ]( Core& core )
  {
    return core.sendCreatedFile( chat_id, file_name, bytes, kind, duration_ms, waveform, reduced_for_bluetooth, forwarded_from, action_id, original_path );
  }, context, std::move( then ) );
}

void CoreClient::acceptFileTransfer( const QUuid& message_id )
{
  post( [ message_id ]( Core& core ) { (void)core.acceptFileTransfer( message_id ); } );
}

void CoreClient::rejectFileTransfer( const QUuid& message_id )
{
  post( [ message_id ]( Core& core ) { (void)core.rejectFileTransfer( message_id ); } );
}

void CoreClient::pauseFileTransfer( const QUuid& message_id, const QUuid& peer_uuid )
{
  post( [ message_id, peer_uuid ]( Core& core ) { (void)core.pauseFileTransfer( message_id, peer_uuid ); } );
}

void CoreClient::resumeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid )
{
  post( [ message_id, peer_uuid ]( Core& core ) { (void)core.resumeFileTransfer( message_id, peer_uuid ); } );
}

void CoreClient::retryFileTransfer( const QUuid& message_id )
{
  post( [ message_id ]( Core& core ) { (void)core.retryFileTransfer( message_id ); } );
}

void CoreClient::cancelFileTransfer( const QUuid& message_id, const QUuid& peer_uuid )
{
  post( [ message_id, peer_uuid ]( Core& core ) { (void)core.cancelFileTransfer( message_id, peer_uuid ); } );
}

void CoreClient::requestFileTransfers( QObject* context, std::function<void( QUuid )> then )
{
  ask<QUuid>( []( Core& core ) { return core.requestFileTransfers(); }, context, std::move( then ) );
}

void CoreClient::requestFileTransfersOf( const QUuid& message_id, QObject* context, std::function<void( QUuid )> then )
{
  ask<QUuid>( [ message_id ]( Core& core ) { return core.requestFileTransfers( message_id ); }, context, std::move( then ) );
}

void CoreClient::requestAttachmentThumbnail( const QByteArray& content_hash )
{
  post( [ content_hash ]( Core& core ) { core.requestAttachmentThumbnail( content_hash ); } );
}

void CoreClient::storeAttachmentThumbnail( const QByteArray& content_hash, const QByteArray& thumbnail_bytes )
{
  post( [ content_hash, thumbnail_bytes ]( Core& core ) { core.storeAttachmentThumbnail( content_hash, thumbnail_bytes ); } );
}
