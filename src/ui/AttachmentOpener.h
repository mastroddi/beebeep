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

#ifndef MM_ATTACHMENTOPENER_H
#define MM_ATTACHMENTOPENER_H

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantMap>

#include <functional>

/**
 * @class AttachmentOpener
 * @brief The one road by which a peer's file or link is handed to the system: a received attachment, an archived chat's
 *        file or link, an invitation's store address, a link in a system line.
 *
 * What runs or installs (RunnableFileType), and a path on another computer
 * (ChatArchiveLink::isNetworkPath()), is never handed over directly:
 * confirmationNeeded() goes to the screens, whose one function asks the
 * person, and openConfirmed() carries out a yes. A link is handed over only
 * for http, https or mailto; an invitation's store address always asks
 * first (openStoreLink()), naming who sent it and what it is for.
 * **Deliberately the question for one's own message too**: a file the
 * person sent may be one they received and sent again (the file picker
 * reaches the download folder), so the message's direction says nothing of
 * where the file came from. **Deliberately C++, not QML's
 * Qt.openUrlExternally()**: the rule is in one place, testable, and the QML
 * conventions test refuses an openUrlExternally that is not the app's own.
 */
class AttachmentOpener : public QObject
{
  Q_OBJECT

public:
  /** @brief What hands a URL to the system; QDesktopServices::openUrl() unless a test gives its own. */
  using SystemOpener = std::function<bool( const QUrl& )>;

  explicit AttachmentOpener( QObject* parent = nullptr );
  explicit AttachmentOpener( SystemOpener system_opener, QObject* parent = nullptr );

  /**
   * @brief Opens the local file at path, or asks first.
   * @param path The saved file, or a link's path.
   * @param sender Who sent it, as the question names them ("Open it only if you trust %1").
   * @return "opened", "asked" (confirmationNeeded() was emitted: a file that runs or installs, or one on another computer),
   *         "missing" (no file there), or "refused" (the system would not).
   */
  Q_INVOKABLE QString openFile( const QString& path, const QString& sender = QString() );

  /**
   * @brief Opens link: an http, https or mailto address directly, a file or a network path as openFile() would.
   * @return As openFile(), or "refused" for any other scheme.
   */
  Q_INVOKABLE QString openLink( const QString& link, const QString& sender = QString() );

  /**
   * @brief Asks before opening an invitation's store address: "%1 sent this link to get %2."
   * @return "asked", or "refused" for anything but an https address with a host.
   */
  Q_INVOKABLE QString openStoreLink( const QString& link, const QString& sender, const QString& plugin_name );

  /** @brief The person said yes to confirmationNeeded( kind, target ): target is handed to the system. */
  Q_INVOKABLE bool openConfirmed( const QString& kind, const QString& target );

signals:
  /**
   * @brief target is to open once the person agrees.
   * @param kind "runnable" (it runs or installs), "network" (on another computer) or "store" (an invitation's store address).
   * @param details What the question names: `fileName` and `sender` (runnable), `host` (network), `host`, `sender` and `plugin` (store).
   */
  void confirmationNeeded( const QString& kind, const QString& target, const QVariantMap& details );

private:
  /** @brief Hands url to the system, the one place that does; a refusal is logged by its scheme alone. */
  bool openWithSystem( const QUrl& url );

  SystemOpener m_systemOpener;
};

#endif // MM_ATTACHMENTOPENER_H
