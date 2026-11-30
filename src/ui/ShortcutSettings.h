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

#ifndef MM_SHORTCUTSETTINGS_H
#define MM_SHORTCUTSETTINGS_H

#include <QKeySequence>
#include <QObject>
#include <QString>
#include <QStringList>

class QSettings;

/**
 * @class ShortcutSettings
 * @brief BeeBEEP's own keyboard shortcuts: off by default, one key per own action, chosen by the user -- `[Shortcuts]` in the settings file.
 *
 * **Only BeeBEEP's own keys** (as the old client did with `UseShortcuts`
 * false by default): a command the platforms have a standard key for
 * (Quit, Find, Settings, Copy...) keeps that key, always, and is never
 * listed here. An own key -- Hide, Ctrl+M (Cmd+Shift+H on macOS) -- does nothing
 * until the user turns them on (Settings > Keyboard shortcuts), and each
 * can be set to another key or reset to its default. A key already given
 * to another own action is refused, so one key never means two things.
 * AppActions::applyShortcuts() gives each AppAction the key this says; a
 * turned-off switch gives them none, and the menu then shows none.
 *
 * Keys are stored as QKeySequence::PortableText ("Ctrl+M"; Qt reads Ctrl
 * as Cmd on macOS), an absent key meaning its default. Own action ids are
 * the settings keys: `HideToTray`, `PresetMessages`.
 */
class ShortcutSettings : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged )
  Q_PROPERTY( QStringList actionIds READ actionIds CONSTANT )

public:
  /**
   * @brief Loads the switch and the keys.
   * @param settings The process's settings file; must outlive this object.
   * @param parent Optional QObject parent.
   */
  explicit ShortcutSettings( QSettings& settings, QObject* parent = nullptr );

  /** @brief The id of Hide's own key -- also its settings key. */
  static constexpr const char* c_hideToTray = "HideToTray";
  /** @brief The id of the preset messages' own key (the composer's picker) -- also its settings key. */
  static constexpr const char* c_presetMessages = "PresetMessages";

  /** @brief Whether BeeBEEP's own keys work at all -- `Shortcuts/Enabled`, false unless the user turned them on. */
  [[nodiscard]] bool isEnabled() const noexcept;

  /**
   * @brief Turns BeeBEEP's own keys on or off, persisted.
   * @param enabled True to make them work.
   */
  void setEnabled( bool enabled );

  /** @brief Every own action's id, in the order the settings page lists them. */
  [[nodiscard]] QStringList actionIds() const;

  /**
   * @brief The key action_id has now, whether or not the keys are enabled.
   * @param action_id One of actionIds().
   * @return Its chosen key, or its default when none was chosen; empty for an unknown id.
   */
  [[nodiscard]] QKeySequence key( const QString& action_id ) const;

  /**
   * @brief The key as this platform writes it ("Ctrl+M", "⇧⌘H" on macOS), for the settings page.
   * @param action_id One of actionIds().
   * @return The native text of key( action_id ).
   */
  Q_INVOKABLE QString keyText( const QString& action_id ) const;

  /**
   * @brief Whether action_id has a key other than its default.
   * @param action_id One of actionIds().
   * @return True when the user chose one.
   */
  Q_INVOKABLE bool isCustomized( const QString& action_id ) const;

  /**
   * @brief Gives action_id the key pressed on the settings page, persisted.
   *
   * **Refused**: a key with no Ctrl, Alt or Meta (a plain letter would
   * steal typing), a lone modifier, a key another own action already
   * has, and a key the platform itself owns -- on macOS the application
   * menu's Hide (Cmd+H) and Hide Others (Cmd+Alt+H), and every app's
   * Minimize (Cmd+M).
   * @param action_id One of actionIds().
   * @param key The Qt::Key pressed, as QML's KeyEvent.key gives it.
   * @param modifiers The Qt::KeyboardModifiers held, as KeyEvent.modifiers gives them.
   * @return True if the key was taken; false, and nothing changed, if it was refused.
   */
  Q_INVOKABLE bool setKey( const QString& action_id, int key, int modifiers );

  /**
   * @brief Gives action_id its default key back, persisted.
   * @param action_id One of actionIds().
   */
  Q_INVOKABLE void resetKey( const QString& action_id );

signals:
  void enabledChanged();

  /** @brief A key changed, by setKey() or resetKey(). */
  void keysChanged();

private:
  /** @brief The default of action_id, empty for an unknown id. */
  [[nodiscard]] static QKeySequence defaultKey( const QString& action_id );
  /** @brief Whether the platform itself owns key, so no own action may take it: on macOS Cmd+H and Cmd+Alt+H, the application menu's, and Cmd+M, Minimize. */
  [[nodiscard]] static bool isPlatformKey( const QKeySequence& key );

  QSettings& m_settings;
  bool m_enabled = false;
};

#endif // MM_SHORTCUTSETTINGS_H
