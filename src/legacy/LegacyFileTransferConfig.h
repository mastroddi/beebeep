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

#ifndef MM_LEGACYFILETRANSFERCONFIG_H
#define MM_LEGACYFILETRANSFERCONFIG_H

#include "LegacyConnectionSocketConfig.h"

#include <QHostAddress>
#include <QString>
#include <QUuid>

#include <functional>

/**
 * @struct LegacyFileTransferConfig
 * @brief What the legacy file transfer engine needs from its owner: the socket config for its file-port connections, where to listen, where partials live, and its two timeouts.
 *
 * What is left of the old `Settings` once the port dropped the rest:
 * `defaultFileTransferPort` and `hostAddressToListen` as
 * listenPort/listenAddress; `cacheFolder` went, since a download's partial
 * is written beside the file it becomes (downloadFolderPath).
 * `fileTransferConfirmTimeout` survives as requestTimeoutMsecs only for the
 * stretch the socket's own handshake timeout does not cover; the idle check
 * during a transfer reuses the socket config's pongTimeoutMsecs, the old
 * `pongTimeout` the old `FileTransferPeer::onTickEvent()` read too.
 */
struct LegacyFileTransferConfig
{
  /** The HELLO, network password and timeouts every file-port socket is built with; the same values the chat connections use. */
  LegacyConnectionSocketConfig socketConfig;

  /** Who a HELLO on the file port is: the directory's answer (LegacyDirectory::userUuid()). Unset, as in the tests: what an empty directory says. */
  std::function<QUuid( const LegacyHello& )> peerUuidOf;

  /** The port the file listener tries first (the old `DEFAULT_FILE_TRANSFER_PORT`); any free port when it is taken. */
  quint16 listenPort{ 6476 };

  /** The address the file listener binds; the same one the native listener uses. */
  QHostAddress listenAddress{ QHostAddress::Any };

  /**
   * The download folder: a file's partial is written here, as
   * "<final name>.beepart", named when its download starts and renamed in
   * place by Core once complete; created if missing. Changed at run time
   * with LegacyFileTransferServer::setDownloadFolderPath().
   */
  QString downloadFolderPath;

  /**
   * How long a transfer may sit between its start and the first byte of
   * the file -- dial, handshake, request, header -- before it fails.
   * The old `FileTransferConfirmTimeout`, 30 s by default.
   */
  int requestTimeoutMsecs{ 30000 };
};

#endif // MM_LEGACYFILETRANSFERCONFIG_H
