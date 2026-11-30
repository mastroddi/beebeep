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


#ifndef MM_BATTERYEXEMPTION_H
#define MM_BATTERYEXEMPTION_H

#include <QObject>

#include <functional>

class QSettings;

/**
 * @class BatteryExemption
 * @brief Whether Android holds BeeBEEP back to save battery: asked once to let it run, its state said in Settings.
 *
 * Three states, read from the system: **Exempt** (BeeBEEP is out of the
 * battery optimization, "Unrestricted" in its battery page), **Optimized**
 * (the default: Doze and the app standby may hold it back while the phone
 * sleeps) and **Restricted** (the person chose "Restricted": Android stops
 * it in the background; it wins over the other two).
 *
 * The exemption is asked **once**, and only after BeeBEEP's own sentence:
 * askOnce() records that it asked (`Android/BatteryExemptionAsked`) and
 * sets `askPending`, the cue for that sentence; its Allow calls
 * request(), the system's own question, its Not now dismiss(). **A state,
 * not a signal**: the profile that lets BeeBEEP ask is the one that loads
 * the screens, so the sentence may be wanted before its dialog exists. Never
 * asked again by BeeBEEP itself; the Settings page keeps request() as a
 * button while BeeBEEP is Optimized, and openSettings() for a Restricted
 * one, which only the system's page undoes. When to ask -- the profile,
 * BeeBEEP in front, "Run in the background" on, no other question of the
 * system's on screen -- is the caller's facts.
 *
 * **The test seam is three functions** -- the state, the question, the
 * settings page --, Android's own by default; `available` is a
 * constructor flag, so a test shows the page's rows on a computer too.
 */
class BatteryExemption : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  Q_PROPERTY( bool exempt READ isExempt NOTIFY stateChanged )
  Q_PROPERTY( bool restricted READ isRestricted NOTIFY stateChanged )
  /** @brief BeeBEEP's sentence is due: until request() or dismiss(). */
  Q_PROPERTY( bool askPending READ isAskPending NOTIFY askPendingChanged )

public:
  /** @brief Whether this platform has the exemption at all: Android. */
  static constexpr bool c_availableHere =
#if defined( Q_OS_ANDROID )
    true;
#else
    false;
#endif

  /** @brief What the system does with BeeBEEP's battery use. */
  enum class State
  {
    Exempt = 0,
    Optimized = 1,
    Restricted = 2,
    NumStates
  };

  using StateFunction = std::function<State()>;
  using RequestFunction = std::function<bool()>;
  using OpenSettingsFunction = std::function<bool()>;

  /**
   * @param settings Where "asked" is recorded; must outlive this object.
   * @param available Whether this platform has it and Settings shows it (c_availableHere, or true in a test).
   * @param parent Optional QObject parent.
   */
  BatteryExemption( QSettings& settings, bool available = c_availableHere, QObject* parent = nullptr );

  /** @brief Test seam: replaces the system's state, its question and its settings page. */
  void setSystem( StateFunction state, RequestFunction request, OpenSettingsFunction open_settings );

  [[nodiscard]] bool isAvailable() const noexcept;
  [[nodiscard]] State state() const noexcept;
  [[nodiscard]] bool isExempt() const noexcept;
  [[nodiscard]] bool isRestricted() const noexcept;
  [[nodiscard]] bool isAskPending() const noexcept;

  /** @brief The facts hold (the caller's): records the question and sets askPending, unless asked before or nothing is to be asked. */
  void askOnce();
  /** @brief Reads the state again: BeeBEEP is active again, from the question or from the system's settings. */
  void refresh();
  /** @brief The system's own question to let BeeBEEP run; its app page where the question does not exist. */
  Q_INVOKABLE void request();
  /** @brief "Not now" to BeeBEEP's sentence: nothing more is asked. */
  Q_INVOKABLE void dismiss();
  /** @brief Opens BeeBEEP's page in Android's settings, where its battery use is chosen. */
  Q_INVOKABLE void openSettings();

signals:
  void stateChanged();
  void askPendingChanged();

private:
  void setAskPending( bool pending );

  QSettings& m_settings;
  const bool m_available;
  bool m_asked;
  bool m_askPending = false;
  State m_state = State::Exempt;
  StateFunction m_readState;
  RequestFunction m_request;
  OpenSettingsFunction m_openSettings;
};

#endif // MM_BATTERYEXEMPTION_H
