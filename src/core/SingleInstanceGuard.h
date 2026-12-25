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

#ifndef MM_SINGLEINSTANCEGUARD_H
#define MM_SINGLEINSTANCEGUARD_H

#include <QObject>
#include <QString>

#include <memory>

class QLocalServer;
class QLocalSocket;
class QLockFile;

/**
 * @class SingleInstanceGuard
 * @brief Detects a second beebeep process already owning the same data folder -- see CoreBootstrap::start() for the desktop-only, GUI-vs-headless split.
 *
 * Ports the legacy codebase's
 * `BeeApplication::otherInstanceExists()`/`preventMultipleInstances()`
 * (`QLocalServer`-based, a normal double-launch of the desktop icon
 * should not get a second process fighting the first over the same
 * SQLite file), but **keyed by the resolved data folder, never the OS
 * account** the old code used -- this codebase's own
 * `--data-folder`/`--identity-seed` flags already exist specifically to
 * run several independent local identities under one OS account (see
 * `CoreServices::startServices()`'s own doc comment), and the
 * multi-instance tests rely on exactly that to launch 3-4 real
 * instances at once. Keying off the OS account the way the old code did
 * would treat every one of those as a duplicate of every other; keying
 * off the data folder instead only ever flags a genuine collision --
 * two processes about to open the identical SQLite file -- which is the
 * one case actually worth blocking.
 *
 * One instance per process, owned by CoreBootstrap for the
 * life of the process (not a singleton -- same "no singletons, ever" rule
 * every other class in this codebase follows).
 */
class SingleInstanceGuard : public QObject
{
  Q_OBJECT

public:
  explicit SingleInstanceGuard( QObject* parent = nullptr );
  ~SingleInstanceGuard() override;

  /**
   * @brief The longest a later launch waits for an owner that does not answer to let the folder go, in milliseconds.
   *
   * **Deliberately shorter than the longest teardown**: an ordinary close
   * ends well within it, and a person who sees no window for longer has
   * already concluded that BeeBEEP did not start.
   */
  static constexpr int c_ownerEndWaitMsecs = 5000;

  /** @brief Changes c_ownerEndWaitMsecs for this guard. */
  void setOwnerEndWaitMsecs( int msecs ) noexcept { m_ownerEndWaitMsecs = msecs; }

  /** @brief What tryAcquire() found. */
  enum class Acquisition
  {
    Acquired,      ///< This process owns the folder: its lock is held and, where it could bind, its socket listens.
    OwnedHere,     ///< A live process on this computer owns it: asked to raise its window, when tryAcquire() was told to.
    OwnedElsewhere ///< The lock names another computer (a folder on a stick or a share): holderHost() says which.
  };

  /**
   * @brief Attempts to become the sole owner of data_folder_path for this process.
   *
   * **The lock decides, the socket only raises**: a QLockFile at
   * `<data folder>/beebeep.instance.lock`, held for the process's life, is
   * the one proof of ownership; the local socket (named by
   * LocalSocketPath::instanceServerName()) only carries a later launch's
   * "raise your window". So a socket that cannot bind -- a name too long, a
   * runtime folder missing, any other error -- loses the raise, never the
   * refusal: **never open on a socket error**.
   *
   * **Deliberately staleLockTime 0**: a lock is never stale by its age. On
   * this computer QLockFile still takes over a lock whose process is gone
   * (or whose pid now names another program), so a crash heals itself. A
   * lock written by **another computer** -- a portable copy on a stick, a
   * folder on a share -- cannot be checked from here: it is never taken by
   * time (a live holder there would lose it after 30 s and two processes
   * would write one database), only when the person says it is not open
   * there (take_over, `--take-over-data-folder`), logged with the host.
   *
   * A folder where no lock file can be made (read-only, a permission
   * refused) falls back to the socket's question alone, with a warning: the
   * database cannot be written there either.
   *
   * **A closing owner is outlived, never taken for a running one**: BeeBEEP
   * opened again right after its close finds the lock still held by a
   * process that will raise no window. An owner that runs answers the
   * request with a byte, and only that means OwnedHere at once; without it
   * the lock is tried again for up to c_ownerEndWaitMsecs and taken as soon
   * as it is free, so this blocks for that long at most. **Not for a launch
   * that does not ask to raise**: it is refused at once.
   *
   * The request to a running owner is one byte, which its
   * anotherInstanceLaunched() follows; **on Windows it first hands the
   * owner the right to take the foreground** (`AllowSetForegroundWindow()`
   * on the pipe server's process id), without which Windows only flashes
   * its taskbar button.
   *
   * `data_folder_path` is canonicalized first, so two spellings of one real
   * folder meet.
   * @param data_folder_path The resolved data folder this process is about to open: its lock file and its socket's name come from it.
   * @param take_over The person's answer that the computer the lock names no longer has the folder open: its lock is removed and taken.
   * @param ask_to_raise Whether an owner on this computer is asked to raise its window; without, OwnedHere still comes back and the
   * owner is left as it is.
   * @param ask_to_reset With ask_to_raise, whether it is also asked to put its windows back first (windowResetRequested()).
   */
  [[nodiscard]] Acquisition tryAcquire( const QString& data_folder_path, bool take_over = false, bool ask_to_raise = true, bool ask_to_reset = false );

