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


#ifndef MM_APPACTIONS_H
#define MM_APPACTIONS_H

#include "AppAction.h"

class ShortcutSettings;

#include <QObject>

/**
 * @class AppActions
 * @brief The application's user commands, defined once: the desktop menu bar, the tray menu and any future global shortcut offer these same AppAction objects.
 *
 * A context property (`appActions`) like every controller in src/app/Main.cpp,
 * constructed after the translator so the labels come out translated. It owns
 * one AppAction per command and the rules for when each is enabled; it knows
 * nothing of Core and navigates nowhere -- AppActionRouter.qml turns a
 * triggered action into a screen, Main.cpp into a quit or a raised window.
 *
 * **Enabled by what is on screen, not by what exists**: Main.qml feeds
 * shellReady (its own `shell_visible` gate: a confirmed profile, no recovery
 * screen) and legacyImportAvailable (legacyImportController's own available).
 * Quit, Show, Close Window and the two folders are always enabled; Settings, About, Tip of the day, Find and Preset messages need the Shell,
 * whose screens they open; Import from BeeBEEP 5.x needs both. Back up... and
 * Restore from a backup file... need the Shell and backupAvailable (a
 * computer's; main() sets it), and Restore no backup being made: starting
 * again would end it half written. An action for a
 * feature that does not exist yet is never added disabled: it is added with
 * its feature.
 */
class AppActions : public QObject
{
  Q_OBJECT
  Q_PROPERTY( AppAction* show READ show CONSTANT )
  Q_PROPERTY( AppAction* settings READ settings CONSTANT )
  Q_PROPERTY( AppAction* about READ about CONSTANT )
  Q_PROPERTY( AppAction* tipOfTheDay READ tipOfTheDay CONSTANT )
  Q_PROPERTY( AppAction* importLegacy READ importLegacy CONSTANT )
  Q_PROPERTY( AppAction* backUp READ backUp CONSTANT )
  Q_PROPERTY( AppAction* restoreBackup READ restoreBackup CONSTANT )
  Q_PROPERTY( AppAction* fileTransfers READ fileTransfers CONSTANT )
  Q_PROPERTY( AppAction* openResourceFolder READ openResourceFolder CONSTANT )
  Q_PROPERTY( AppAction* openDataFolder READ openDataFolder CONSTANT )
  Q_PROPERTY( AppAction* find READ find CONSTANT )
  Q_PROPERTY( AppAction* presetMessages READ presetMessages CONSTANT )
  Q_PROPERTY( AppAction* hide READ hide CONSTANT )
  Q_PROPERTY( AppAction* closeWindow READ closeWindow CONSTANT )
  Q_PROPERTY( AppAction* quit READ quit CONSTANT )
  Q_PROPERTY( bool shellReady READ isShellReady WRITE setShellReady NOTIFY shellReadyChanged )
  Q_PROPERTY( bool legacyImportAvailable READ isLegacyImportAvailable WRITE setLegacyImportAvailable NOTIFY legacyImportAvailableChanged )
  Q_PROPERTY( bool backupAvailable READ isBackupAvailable NOTIFY backupAvailableChanged )

public:
  /** @brief Creates every action, with Settings/About/Import disabled until the Shell is shown. */
  explicit AppActions( QObject* parent = nullptr );

  /**
   * @brief Gives BeeBEEP's own actions the keys shortcuts says -- none while its switch is off (the default).
   *
   * Main.cpp calls it at start and whenever the switch or a key changes;
   * the standard keys (Quit, Find, Settings) are the platform's and are
   * never touched.
   * @param shortcuts The user's choice, `[Shortcuts]`.
   */
  void applyShortcuts( const ShortcutSettings& shortcuts );

  /** @brief Brings the main window back, e.g. from the tray. */
  [[nodiscard]] inline AppAction* show() const noexcept;

  /** @brief Opens the Settings tab. */
  [[nodiscard]] inline AppAction* settings() const noexcept;

  /** @brief Opens the About screen (CreditsScreen.qml). */
  [[nodiscard]] inline AppAction* about() const noexcept;

  /** @brief Shows the next tip not seen on the Chats list's card, tips on or off (TipController::showNow()). */
  [[nodiscard]] inline AppAction* tipOfTheDay() const noexcept;

  /** @brief Opens the import of an old BeeBEEP 5.x installation (LegacyImportScreen.qml), a tool of the Apps tab. */
  [[nodiscard]] inline AppAction* importLegacy() const noexcept;

  /** @brief Opens the backup's dialog (BackupDialog.qml), the Shell's one. */
  [[nodiscard]] inline AppAction* backUp() const noexcept;

  /** @brief Picks a backup file and asks to restore it: BeeBEEP starts again to do it (RestoreBackupFlow.qml). */
  [[nodiscard]] inline AppAction* restoreBackup() const noexcept;

  /** @brief Opens the file transfers (FileTransfersScreen.qml), a tool of the Apps tab. */
  [[nodiscard]] inline AppAction* fileTransfers() const noexcept;

  /**
   * @brief Opens the system's file manager on the administrator's folder (beebeep.rc), or the installation's while there is none.
   *
   * **For the person told "put this file there"**, who would otherwise have
   * to know the path by heart. Enabled before the Shell too: a person stuck
   * at the first run or the recovery screen is the one asked for a file.
   */
  [[nodiscard]] inline AppAction* openResourceFolder() const noexcept;

