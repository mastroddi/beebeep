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

#ifndef MM_CONSOLECONTROLLER_H
#define MM_CONSOLECONTROLLER_H

#include "ConsoleFacts.h"
#include "ConsoleFolderState.h"
#include "ConsoleScope.h"

#include <QObject>
#include <QString>
#include <QUrl>

class CoreClient;

/**
 * @class ConsoleController
 * @brief The console in Settings: switched on by the person's hand for this run, with a generated address and password.
 *
 * **Off at every start, and nothing written to disk**: a switch left on for
 * months cannot exist. switchOn() asks Core's side to start a console
 * with a one-role file built in memory at the scope chosen -- "Look only"
 * (`read`, the default) or "Act as you" (`user`), never `admin` -- a fresh
 * socket name and a fresh password each time; switchOff() cuts every
 * program at once with the farewell (ConsoleServer::closeAll()).
 *
 * **A console started from the command line is shown, never touched**:
 * startedFromCommandLine() with its description, and switchOn()/switchOff()
 * refused while it runs -- whoever started it decides its end, and one
 * process holds one console.
 *
 * connectedCount() and highestConnectedScope() follow whichever console
 * runs, whoever started it: the main window's banner reads them.
 *
 * **The folder for files is the one thing kept**: the folder a program
 * below `admin` may name files in (ConsoleFolderSetting, on Core's side),
 * or `--console-file-root`'s, shown and locked. Chosen only while off, as
 * the power is: a console's file root is fixed when it starts.
 *
 * Everything shown is read from the published ConsoleFacts, which hold no
 * password: the one this controller generated stays here, and goes to
 * Core's side only inside the start's own request.
 */
class ConsoleController : public QObject
{
  Q_OBJECT
  /** @brief False on Android and iOS: no other app can open our socket there, so the page does not exist. */
  Q_PROPERTY( bool available READ isAvailable CONSTANT )
  /** @brief A console runs, whoever started it. */
  Q_PROPERTY( bool on READ isOn NOTIFY stateChanged )
  /** @brief The running console was started from the command line: shown read-only, the switch absent. */
  Q_PROPERTY( bool startedFromCommandLine READ isStartedFromCommandLine NOTIFY stateChanged )
  /** @brief The command-line console in words, translated; empty otherwise. */
  Q_PROPERTY( QString commandLineDescription READ commandLineDescription NOTIFY stateChanged )
  /** @brief The command-line console's files in words (its folder, or that it cannot name any), translated; empty otherwise. */
  Q_PROPERTY( QString commandLineFiles READ commandLineFiles NOTIFY stateChanged )
  /** @brief The command-line console was started with --console-debug: its notice in the warning colour. */
  Q_PROPERTY( bool commandLineDebug READ isCommandLineDebug NOTIFY stateChanged )
  /** @brief "read" or "user": what the next switchOn() gives; only changed while off. */
  Q_PROPERTY( QString scope READ scope WRITE setScope NOTIFY scopeChanged )
  /** @brief The running console's full socket path (a pipe's name on Windows); empty while off. */
  Q_PROPERTY( QString address READ address NOTIFY stateChanged )
  /** @brief The password of the console switched on here; empty otherwise (a command-line console's is never known). */
  Q_PROPERTY( QString password READ password NOTIFY stateChanged )
  /** @brief How many programs are connected now, authenticated or not. */
  Q_PROPERTY( int connectedCount READ connectedCount NOTIFY connectedCountChanged )
  /** @brief A connected program may act (`user` or above); false when every one only watches or has not authenticated yet. */
  Q_PROPERTY( bool programMayAct READ programMayAct NOTIFY programMayActChanged )
  /** @brief The main window's banner and the tray's tooltip, translated: "controlling" or "watching"; empty while no program is connected. */
  Q_PROPERTY( QString bannerText READ bannerText NOTIFY bannerTextChanged )
  /** @brief Why the last switchOn() failed, in words; empty after a success. */
  Q_PROPERTY( QString lastError READ lastError NOTIFY stateChanged )
  /** @brief The folder in force for a console switched on here; empty: no file can be named. */
  Q_PROPERTY( QString folder READ folder NOTIFY folderChanged )
  /** @brief folder() as a local file URL, for FolderDialog.currentFolder; empty with no folder. */
  Q_PROPERTY( QUrl folderUrl READ folderUrl NOTIFY folderChanged )
  /** @brief folder() is `--console-file-root`'s: shown, not changeable. */
  Q_PROPERTY( bool folderLocked READ isFolderLocked NOTIFY folderChanged )
  /** @brief A folder is saved, good or not: it can be forgotten. */
  Q_PROPERTY( bool folderStored READ isFolderStored NOTIFY folderChanged )
  /** @brief Why a folder is refused, in words, naming it; empty when none is. */
  Q_PROPERTY( QString folderRefusal READ folderRefusal NOTIFY folderChanged )

public:
  /** @brief The password's 32 characters: lowercase and digits, no `l`, `o`, `0`, `1` -- nothing to confuse read aloud. */
  static constexpr const char* c_passwordAlphabet = "abcdefghijkmnpqrstuvwxyz23456789";
  static constexpr int c_passwordGroups = 3;
  static constexpr int c_passwordGroupLength = 5;