  /** @brief The computer whose lock refused the folder (OwnedElsewhere), as the lock file names it. */
  [[nodiscard]] QString holderHost() const { return m_holderHost; }

  /**
   * @brief Answers whether a live process owns data_folder_path: its lock held (here or on another computer), or its socket answering.
   *
   * **Deliberately only asks**: a lock it could take is let go at once,
   * and the socket gets no byte, so the owner raises nothing.
   */
  [[nodiscard]] static bool isOwned( const QString& data_folder_path );

  /**
   * @brief The name QLockFile writes on this computer as a lock's host: COMPUTERNAME on Windows (empty when unset), QSysInfo::machineHostName() elsewhere.
   *
   * **Deliberately QLockFile's own choice, not QSysInfo's on Windows**: Qt
   * writes and checks the lock's host by the COMPUTERNAME variable there
   * (the NetBIOS name, upper case: "KWIN11"), to avoid a name resolution,
   * while QSysInfo::machineHostName() is the DNS name ("kwin11"). Compared
   * with the DNS name, every lock this very computer wrote read as another
   * computer's.
   */
  [[nodiscard]] static QString lockHostName();

  /**
   * @brief Whether a lock's host names this computer, this_computer being lockHostName(): an empty host is this one, as QLockFile reads it.
   *
   * Without case on Windows, where a computer's name has none; exact
   * elsewhere, as QLockFile compares.
   */
  [[nodiscard]] static bool isThisComputer( const QString& lock_host, const QString& this_computer );

signals:
  /**
   * @brief Emitted when a later launch's own tryAcquire() probe asks this, still-owning, guard to raise its window (its one byte; a connection alone is isOwned()'s question).
   *
   * The new-codebase equivalent of the old `BeeApplication::showUp()` --
   * deliberately carries no window-raising logic of its own:
   * SingleInstanceGuard has no QML/UI-layer awareness (see this class's
   * own doc comment), so src/app/Main.cpp -- the composition root -- is
   * what actually finds the QQuickWindow among its
   * QQmlApplicationEngine's rootObjects() and raises it.
   */
  void anotherInstanceLaunched();

  /** @brief Emitted before anotherInstanceLaunched() when the later launch carried `--reset-windows`: a window off the screen, BeeBEEP still running. */
  void windowResetRequested();

private:
  /** @brief Connects to data_folder_path's owner, if any; with ask_to_raise, hands it the foreground (Windows) and writes the raise byte, the reset's before it with ask_to_reset. */
  [[nodiscard]] static bool probe( const QString& data_folder_path, bool ask_to_raise, bool ask_to_reset = false );

  /**
   * @brief Asks the owner on this computer to raise its window, and tries lock again while it does not answer.
   * @return True once lock is held: the owner has ended. False when it answered, or did neither within the wait.
   */
  [[nodiscard]] bool askOrOutliveOwner( const QString& data_folder_path, QLockFile& lock, bool ask_to_reset ) const;

  /** @brief Hands the owner behind socket the foreground (Windows) and writes the raise byte, the reset's before it with ask_to_reset. */
  static void writeRaiseRequest( QLocalSocket& socket, bool ask_to_reset );

  /** @brief Listens on the folder's instance name for a later launch's raise; a bind failure is logged, the lock still holds. */
  void listenForRaise( const QString& data_folder_path );

  std::unique_ptr<QLockFile> mp_lock;  /**< The folder's ownership, held for the process's life. */
  QLocalServer* mp_localServer = nullptr;
  int m_ownerEndWaitMsecs = c_ownerEndWaitMsecs;
  QString m_holderHost;                /**< Set when another computer's lock refused the folder. */

};

#endif // MM_SINGLEINSTANCEGUARD_H
