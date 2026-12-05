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

#ifndef MM_QMLREMOTEREFUSINGACCESSMANAGER_H
#define MM_QMLREMOTEREFUSINGACCESSMANAGER_H

#include <QNetworkAccessManager>

#include <atomic>

/**
 * @class QmlRemoteRefusingAccessManager
 * @brief The QML engine's network access: every request but a data: URL is refused, logged at warning, counted.
 *
 * Nothing of BeeBEEP's QML loads anything from a network: its images come
 * from qrc, our image providers or local files, which never reach a network
 * access manager. So a request here is markup that slipped into a text and
 * names a remote image -- a peer learning when and from where its name was
 * looked at. Refused by turning it into one for "about:blank", which no
 * scheme handler answers.
 *
 * **Deliberately lets a data: URL through**: its bytes are in the URL
 * itself, so nothing is fetched and nobody learns anything -- and the QML
 * engine sends some of them here (a model's thumbnail given as a data:
 * URL), where a refusal left the image blank.
 *
 * **Deliberately not the defence**: a Text's inline image with a
 * file://host or //host source is opened as a local file, and no Qt hook
 * sees that; plain text (PlainLabel, the QML conventions test) is what
 * stops it. This only catches the http, https and ftp that would slip
 * through a text left rich.
 */
class QmlRemoteRefusingAccessManager final : public QNetworkAccessManager
{
  Q_OBJECT

public:
  using QNetworkAccessManager::QNetworkAccessManager;

  /** @brief How many requests every instance refused since the process started; for tests. */
  [[nodiscard]] static int refusedCount() noexcept;

protected:
  QNetworkReply* createRequest( Operation operation, const QNetworkRequest& request, QIODevice* outgoing_data ) override;

private:
  static std::atomic<int> s_refusedCount;
};

#endif // MM_QMLREMOTEREFUSINGACCESSMANAGER_H
