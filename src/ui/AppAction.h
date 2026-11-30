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


#ifndef MM_APPACTION_H
#define MM_APPACTION_H

#include <QKeySequence>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariant>

/**
 * @class AppAction
 * @brief One user command of the application -- Settings, Quit, About... -- defined once for every surface that offers it.
 *
 * Owned by AppActions, which is the only place that creates one and
 * decides when it is enabled. The desktop menu bar (an `Action` bound to
 * text/shortcut/enabled that calls trigger()), the tray's QMenu and a
 * future global shortcut all reach the same object, so a command has one
 * translation and one code path.
 *
 * **It states an intent, never navigates**: trigger() only emits
 * triggered(); whoever can act on it listens -- Shell.qml's
 * AppActionRouter.qml for a screen, src/app/Main.cpp for quitting or
 * raising the window.
 */
class AppAction : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QString text READ text CONSTANT )
  Q_PROPERTY( QVariant shortcut READ shortcut NOTIFY shortcutChanged )
  Q_PROPERTY( QString shortcutText READ shortcutText NOTIFY shortcutChanged )
  Q_PROPERTY( bool enabled READ isEnabled NOTIFY enabledChanged )
  Q_PROPERTY( QString iconName READ iconName CONSTANT )
  Q_PROPERTY( QUrl iconSource READ iconSource CONSTANT )

public:
  /**
   * @brief Constructs an enabled action.
   * @param text The translated label, "..." included when the action opens something that asks for more.
   * @param shortcut The platform's standard key for it, or QKeySequence::UnknownKey for none.
   * @param parent The owning AppActions.
   */
  AppAction( const QString& text, QKeySequence::StandardKey shortcut, QObject* parent );

  /**
   * @brief Constructs an enabled action with a key of our own, for a command no standard key names.
   *
   * **Only where the platforms have no standard key** (Hide): BeeBEEP's
   * own key, which the user chooses and turns on (ShortcutSettings);
   * AppActions sets it through setKeySequence(). Written with "Ctrl",
   * which Qt reads as Cmd on macOS.
   * @param text The translated label.
   * @param key_sequence The key, or an empty one for none (an own key's state until the user turns them on).
   * @param parent The owning AppActions.
   */
  AppAction( const QString& text, const QKeySequence& key_sequence, QObject* parent );

  /** @brief The translated label every surface shows. */
  [[nodiscard]] inline const QString& text() const noexcept;

  /** @brief The shortcut as a QML `Action.shortcut` takes it -- the standard key (an int) or our own key (its portable text) -- or an invalid QVariant for none. */
  [[nodiscard]] QVariant shortcut() const;

  /** @brief The shortcut as this platform writes it ("Ctrl+Q" here, "Cmd+Q" on macOS), empty when there is none or the platform binds nothing to the standard key -- what AppMenuItem.qml prints beside the label. */
  [[nodiscard]] QString shortcutText() const;

  /** @brief The standard key itself, QKeySequence::UnknownKey for none. */
  [[nodiscard]] inline QKeySequence::StandardKey standardKey() const noexcept;

  /**
   * @brief Sets an own key -- ShortcutSettings' choice, or none while the own keys are off; emits shortcutChanged() on a real change.
   *
   * Only for an action built without a standard key: a standard key is the
   * platform's and never changes.
   * @param key_sequence The key, empty for none.
   */
  void setKeySequence( const QKeySequence& key_sequence );

  /** @brief The file stem of its icon under assets/icons/ ("settings"), drawn beside the label in the menu bar; empty for none. */
  [[nodiscard]] inline const QString& iconName() const noexcept;

  /** @brief Sets the icon's name; only AppActions calls it, once, before any surface reads it. */
  void setIconName( const QString& icon_name );

  /** @brief A picture of its own drawn in the icon's place, in its colours (a Mini App's, `image://miniapp/...`); empty for none, the icon then. */
  [[nodiscard]] inline const QUrl& iconSource() const noexcept;

  /** @brief Sets the picture; only its owner calls it, once, before any surface reads it. */
  void setIconSource( const QUrl& icon_source );

  /** @brief Whether trigger() does anything right now -- see AppActions for the rules. */
  [[nodiscard]] inline bool isEnabled() const noexcept;

  /** @brief Sets whether trigger() does anything; only AppActions calls it. */
  void setEnabled( bool enabled );

  /**
   * @brief Emits triggered() when enabled.
   * @return True if it was emitted.
   */
  Q_INVOKABLE bool trigger();

signals:
  void enabledChanged();

  /** @brief setKeySequence() changed the key. */
  void shortcutChanged();

  /** @brief The user asked for this command, from whichever surface. */
  void triggered();

private:
  QString m_text;
  QKeySequence::StandardKey m_standardKey;
  QKeySequence m_keySequence; /**< Our own key, when m_standardKey is UnknownKey; empty otherwise. */
  QString m_iconName;
  QUrl m_iconSource;
  bool m_enabled = true;
};

// Inline Functions
inline const QString& AppAction::text() const noexcept { return m_text; }
inline QKeySequence::StandardKey AppAction::standardKey() const noexcept { return m_standardKey; }
inline const QString& AppAction::iconName() const noexcept { return m_iconName; }
inline const QUrl& AppAction::iconSource() const noexcept { return m_iconSource; }
inline bool AppAction::isEnabled() const noexcept { return m_enabled; }

#endif // MM_APPACTION_H
