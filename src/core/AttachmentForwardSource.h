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

#ifndef MM_ATTACHMENTFORWARDSOURCE_H
#define MM_ATTACHMENTFORWARDSOURCE_H

#include <QByteArray>
#include <QMetaType>
#include <QString>
#include <QUuid>

/**
 * @struct AttachmentForwardSource
 * @brief Where the bytes of a file about to be forwarded are, or why there are none -- Core::findAttachmentForwardSource().
 */
struct AttachmentForwardSource
{
  /** @brief What the search found. */
  enum class Outcome
  {
    Found,       /**< path is a file on this device. */
    NotReceived, /**< Not downloaded yet, or still arriving. */
    Missing,     /**< Was here, and is not any more. */
    InVault      /**< A file BeeBEEP made, sent from here: its bytes are in the vault, and Core forwards it itself (Core::forwardVaultAttachment()). */
  };

  QUuid sourceMessageUuid;
  Outcome outcome{ Outcome::Missing };
  QString path;
  QString fileName;
  QString mimeType;
  QByteArray contentHash;
};

Q_DECLARE_METATYPE( AttachmentForwardSource )

#endif // MM_ATTACHMENTFORWARDSOURCE_H
