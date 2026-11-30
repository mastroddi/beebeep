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

#ifndef MM_SMARTFORWARDSOURCE_H
#define MM_SMARTFORWARDSOURCE_H

#include "AttachmentForwardSource.h"
#include "FileTransferRecord.h"

#include <QList>

/**
 * @class SmartForwardSource
 * @brief Decides where the bytes of a file about to be forwarded come from, from the message's transfer rows.
 *
 * A file received: where it was saved, once Completed; before that it is not here yet. A file sent: the original the
 * person picked, as it is served; one edited since is caught by the content hash the forward expects. A file BeeBEEP
 * made and sent from here (a text or code as a file, a screenshot): InVault, Core forwards it from there; a picture
 * reduced or converted: its original while it is a file, made again for the new chat, else InVault.
 *
 * A voice note never comes here: the interface asks Core::forwardVaultAttachment() for it directly.
 */
class SmartForwardSource
{
public:
  /** @brief The outcome and, when Found, the path; the other fields of the answer are the caller's. */
  [[nodiscard]] static AttachmentForwardSource choose( const QList<FileTransferRecord>& records );
};

#endif // MM_SMARTFORWARDSOURCE_H
