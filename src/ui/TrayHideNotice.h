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

#ifndef MM_TRAYHIDENOTICE_H
#define MM_TRAYHIDENOTICE_H

#include <QObject>
#include <QString>

#include <functional>

class QSettings;

/**
 * @class TrayHideNotice
 * @brief The first time the close button sends the window to the tray, says that BeeBEEP is still running: once per installation.
 *
 * A person who closes the window must not think BeeBEEP ended, as
 * Telegram tells it the first time on Windows. **Either the person is
 * told, or the next close tries again**: the words go to the desktop's own
 * notifications when the system will show them (Delivery::Shown); where
 * it cannot -- BeeBEEP's notifications off, the system's switch for
 * BeeBEEP off, do-not-disturb or Focus, no notification service -- the
 * window says them itself before it goes (Delivery::InWindow: the caller
 * shows them with OK, then saidInWindow()). The record
 * (`SystemTray/HideNoticeShown`) is written only when one of the two was
 * shown; a ring on screen (Delivery::Later) says nothing and leaves it
 * unset.
 *
 * **Nothing where the desktop has no tray**: the window is minimized
 * there, still in the taskbar. **Nothing without a show function**: on
 * macOS the window closes and the application stays in the Dock, as every
 * Mac application does, and nobody is told -- Main.cpp gives none there.
 */
class TrayHideNotice : public QObject
{
  Q_OBJECT
  /** The notice's title, for the window that says it itself. */
  Q_PROPERTY( QString noticeTitle READ noticeTitle CONSTANT )
  /** The notice's words, for the window that says it itself. */
  Q_PROPERTY( QString noticeText READ noticeText CONSTANT )
public:
  /** @brief Where the notice went, as the show function answers. */
  enum class Delivery
  {
    Shown,    /**< Handed to a system that shows it. */
    InWindow, /**< The system cannot show it: the window must say it. */
    Later     /**< Not now (something rings): nothing said, the next close tries again. */
  };

  /** @brief Shows a notice where the system can, or says where it could not (NotificationController::notifyPutAway()). */
  using ShowFunction = std::function<Delivery( const QString& title, const QString& text )>;

  /**
   * @param settings This installation's settings, where the notice shown is recorded; must outlive this object.
   * @param show What shows the words; empty, nothing is ever said.
   * @param parent Optional QObject parent.
   */
  TrayHideNotice( QSettings& settings, ShowFunction show, QObject* parent = nullptr );

  /** @brief Whether the words were shown once already: never again. */
  [[nodiscard]] bool wasShown() const;

  /**
   * @brief The close button is putting the window away.
   * @param to_tray True when it goes to the tray; false when it is minimized (no tray), which says nothing.
   * @return True when the window must say the notice itself (noticeTitle, noticeText, OK) before it goes, then call saidInWindow().
   */
  Q_INVOKABLE bool windowClosedAway( bool to_tray );

  /** @brief The window said the notice itself and the person closed it: recorded, never again. */
  Q_INVOKABLE void saidInWindow();

  [[nodiscard]] static QString title();
  [[nodiscard]] static QString text();
  [[nodiscard]] QString noticeTitle() const { return title(); }
  [[nodiscard]] QString noticeText() const { return text(); }

private:
  QSettings& m_settings;
  ShowFunction m_show;
};

#endif // MM_TRAYHIDENOTICE_H