  /** @brief Opens the system's file manager on the data folder -- for "send me your log"; enabled from the start, like openResourceFolder(). */
  [[nodiscard]] inline AppAction* openDataFolder() const noexcept;

  /** @brief Opens the search of the list on screen -- Chats or Users (ListSearchHeader.qml); Ctrl+F / Cmd+F. */
  [[nodiscard]] inline AppAction* find() const noexcept;

  /**
   * @brief Opens the composer's preset messages in the conversation on screen, or their list elsewhere (PresetMessagesScreen.qml).
   *
   * Its key (Ctrl+Shift+P by default) only once the user turns BeeBEEP's
   * own keys on, see applyShortcuts(); enabled with the Shell, whose
   * screens it opens.
   */
  [[nodiscard]] inline AppAction* presetMessages() const noexcept;
  /** @brief Hide the window at once: to the tray, or minimized where there is no tray -- the old client's "minimize all chats"; its key (Ctrl+M by default, Cmd+Shift+H on macOS) only once the user turns BeeBEEP's own keys on, see applyShortcuts(). */
  [[nodiscard]] inline AppAction* hide() const noexcept;

  /** @brief Closes the main window as its own close button does (Cmd+W): the macOS menu bar's File entry, where the window closes and BeeBEEP stays. */
  [[nodiscard]] inline AppAction* closeWindow() const noexcept;
  /** @brief Really quits -- never the close-to-tray path. */
  [[nodiscard]] inline AppAction* quit() const noexcept;

  /** @brief Whether Main.qml is showing the Shell (a confirmed profile, no recovery screen). */
  [[nodiscard]] inline bool isShellReady() const noexcept;
  void setShellReady( bool ready );

  /** @brief Whether this build and machine can import an old installation (LegacyImportController::available). */
  [[nodiscard]] inline bool isLegacyImportAvailable() const noexcept;
  void setLegacyImportAvailable( bool available );

  /** @return Whether this build backs up and restores: a computer's, set by main(); false until then, as on a phone. */
  [[nodiscard]] inline bool isBackupAvailable() const noexcept;
  void setBackupAvailable( bool available );
  /** @brief A backup is being made (BackupController::isRunning()): Restore waits for its end. */
  void setBackupRunning( bool running );

  /**
   * @brief A game or a utility plugin chosen in the menu bar's Apps menu: appRequested(), once the Shell is shown.
   *
   * **One command for every plugin**: the plugins come and go at run time,
   * so they are not actions of their own; the menu names the plugin and
   * whether to play alone or with others, the Shell does the rest.
   * @param plugin_id A registered plugin.
   * @param with_others False to play alone (a mode for one), true for Play with... (the participant picker).
   */
  Q_INVOKABLE void requestApp( const QString& plugin_id, bool with_others );

signals:
  void shellReadyChanged();
  void legacyImportAvailableChanged();
  void backupAvailableChanged();
  /** @brief requestApp(): AppActionRouter.qml hands it to the Shell. */
  void appRequested( const QString& plugin_id, bool with_others );

private:
  /** @brief Applies the enabled rules of this class's own comment to every action. */
  void updateEnabled();

  AppAction* mp_show;
  AppAction* mp_settings;
  AppAction* mp_about;
  AppAction* mp_tipOfTheDay;
  AppAction* mp_importLegacy;
  AppAction* mp_backUp;
  AppAction* mp_restoreBackup;
  AppAction* mp_fileTransfers;
  AppAction* mp_openResourceFolder;
  AppAction* mp_openDataFolder;
  AppAction* mp_find;
  AppAction* mp_presetMessages;
  AppAction* mp_hide;
  AppAction* mp_closeWindow;
  AppAction* mp_quit;
  bool m_shellReady = false;
  bool m_legacyImportAvailable = false;
  bool m_backupAvailable = false;
  bool m_backupRunning = false;
};

// Inline Functions
inline AppAction* AppActions::show() const noexcept { return mp_show; }
inline AppAction* AppActions::settings() const noexcept { return mp_settings; }
inline AppAction* AppActions::about() const noexcept { return mp_about; }
inline AppAction* AppActions::tipOfTheDay() const noexcept { return mp_tipOfTheDay; }
inline AppAction* AppActions::importLegacy() const noexcept { return mp_importLegacy; }
inline AppAction* AppActions::backUp() const noexcept { return mp_backUp; }
inline AppAction* AppActions::restoreBackup() const noexcept { return mp_restoreBackup; }
inline AppAction* AppActions::fileTransfers() const noexcept { return mp_fileTransfers; }
inline AppAction* AppActions::openResourceFolder() const noexcept { return mp_openResourceFolder; }
inline AppAction* AppActions::openDataFolder() const noexcept { return mp_openDataFolder; }
inline AppAction* AppActions::find() const noexcept { return mp_find; }
inline AppAction* AppActions::presetMessages() const noexcept { return mp_presetMessages; }
inline AppAction* AppActions::hide() const noexcept { return mp_hide; }
inline AppAction* AppActions::closeWindow() const noexcept { return mp_closeWindow; }
inline AppAction* AppActions::quit() const noexcept { return mp_quit; }
inline bool AppActions::isShellReady() const noexcept { return m_shellReady; }
inline bool AppActions::isLegacyImportAvailable() const noexcept { return m_legacyImportAvailable; }
inline bool AppActions::isBackupAvailable() const noexcept { return m_backupAvailable; }

#endif // MM_APPACTIONS_H
