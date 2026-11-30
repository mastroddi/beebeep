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

#ifndef MM_LEGACYFILETRANSFERRECORD_H
#define MM_LEGACYFILETRANSFERRECORD_H

#include "FileTransferRecord.h"
#include "LegacyFileInfo.h"

#include <QDateTime>
#include <QHostAddress>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct LegacyFileTransferRecord
 * @brief What the legacy file transfer engine keeps about one offer, ours or an old peer's: the wire facts of the offer and where the bytes are on this side.
 *
 * The legacy twin of Core's own `file_transfers` row, keyed the same way
 * (message id, peer uuid, direction) so the two always describe the same
 * transfer. Core's row holds the state and the checkpoint; this one holds
 * what only the old protocol needs -- the old file id and password the
 * peer will present or expect, the port and host to dial, and for a
 * download the partial's path (localPath, named per sender when the offer
 * was registered -- the one source of truth for it). Persisted by LegacyDatabase in
 * `legacy_file_transfers`, removed when the transfer is over.
 */
struct LegacyFileTransferRecord
{
  QUuid messageId;
  QUuid peerUuid;
  FileTransferRecord::Direction direction{ FileTransferRecord::Direction::Send };
  LegacyFileInfo info;          ///< The offer as sent (Send: our id, password, port) or received (Receive: theirs).
  QHostAddress peerHost;        ///< Receive only: the chat connection's peer address when the offer arrived, dialed with info.hostPort.
  QString localPath;            ///< Send: the source file to stream. Receive: the partial the download writes.
  QByteArray vaultContentHash;  ///< Send of a voice note converted for the old side: the note's own hash, which names it in the vault; info.size and info.contentSha256 are then the WAV's. Empty otherwise.
  qint64 vaultSize = 0;         ///< With vaultContentHash: the note's own size, what progress is reported in.
  QDateTime updatedAt;

  [[nodiscard]] inline bool isValid() const noexcept { return !messageId.isNull() && !peerUuid.isNull() && info.isValid(); }
  [[nodiscard]] inline bool isSend() const noexcept { return direction == FileTransferRecord::Direction::Send; }
  [[nodiscard]] inline bool isConvertedVoice() const noexcept { return !vaultContentHash.isEmpty(); }
};

Q_DECLARE_METATYPE( LegacyFileTransferRecord )

#endif // MM_LEGACYFILETRANSFERRECORD_H
