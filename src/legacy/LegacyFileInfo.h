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

#ifndef MM_LEGACYFILEINFO_H
#define MM_LEGACYFILEINFO_H

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QtGlobal>

/**
 * @struct LegacyFileInfo
 * @brief The content of an old-protocol `BEE-FILE` message: a file offer, its refusal, the request on the file port and the file header there all share it.
 *
 * The in-memory counterpart of the old `FileInfo` as it travels on the wire:
 * the file name is the message text, the other fields are its `data`
 * sub-fields in this order. What the old class kept only locally (path,
 * transfer type, network address, folder flag) is not here: the engine holds
 * it in its own records.
 *
 * **Deliberately a plain struct, like LegacyHello**: it lives between
 * LegacyCodec, the translator and the file transfer engine, nowhere else.
 */
struct LegacyFileInfo
{
  /** The old `FileInfo::ContentType`; the wire value, so numbered explicitly. */
  enum class ContentType
  {
    File = 0,
    VoiceMessage = 1,
    NumContentTypes
  };

  QString fileName;               ///< The message text; a bare name, never a path.

  // Sub-fields 1-13
  quint16 hostPort = 0;           ///< The sender's file listener; the host is the chat connection's peer address.
  qint64 size = 0;
  quint64 id = 0;                 ///< The sender's per-process file id; 0 means invalid, as the old `ID_INVALID`.
  QByteArray password;            ///< The sender's per-file secret, compared verbatim by the uploader.
  QString fileHash;               ///< Hex SHA-256 of name, size and modification date -- LegacyCodec::legacyFileHash() -- never of the content.
  QString shareFolder;            ///< Empty for a chat attachment.
  bool isInShareBox = false;      ///< Always false for a chat attachment.
  QString chatPrivateId;          ///< The old group's private id for a group chat, empty for 1:1.
  QDateTime lastModified;         ///< UTC; invalid when the sender sent none.
  QString mimeType;
  ContentType contentType = ContentType::File;
  qint64 startingPosition = 0;    ///< Bytes already held (a request) or granted (a header); 0 in an offer.
  qint64 durationMs = -1;         ///< A voice message's length; -1 for anything else, as the old side sends it.

  // Sub-field 14, written only by the bridge
  QByteArray contentSha256;       ///< The real content hash, 32 bytes, which only the bridge writes; parsed and stored when present, never used as an incoming attachment's identity (LegacyProtocolTranslator).

  // Sub-field 15, BeeBEEP 5.9.1 and later only
  QString refuseReason;           ///< Why a Refused BEE-FILE was refused: LegacyCodec::c_refuseReasonUser or c_refuseReasonPolicy; empty from 5.8.6, which sends no reason at all.

  [[nodiscard]] inline bool isValid() const noexcept { return id != 0 && !fileName.isEmpty(); }
  [[nodiscard]] inline bool isVoiceMessage() const noexcept { return contentType == ContentType::VoiceMessage; }
};

Q_DECLARE_METATYPE( LegacyFileInfo )

#endif // MM_LEGACYFILEINFO_H
