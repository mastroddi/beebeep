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

#ifndef MM_FILETRANSFERSTATE_H
#define MM_FILETRANSFERSTATE_H

#include <QMetaType>

/**
 * @enum FileTransferState
 * @brief Lifecycle state of one file attachment's own transfer, independent of its announcing ChatMessage's delivery state.
 *
 * The usual path is Offered, Accepted, Requesting, Transferring,
 * Completed; a transfer can leave it for Rejected, Paused (and back to
 * Transferring), Failed or Canceled. Persisted in
 * FileTransferRecord::state (a `file_transfers.state` INTEGER
 * column) -- every enumerator therefore gets an explicit, append-only
 * numeric value, as any enum compared numerically across a version
 * boundary must have, even though this particular enum never itself
 * travels on the wire (only FileTransferControlPayload::Action does).
 */
enum class FileTransferState : quint8 {
  None         = 0, /**< No attachment, or a FileTransferRecord that was never found -- see DatabaseInterface::loadFileTransfer()'s own doc comment. Never a real transfer's own state. */
  Offered      = 1, /**< The announcing ChatMessage has been sent/received; no bytes requested yet. */
  Accepted     = 2, /**< Receiver-only: the local user agreed to download. The sender side has no state of its own between Offered and Requesting. */
  Requesting   = 3, /**< A FileTransferRequest has been sent; the first FileChunk hasn't arrived yet. */
  Transferring = 4, /**< At least one FileChunk has been exchanged since the last Requesting/Paused state. */
  Paused       = 5, /**< Stopped short of Completed, either by explicit user action or automatically on disconnect -- resumable from bytesCheckpoint. */
  Completed    = 6, /**< Every byte received and content-hash verified (or, on the sender side, acknowledged in full). Terminal. */
  Rejected     = 7, /**< Receiver declined the offer. Terminal. */
  Failed       = 8, /**< Hash mismatch or an unrecoverable disk/transport error. Terminal -- resuming requires the user to explicitly retry, never an automatic retry loop without bound. */
  Canceled     = 9, /**< Explicit user cancellation; unlike Paused, the partial file and this record are both deleted. Terminal. */
  NumFileTransferStates /**< Sentinel one past the last real state; deliberately no explicit value so it always auto-tracks however many are listed above. Never itself a real state. */
};

Q_DECLARE_METATYPE( FileTransferState )

#endif // MM_FILETRANSFERSTATE_H
