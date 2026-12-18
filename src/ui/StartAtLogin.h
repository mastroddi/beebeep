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

#ifndef MM_STARTATLOGIN_H
#define MM_STARTATLOGIN_H

#include "StartAtLoginStoreInterface.h"

#include <QObject>
#include <QSettings>

#include <memory>
#include <optional>

/**
 * @class StartAtLogin
 * @brief The "Start BeeBEEP when you log in" switch and its rules, over one system's store.
 *
 * Without a store it is unavailable: a phone, or a run with --data-folder.
 */
class StartAtLogin : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( bool defaultOn READ isDefaultOn CONSTANT )
  Q_PROPERTY( bool on READ isOn NOTIFY onChanged )
  Q_PROPERTY( bool heldOffBySystem READ isHeldOffBySystem NOTIFY onChanged )
  Q_PROPERTY( bool startKnown READ isStartKnown NOTIFY startKnownChanged )

public:
  /** @brief How this start began, for windowAtStart(). */
  struct StartFacts
  {
    bool startedAtLogin = false;
    bool firstStartOfThisBuild = false;
    bool startKnown = true; /**< False while the system has yet to say whether the login item started this run (learnStart()). */
  };

  /**
   * @param store This system's piece; null when there is no switch here.
   * @param executable What the entry names: currentExecutable() in the application.
   * @param default_on The first-run switch's position: defaultOn().
   * @param start_facts How this start began.
   * @param parent Optional QObject parent.
   */
  StartAtLogin( std::unique_ptr<StartAtLoginStoreInterface> store, const QString& executable, bool default_on, const StartFacts& start_facts,
                QObject* parent = nullptr );

  /** @brief The argument the login entry passes, so the application knows who started it. */
  static constexpr auto c_argument = "--started-at-login";

  /** @brief The real executable: an AppImage's own file ($APPIMAGE), not the mount it runs from. */
  [[nodiscard]] static QString currentExecutable();

  /** @brief The administrator's word when there is one, else on unless this is a portable copy. */
  [[nodiscard]] static bool defaultOn( std::optional<bool> administrator, bool portable ) noexcept;

  /** @brief Whether build differs from the one that last started here; remembers build. */
  [[nodiscard]] static bool noteStartOfBuild( QSettings& settings, const QString& build );

  [[nodiscard]] bool isAvailable() const noexcept;
  [[nodiscard]] bool isDefaultOn() const noexcept;
  /**
   * @brief Whether the system starts this application at login: the entry on, and naming a program that is there.
   *
   * **Deliberately off for an entry naming a program that is gone** and is
   * not this one -- a move followMovedExecutable() could not write again:
   * the desktop skips such an entry (TryExec), so the switch says what
   * happens at login, not what the file holds.
   */
  [[nodiscard]] bool isOn() const;
  [[nodiscard]] bool isHeldOffBySystem() const;

  /** @brief Opens the system's page where an entry held off can be turned back on. */
  Q_INVOKABLE void openSystemSettings();

  /** @brief Writes or removes the entry; the switch then reads the system, so a failure leaves it as it was. */
  Q_INVOKABLE void setOn( bool on );

  /** @brief Whether startedAtLogin is known; windowAtStart() waits for it. */
  [[nodiscard]] bool isStartKnown() const noexcept;

  /** @brief The system's late word on how this run started; once, the first time. */
  void learnStart( bool started_at_login );

  /**
   * @brief "open", "hidden" or "minimized": how the window comes up at this start (SmartStartWindow).
   * @param tray_available Whether the desktop shows a tray icon now.
   * @param needs_the_person Whether something at the start asks the person, so the window must be seen.
   * @param chosen_start "At start" (StartWindowSetting): "normal", "minimized" or "tray"; another word is "normal".
   */
  [[nodiscard]] Q_INVOKABLE QString windowAtStart( bool tray_available, bool needs_the_person, const QString& chosen_start = QString() ) const;

  /** @brief At each start: an entry whose executable no longer exists is written again for this one. */
  void followMovedExecutable();

signals:
  void onChanged();
  void startKnownChanged();

private:
  /** @brief Whether the entry names this executable, another that exists, or none at all (a system that keeps no path). */
  [[nodiscard]] bool namesAProgramThatIsThere() const;

  std::unique_ptr<StartAtLoginStoreInterface> mp_store;
  QString m_executable;
  bool m_isDefaultOn;
  StartFacts m_startFacts;
};

#endif // MM_STARTATLOGIN_H
