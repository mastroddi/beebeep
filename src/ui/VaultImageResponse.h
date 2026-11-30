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

#ifndef MM_VAULTIMAGERESPONSE_H
#define MM_VAULTIMAGERESPONSE_H

#include "VaultKind.h"

#include <QImage>
#include <QQuickImageResponse>
#include <QSize>
#include <QString>
#include <QUuid>

#include <atomic>

class CoreClient;

/**
 * @class VaultImageResponse
 * @brief One VaultImageProvider request: the picture of a screenshot BeeBEEP made and sent, read from the vault by its message.
 *
 * Asks CoreClient::requestVaultAttachment(), takes the answer for its
 * message only and only of kind VaultKind::Screenshot, decodes it on the
 * thread pool (scaled to the size asked, never decoded whole when
 * smaller) and says finished(). Anything else -- no such message, a
 * person's own file, another kind, the vault lost it -- is an error, the
 * Image's own error state; each message refused is logged once.
 *
 * **Deliberately three stages, moved one way only** (Waiting, Decoding,
 * Done): cancel() while Waiting ends it at once, and an answer arriving
 * after finds it Done and does nothing; cancel() while Decoding lets the
 * decode end and say finished() itself, so the engine never destroys a
 * response the pool still writes into.
 */
class VaultImageResponse : public QQuickImageResponse
{
  Q_OBJECT

public:
  /**
   * @param client The door to Core; must outlive the response.
   * @param message_uuid The message to show; a null one is refused.
   * @param requested_size The Image's sourceSize; invalid for the picture's own size.
   */
  VaultImageResponse( CoreClient& client, const QUuid& message_uuid, const QSize& requested_size );

  /** @brief The decoded picture's factory; null when there is none (an error, a cancel). */
  [[nodiscard]] QQuickTextureFactory* textureFactory() const override;

  /** @brief Why there is no picture; empty when there is one. */
  [[nodiscard]] QString errorString() const override;

public slots:
  /** @brief The engine needs it no more: ended now while waiting, else when its decode ends. */
  void cancel() override;

private:
  /** @brief The stages, in the only order they are passed. */
  enum class Stage : int { Waiting, Decoding, Done };

  /** @brief CoreClient's answer: for this message, a screenshot -- decoded on the pool; else refused. */
  void onVaultAttachmentReady( const QUuid& message_uuid, VaultKind kind, const QByteArray& bytes, bool ok );

  /** @brief Ends a response still Waiting with why; nothing when it is past that. */
  void refuse( const QString& why );

  /** @brief The pool's work: bytes decoded at m_requestedSize, then finished(). */
  void decode( const QByteArray& bytes );

  CoreClient& m_client;
  const QUuid m_messageUuid;
  const QSize m_requestedSize;
  std::atomic<Stage> m_stage{ Stage::Waiting };
  QImage m_image;       ///< Written before finished(), read after it.
  QString m_errorString; ///< As m_image.
};

#endif // MM_VAULTIMAGERESPONSE_H
