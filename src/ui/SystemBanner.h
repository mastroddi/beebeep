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
#ifndef MM_SYSTEMBANNER_H
#define MM_SYSTEMBANNER_H

#include <QColor>
#include <QObject>
#include <QString>
#include <QTimer>

/**
 * @class SystemBanner
 * @brief A short notice drawn by the system itself at the top of the window, above every native view, with a cross to close it.
 *
 * A Mini App's page is a native web view, which a phone's system draws above
 * the whole Qt Quick scene: a notice made in QML is under it, never over it.
 * This one is a view of the system's own, the application's icon beside the
 * text so that nobody takes it for the page's, put over the web view.
 *
 * **Deliberately here the time and what is shown, in a subclass the drawing**
 * (AndroidSystemBanner, IosSystemBanner): the rules are tested on a computer,
 * and the two systems cannot come to differ. This class itself draws nothing
 * and says isAvailable() false: what a computer uses, whose notices stay in
 * the scene.
 *
 * One banner at a time: a new one takes the place and the time of the one shown.
 */
class SystemBanner : public QObject
{
  Q_OBJECT
  /** False where the system has no banner of ours: the notice goes where every other goes. */
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( bool shown READ isShown NOTIFY shownChanged )

public:
  explicit SystemBanner( QObject* parent = nullptr );

  [[nodiscard]] virtual bool isAvailable() const noexcept { return false; }
  [[nodiscard]] bool isShown() const noexcept { return m_shown; }

  /**
   * @brief Shows text for msecs, in the two colours given; with action_text, a button of that name under it.
   * An empty text, or an unavailable banner, shows nothing.
   */
  Q_INVOKABLE void show( const QString& text, const QString& action_text, int msecs, const QColor& background, const QColor& ink );
  /** @brief Takes the banner away at once; nothing when none is shown. */
  Q_INVOKABLE void hide();

signals:
  void shownChanged();
  /** @brief The banner's text was tapped; the banner is gone already. */
  void tapped();
  /** @brief The banner's button was tapped; the banner is gone already. */
  void actionTriggered();

protected:
  /** @brief Draws the banner, in place of the one drawn before if any. */
  virtual void draw( const QString& text, const QString& action_text, const QString& close_name, const QColor& background, const QColor& ink );
  /** @brief Removes what draw() drew. */
  virtual void erase();

private:
  QTimer m_timer;
  bool m_shown = false;
};

#endif // MM_SYSTEMBANNER_H
