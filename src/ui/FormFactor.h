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



#ifndef MM_FORMFACTOR_H
#define MM_FORMFACTOR_H

#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QSizeF>
#include <QString>

#include <optional>

class QWindow;

/**
 * @class FormFactor
 * @brief What the device is -- a phone, a tablet or a computer -- and so whether the window may show two columns.
 *
 * **The one place the rule lives**: on a phone always ONE column, upright
 * and turned; on a tablet and a computer two columns once the window is
 * wideBreakpoint wide. Shell.qml's isWide and DatePicker.qml's wide read
 * isPhone and wideBreakpoint from here, and nothing else decides it. **A
 * property of the device, not of the window**: a phone is Android or iOS
 * with a screen whose shorter side is under 600 device-independent pixels
 * (Android's own line between a phone and a tablet); a Linux, Windows or
 * macOS device is never a phone by this rule, whatever its screen -- a
 * laptop at 200% is 960x540 and still a computer. The screen that counts
 * is the one the watched window is on, followed as it changes (an
 * external display, a foldable opened or closed): isPhone may change
 * while the program runs, and the layout follows it like any resize.
 * **--form-factor=phone|tablet|desktop** (development builds only, like
 * --rc-file) forces the answer, for the screenshots of a phone taken on a
 * computer; the tests force it through setForcedKind().
 */
class FormFactor : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool isPhone READ isPhone NOTIFY isPhoneChanged )
  Q_PROPERTY( bool isTouch READ isTouch NOTIFY isTouchChanged )
  Q_PROPERTY( int wideBreakpoint READ wideBreakpoint CONSTANT )
  Q_PROPERTY( int narrowestColumnWidth READ narrowestColumnWidth CONSTANT )

public:
  /** @brief What the device is. Runtime only: never stored, never on the wire. In CommandLineOptions::formFactorWords()' order. */
  enum class Kind : quint8
  {
    Phone,
    Tablet,
    Desktop
  };

  explicit FormFactor( QObject* parent = nullptr );

  /**
   * @brief The rule itself: a phone is a mobile platform with a screen whose shorter side is under 600.
   * @param mobile_platform Android or iOS (isMobilePlatform() on this build).
   * @param screen_size The screen's size in device-independent pixels, either orientation.
   */
  [[nodiscard]] static Kind detect( bool mobile_platform, const QSizeF& screen_size ) noexcept;

  /** @brief True on a build for Android or iOS. */
  [[nodiscard]] static constexpr bool isMobilePlatform() noexcept;

  /** @brief kind for --form-factor's word ("phone", "tablet", "desktop"); nullopt for anything else. */
  [[nodiscard]] static std::optional<Kind> kindFromWord( const QString& word );

  /** @brief Forces kind whatever the screen says, from now on -- --form-factor and the tests. */
  void setForcedKind( Kind kind );

  /** @brief Follows the screen window is on, and its size: the main window, from Main.qml. */
  Q_INVOKABLE void watchWindow( QWindow* p_window );

  [[nodiscard]] Kind kind() const noexcept { return m_kind; }
  [[nodiscard]] bool isPhone() const noexcept { return m_kind == Kind::Phone; }
  /**
   * @brief True where a person taps rather than clicks: Android and iOS, phone and tablet alike -- the words a hint uses.
   *
   * **Deliberately the platform, not the screen**: a tablet is touched as a phone is. A computer's answer is false, unless
   * --form-factor forces a phone or a tablet: a screenshot of a phone taken on a computer says what a phone says.
   */
  [[nodiscard]] bool isTouch() const noexcept { return isMobilePlatform() || ( m_forcedKind && *m_forcedKind != Kind::Desktop ); }
  /** @brief The window width from which a tablet or a computer shows two columns: the rail, the divider and two columns of narrowestColumnWidth. */
  [[nodiscard]] static int wideBreakpoint() noexcept;
  /** @brief The least either column of two gets, the list and the conversation: the narrowest phone's width. */
  [[nodiscard]] static int narrowestColumnWidth() noexcept;

signals:
  void isPhoneChanged();
  void isTouchChanged();

private:
  void watchScreen();
  void evaluate();

  QPointer<QWindow> mp_window;
  QMetaObject::Connection m_screenConnection;
  std::optional<Kind> m_forcedKind;
  Kind m_kind = Kind::Desktop;

};

constexpr bool FormFactor::isMobilePlatform() noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return true;
#else
  return false;
#endif
}

#endif // MM_FORMFACTOR_H
