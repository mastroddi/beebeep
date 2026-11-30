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

#ifndef MM_FILETRANSFERLISTMODEL_H
#define MM_FILETRANSFERLISTMODEL_H

#include "CoreTypes.h"
#include "FileTransferRecord.h"

#include <QAbstractListModel>
#include <QList>
#include <QSet>
#include <QUuid>

#include <utility>

class CoreClient;

/**
 * @class FileTransferListModel
 * @brief QML-facing, app-wide live list of every file transfer currently needing attention.
 *
 * Unlike ChatMessageListModel's own per-message attachment roles (scoped
 * to whichever one chat is currently open), this model is chat-agnostic --
 * it backs FileTransfersScreen.qml, reachable at any time regardless of
 * which chat (if any) is open, so a transfer that auto-resumed on
 * reconnect/app-restart while the user wasn't looking at that particular
 * chat is still discoverable.
 *
 * Seeded once at construction via Core::requestFileTransfers()/
 * fileTransferListLoaded() (same request/reply correlation-id pattern
 * ChatMessageListModel::onChatHistoryLoaded() already uses), then kept
 * live via fileTransferRecordChanged()/fileTransferStateChanged()/
 * fileTransferProgress()/fileTransferRecordRemoved() -- the same four
 * signals ChatMessageListModel listens to, just applied to a flat list of
 * rows instead of an attachment sub-state per chat message.
 *
 * **Deliberately scoped to non-terminal rows only**: a row is kept only
 * while its state is one of Offered/Accepted/Requesting/Transferring/
 * Paused; a transition to Completed/Rejected/Failed/Canceled -- or an
 * explicit fileTransferRecordRemoved() -- removes it. It keeps an offer
 * and an accepted transfer too, since the screen must show what still
 * needs the user. This is a live work queue, not a transfer history log.
 *
 * **After a hold, asked again** (CoreClient::pictureApplied()): the
 * transfer signals of the hold were dropped, and a transfer is the
 * database's, not the published state's. Every row's message is asked
 * again (any state: an offer is not among the active rows) and so are the
 * active rows (one started inside the hold); each answer patches its rows
 * unless a live signal reached that transfer since the picture, being
 * newer. Never a reset.
 *
 * Row identity is the composite (messageId, peerUuid) key
 * FileTransferRecord::state itself is persisted under -- never messageId
 * alone, since a group send has one row per recipient sharing one
 * messageId.
 */
class FileTransferListModel : public QAbstractListModel
{
  Q_OBJECT
  /**
   * @brief Live row count, for QML bindings that just want "is there anything to show" (e.g. ChatsScreen.qml's own file-transfer banner) without a full ListView.
   *
   * rowCount() itself is already Q_INVOKABLE (inherited from
   * QAbstractItemModel), but has no NOTIFY signal a plain `visible:
   * fileTransferListModel.count > 0` binding could react to -- this
   * property exists purely to give that binding one, mirroring how
   * FileTransfersScreen.qml already reads a live ListView's own `.count`
   * for the same "anything to show" check.
   */
  Q_PROPERTY( int count READ count NOTIFY countChanged )

public:
  enum Role
  {
    MessageIdRole = Qt::UserRole + 1,
    PeerUuidRole,
    DirectionRole,
    FileNameRole,
    FileSizeRole,
    BytesTransferredRole,
    StateRole,
    HeldByOtherRole,    /**< Paused by the person at the other end: this side offers no Resume. */
    PeerDisplayNameRole,
  };

  /**
   * @brief Constructs the model and issues the initial Core::requestFileTransfers() call.
   * @param core_client The door to Core: the transfers come by its signals, the peers' names from its published users; must outlive this model.
   * @param parent Optional QObject parent.
   */
  explicit FileTransferListModel( CoreClient& core_client, QObject* parent = nullptr );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  /** @brief Same value as rowCount( QModelIndex() ), exposed as a NOTIFY-backed property -- see the class's own countChanged Q_PROPERTY doc comment. */
  [[nodiscard]] int count() const noexcept { return static_cast<int>( m_records.size() ); }

signals:
  void countChanged();

private:
  void onFileTransferListLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records );

  /** @brief After a hold: every row's message and the active rows asked again (see the class comment). */
  void catchUp();

  /** @brief A live signal reached this transfer: while catchUp()'s answers are owed, they leave it as it is. */
  void noteLive( const QUuid& message_id, const QUuid& peer_uuid );

  /** @brief Inserts or refreshes a row from a full record, or removes it if record.state has since gone terminal -- the single reconciliation point every live signal funnels through. */
  void upsertOrRemoveRecord( const FileTransferRecord& record );

  void removeRow( const QUuid& message_id, const QUuid& peer_uuid );

  [[nodiscard]] int rowForKey( const QUuid& message_id, const QUuid& peer_uuid ) const;

  /** @brief Whether state belongs in this model at all -- see the class comment's "deliberately scoped to non-terminal rows only". */
  [[nodiscard]] static bool isTrackedState( FileTransferState state );

  CoreClient& m_coreClient;
  QUuid m_pendingListRequestId;
  QList<FileTransferRecord> m_records;
  QSet<QUuid> m_catchUpRequestIds; /**< catchUp()'s answers still owed. */
  QSet<std::pair<QUuid, QUuid>> m_liveSinceCatchUp; /**< (messageId, peerUuid) of each transfer a live signal reached while catchUp()'s answers were owed. */

};

#endif // MM_FILETRANSFERLISTMODEL_H
