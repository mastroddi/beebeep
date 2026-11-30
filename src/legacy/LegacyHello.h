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

#ifndef MM_LEGACYHELLO_H
#define MM_LEGACYHELLO_H

#include <QMetaType>
#include <QString>
#include <QtGlobal>

/**
 * @struct LegacyHello
 * @brief The content of an old-protocol `BEE-CIAO` handshake message, in either direction.
 *
 * Built by the legacy socket for its own HELLO and filled by
 * LegacyCodec::helloFromMessage() for the peer's; the field order and meaning
 * are the old protocol's 15 sub-fields, plus the three values the HELLO
 * carries outside `text` (id, data, flags).
 *
 * **Deliberately raw strings, no validation beyond parsing**: whether a
 * peer is accepted (protocol floor, password, encryption) is the legacy
 * socket's decision, made on these values, not the codec's.
 */
struct LegacyHello
{
  // Outside the sub-fields
  quint64 protocolVersion = 0;   ///< The message id.
  QString passwordHash;          ///< The message data, see LegacyCodec::passwordHash().
  bool encryptionDisabled = false;
  bool compressed = false;

  // Sub-fields 1-15
  quint16 listenerPort = 0;
  QString nickname;
  int status = 1;
  QString statusDescription;
  QString accountName;
  QString publicKey;
  QString appVersion;
  QString userHash;
  QString color;
  QString workgroups;
  QString qtVersion;
  int datastreamVersion = 0;     ///< 0 when the peer sent none, as the old parser reads it.
  QString statusChangedIn;
  QString domainName;
  QString hostName;
};

Q_DECLARE_METATYPE( LegacyHello )

#endif // MM_LEGACYHELLO_H