  /**
   * @brief Constructs the controller over the published console facts; a console already running is the command line's.
   * @param core_client Must outlive this controller.
   * @param parent Optional QObject parent.
   */
  explicit ConsoleController( CoreClient& core_client, QObject* parent = nullptr );

  /**
   * @brief Forgets the password; the console itself is left running.
   *
   * **Deliberately not switchOff()**: Main.cpp destroys this controller
   * before CoreServices, whose destructor closes the console with the
   * farewell `quitting` -- the process is ending, not the person switching
   * the console off.
   */
  ~ConsoleController() override;

  [[nodiscard]] bool isAvailable() const noexcept;
  [[nodiscard]] bool isOn() const noexcept;
  [[nodiscard]] bool isStartedFromCommandLine() const noexcept;
  [[nodiscard]] QString commandLineDescription() const;
  [[nodiscard]] QString commandLineFiles() const;
  [[nodiscard]] bool isCommandLineDebug() const noexcept;

  [[nodiscard]] QString scope() const;

  /**
   * @brief Chooses what the next console may do: "read" or "user".
   *
   * Refused while a console runs (a new scope is a new password and a new
   * console: switching off and on) and for any other word.
   */
  void setScope( const QString& scope_word );

  [[nodiscard]] QString address() const;
  [[nodiscard]] QString password() const { return m_password; }
  [[nodiscard]] int connectedCount() const noexcept;
  [[nodiscard]] bool programMayAct() const noexcept;
  [[nodiscard]] QString lastError() const { return m_lastError; }
  [[nodiscard]] QString folder() const;
  [[nodiscard]] QUrl folderUrl() const;
  [[nodiscard]] bool isFolderLocked() const noexcept { return m_folderState.locked; }
  [[nodiscard]] bool isFolderStored() const noexcept { return m_folderState.stored; }
  [[nodiscard]] QString folderRefusal() const;

  /**
   * @brief Asks to keep the folder at folder_url for the consoles switched on here.
   *
   * Refused while a console runs or starts, and with the folder locked. A
   * folder that cannot be the root is not saved: folderRefusal() says why.
   * @param folder_url A local folder URL, as FolderDialog.selectedFolder gives it; a non-local URL changes nothing.
   */
  Q_INVOKABLE void chooseFolder( const QUrl& folder_url );

  /** @brief Forgets the saved folder, deleting nothing; refused while a console runs or starts. */
  Q_INVOKABLE void forgetFolder();

  /** @brief Looks at the folder again: it may have gone since it was chosen. The page calls it on opening. */
  Q_INVOKABLE void refreshFolder();

  /**
   * @brief What the main window says while a program is connected, whoever started the console; empty while none is.
   *
   * **The power, not the count**: "A program is controlling BeeBEEP" once
   * one may act (\`user\` or above), "A program is watching BeeBEEP"
   * while every one only reads -- or has not authenticated yet, and so can
   * do nothing at all.
   */
  [[nodiscard]] QString bannerText() const;

  /**
   * @brief Asks for a console at scope() under a new name and a new password.
   *
   * It runs once the published facts say so; a start that fails (the
   * socket could not be taken) forgets the password and says why in
   * lastError().
   * @return False while a console runs or is being started, or where none is available.
   */
  Q_INVOKABLE bool switchOn();

  /** @brief Cuts every program with the farewell "Interrupted by user", then drops the password; a no-op unless switched on here. */
  Q_INVOKABLE void switchOff();

  /** @brief A new password: c_passwordGroups groups of c_passwordGroupLength characters of c_passwordAlphabet, joined by hyphens, from the system's CSPRNG. */
  [[nodiscard]] static QString generatePassword();

  /** @brief A new socket name: `gui-` and 8 random lowercase letters, from the system's CSPRNG. */
  [[nodiscard]] static QString generateSocketName();

signals:
  void stateChanged();
  void scopeChanged();
  void connectedCountChanged();
  void programMayActChanged();
  void bannerTextChanged();
  void folderChanged();

private:
  /** @brief Takes what Core's side found and notifies. */
  void applyFolderState( const ConsoleFolderState& folder_state );

  /** @brief Follows the published facts: the state's notifications, and the count and power. */
  void onConsoleFactsChanged();

  /** @brief The published facts of the console that runs. */
  [[nodiscard]] const ConsoleFacts& facts() const noexcept;

  /** @brief Takes the count and the power, and notifies whichever moved -- the banner's text with them. */
  void updateConnections( int count, bool may_act );

  /** @brief Overwrites the password in memory, then empties it. */
  void forgetPassword();

  CoreClient& m_coreClient;
  ConsoleScope m_scope = ConsoleScope::Read;
  bool m_ownConsole = false; /**< The running console was switched on here. */
  bool m_starting = false;   /**< switchOn() asked, the answer not back yet. */
  bool m_wasOn = false;      /**< facts().on when last followed. */
  QString m_password;
  QString m_lastError;
  ConsoleFolderState m_folderState;
  int m_connectedCount = 0;
  bool m_programMayAct = false;
};

#endif // MM_CONSOLECONTROLLER_H
