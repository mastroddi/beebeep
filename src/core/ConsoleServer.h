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

#ifndef MM_CONSOLESERVER_H
#define MM_CONSOLESERVER_H

#include "ConsoleCommandManager.h"
#include "ConsoleGuiInterface.h"
#include "ConsoleEvent.h"
#include "ConsoleCloseReason.h"
#include "ConsoleScope.h"
#include "ConsoleServerConfig.h"
#include "OfficeOffer.h"

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyImportReport.h"
#endif

#include <QHash>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QList>
#include <QLocalServer>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QUuid>

#include <bitset>
#include <functional>
#include <memory>

struct ChatArchive;
class ChatArchiveService;
class ConsoleGuiAnswerRoute;
struct ChatArchiveImportResult;
class ChatMessage;
class ChatPoll;
class Core;
class GuiStallWatchdog;
class CatalogueInstaller;
class MiniAppInstaller;
class QLocalSocket;

/**
 * @class ConsoleServer
 * @brief A local-machine-only JSON control channel for scripting/AI-driven integration with a running BeeBEEP instance.
 *
 * Newline-delimited JSON in both directions: a client writes one JSON
 * object per line (`{"cmd":"...", ...}`), this replies with exactly one
 * JSON object per line (`{"ok":true,"data":{...}}` or
 * `{"ok":false,"error":"..."}`). A connection is persistent -- a client
 * may send any number of commands over one connection, and a malformed
 * line or a failed command never closes it, only that one line's own
 * response reports the failure.
 *
 * Built on QLocalServer (a Unix domain socket / Windows named pipe,
 * abstracted by Qt) rather than a TCP port -- the real use case this
 * exists for is an administrator installing BeeBEEP (possibly headless)
 * on their own machine and driving it from their own custom application
 * on that *same* machine, BeeBEEP acting purely as a communication layer.
 * A `QLocalServer` can never become reachable from another machine, by
 * construction -- no bind address to ever get wrong, unlike a TCP
 * listener. A genuine remote-administration scenario would go through
 * the existing P2P network protocol instead (already designed to reach
 * other machines), not through this channel.
 *
 * Deliberately does not reuse NetworkServer's raw-socket-descriptor
 * handoff (see its own class comment) -- that exists only because
 * ConnectionSocket needs to build its own encrypted/compressed wrapper
 * around the descriptor. This is a plain, unencrypted, local-only
 * channel, so an ordinary QLocalSocket from nextPendingConnection() is
 * exactly right, and it stays on Core's own thread rather than getting
 * NetworkManager's dedicated-thread treatment -- occasional short-lived
 * script connections don't need it.
 *
 * Holds a Core& the same explicit-wiring, no-singleton way ServiceHost
 * does, and is otherwise a thin dispatch layer: every command handler
 * is either a direct read of an existing UserManager/GroupManager
 * accessor or a call to an existing Core method. Dispatch itself --
 * name lookup, required-argument validation, and self-description for
 * the "help" command -- is delegated to a ConsoleCommandManager
 * (m_commandManager, see its own class comment), registered once from
 * registerCommands(), never a hand-rolled `if( cmd == "..." )` chain: the
 * "help" command lists the full command table.
 *
 * **Lives on Core's thread, by design**: the services build it there, so
 * it keeps answering while the window's thread is stalled. Core is not
 * thread-safe -- it is touched from its own thread alone, so nothing in
 * it needs locking -- and every Core-touching handler goes through
 * runOnCoreThread() (a service's through runOnThreadOf()), which calls
 * its argument directly when already on that thread and through
 * Qt::BlockingQueuedConnection when not. **Deliberately kept, though
 * always direct now**: it costs a thread comparison, and it is the one
 * place that stays right should a caller ever run elsewhere. The sockets
 * (m_clients, every accepted QLocalSocket) are parented to `this` by
 * QLocalServer::nextPendingConnection(), so they live on its thread too.
 * The window is asked only by askGui(), never waited on; `status` reads its
 * settings from ConsoleGuiInterface::viewSettings(), made for any thread.
 *
 * Also pushes six of Core's own signals (userConnected/userDisconnected/
 * userUpdated/groupUpdated/chatMessageAdded/notificationRaised) out to
 * every subscribed client as unsolicited `{"event":"...","data":{...}}`
 * lines -- see wireToCore()/broadcastEvent()'s own doc comments. **Every
 * connection starts subscribed by default** (onNewConnection() itself),
 * not opt-in -- "set param=notifications value=off" (or the older,
 * still-supported "unsubscribe" command) opts back out. Core's signals
 * are wired with ordinary QObject::connect(), so their slots run on
 * Core's thread, this class's: a slot that reads Core in place to build
 * its payload is right by placement.
 *
 * **Every newly accepted connection is also sent one banner line before
 * anything else** -- `{"banner":"BeeBEEP version <x.y.z-N> - console
 * mode","version":"<x.y.z-N>"}`, `version` read from
 * QCoreApplication::applicationVersion() (already BEEBEEP_VERSION_STRING,
 * see main()) -- a third top-level JSON shape
 * alongside a reply's `ok` key and an event's `event` key, never
 * ambiguous with either. Sent unconditionally, even before authentication:
 * it carries nothing sensitive beyond the connection's own scope.
 *
 * **Every connection holds a scope** (ConsoleScope), and every command
 * declares one where it is registered: a command runs when its scope is
 * not above the connection's. The start decides the first scope
 * (ConsoleServerConfig): `user` with no password file (never `admin`
 * without one), `none` with one until `auth` presents a role's
 * password, `debug` under `--console-debug`; `--console-max-scope` caps
 * all of them. **Enforced in one place**, guard(), the command
 * registry's hook, before any handler runs -- no handler checks a
 * scope, nor a value's form (the registry holds each to its shape after
 * the guard), nor a file path (resolvePaths(), after the values): below
 * `admin` a path must lie inside the `--console-file-root`, and without
 * one it needs `admin`. The JSON payload itself is never encrypted,
 * since there is no real network wire here for anything to intercept in
 * transit. **broadcastEvent() checks the scope too**, not just the
 * command path: every connection is auto-subscribed before it ever gets
 * a chance to authenticate, so a `none` connection must hear nothing.
 */
class ConsoleServer : public QLocalServer
{
  Q_OBJECT

public:
  /**
   * @brief Constructs the server; listen() must still be called to actually bind and accept connections.
   * @param core The Core instance every command dispatches into. Must outlive this ConsoleServer.
   * @param config The role passwords, the cap and the debug start; default-constructed is the
   * safe start, every connection at `user` (see ConsoleServerConfig).
   * @param parent Optional QObject parent.
   */
  explicit ConsoleServer( Core& core, const ConsoleServerConfig& config = ConsoleServerConfig(), QObject* parent = Q_NULLPTR );

  /** @brief Closes the way back from the window first: an answer still on its way there is dropped. */
  ~ConsoleServer() override;

  /**
   * @brief Binds to a local named socket -- never a network address -- that only this OS user may open.
   *
   * QLocalServer::listen() with `UserAccessOption`: on Linux the socket's
   * mode is the owner's alone, whatever the umask; on Windows the pipe is
   * this user's (the default DACL let Everyone open it for reading); macOS
   * ignores it, the folder is the protection there. **Replaces whatever
   * socket is at name, live or not** (measured with Qt 6.12 on Linux: with
   * an access option QLocalServer binds in a temporary folder and renames
   * the socket into place), so the caller must own the name first:
   * ConsoleSocketPlace's lock is the guard against a second instance, and
   * hands over the path to listen on.
   * @param name The local socket name to bind; the caller decides this, no hidden prefixing.
   * @return True if the bind succeeded.
   */
  [[nodiscard]] bool listen( const QString& name );

  /** @brief The start this server was built with: the role passwords, the cap, the debug start, the file root. */
  [[nodiscard]] inline const ConsoleServerConfig& config() const noexcept { return m_config; }

  /** @brief How many programs hold a connection now, authenticated or not. */
  [[nodiscard]] inline int connectedCount() const noexcept { return static_cast<int>( m_clients.size() ); }

  /**
   * @brief The highest scope a connection holds now; ConsoleScope::None when none holds one.
   *
   * **A connection still at `none`** -- a role file's connection that has
   * not presented a password yet -- **counts in connectedCount() only**: it
   * can do nothing, so it raises nothing here. With no role file a
   * connection holds `user` from the start, and counts at once. What the
   * GUI's mark in the main window says a program may do comes from here.
   */
  [[nodiscard]] ConsoleScope highestConnectedScope() const noexcept;

  /**
   * @enum FarewellWait
   * @brief How long closeAll() lets a farewell take: each of the three ways the console ends picks one.
   */
  enum class FarewellWait
  {
    Linger,     /**< The event loop goes on (the GUI's switch): each connection closes once its farewell is read, or is cut after the budget by a timer. Nothing blocks. */
    WaitAtMost, /**< A quit the person asked for (the menu, the tray, Ctrl+C, the console's quit, a plain taskkill): no event loop follows, so closeAll() waits -- one budget shared by every connection, never one each. */
    NoWait      /**< The system ends the session (shutdown, restart, log off, an installer's Restart Manager): written, flushed, cut. Nothing of ours may hold Windows up. */
  };
  Q_ENUM( FarewellWait )

  /**
   * @brief Says goodbye to every connection, with reason, then closes it: a `consoleClosing` event, then the end-of-file.
   *
   * The farewell goes to every connection that holds a scope, whatever
   * its subscription or filter -- the one event a connection that never
   * subscribed can hear. **A connection still at `none` gets none**:
   * nothing before `auth`, with no exception; it reads the end-of-file
   * only. Every connection leaves connectedCount() at once, whatever wait.
   *
   * **The close is certain, the farewell is bounded**: the line is
   * written and flush()ed, then the connection is closed gracefully
   * (disconnectFromServer()) so a farewell not read yet still reaches the
   * program -- on Windows a pipe has no buffer, a write is pending until
   * the program reads it, and an abort() cancels it. How long that may
   * take is `wait`, against Core::consoleConfig()'s
   * `farewellBudgetMsecs`; a program that never reads costs at most the
   * budget. **Elsewhere the system's buffer takes the line at once** and
   * the close is immediate: no path gets slower there.
   * The server keeps listening: the caller destroys it, or a new program
   * may connect. A farewell still pending when the server is destroyed is
   * cut with it -- see hasPendingFarewells().
   * @param reason Why: its word is the farewell's `code`, its text the `reason`.
   * @param wait Which of the three ends this is; see FarewellWait.
   */
  void closeAll( ConsoleCloseReason reason, FarewellWait wait );

  /** @brief True while a connection closed by closeAll( Linger ) is still delivering its farewell; farewellsFinished() follows. */
  [[nodiscard]] inline bool hasPendingFarewells() const noexcept { return !m_farewellSockets.isEmpty(); }

  /**
   * @brief True while a command's handler is on the stack: this server must not be destroyed now.
   *
   * **A handler can wait in a nested event loop** (get_chat_history,
   * list_file_transfers, get_file_transfer wait up to
   * c_databaseQueryTimeoutMs for the database thread), and the GUI is
   * live meanwhile: a switch turned off then lands inside a command.
   * CoreServices::stopConsoleServer() asks here and, when true, retires
   * the server until commandsFinished().
   */
  [[nodiscard]] inline bool isRunningCommand() const noexcept { return m_commandsRunning > 0; }

  /**
   * @brief What turns set_avatar's/set_group_avatar's `filePath` into avatar PNG bytes.
   *
   * **Deliberately a hook**: core never decodes images (see PngImage), so
   * without one the file must already be an acceptable avatar PNG and its
   * bytes are used as they are -- what a headless node does. The GUI
   * executable installs its own preparer, so any image format, EXIF
   * orientation and oversized pictures keep working through the console
   * there. The preparer returns empty bytes for a file it cannot use.
   */
  inline void setAvatarPreparer( std::function<QByteArray( const QString& file_path )> preparer ) { m_avatarPreparer = std::move( preparer ); }

  /**
   * @brief The window the `gui_*` commands and `set`'s four view settings act on; null (the default) for a start with none, and they answer `noWindow`.
   *
   * **Deliberately an interface the GUI executable installs**, as the
   * avatar preparer: core never links QtGui (ConsoleGuiInterface).
   *
   * **Deliberately asked, never called**: each `gui_*` command is posted to
   * context's thread and its answer posted back, so a window that does not
   * answer -- busy, or stalled -- costs the console nothing but that
   * connection's wait, at most `consoleGuiTimeoutMsecs`, then
   * `interfaceNotAnswering`. A connection's commands answer in order: one
   * waiting holds that connection's later commands, never the others'.
   * @param gui Not owned; must outlive this server or be set back to null first.
   * @param context The object gui is, or lives with: its thread runs the calls, its end drops them.
   */
  inline void setGui( ConsoleGuiInterface* gui, QObject* context ) noexcept { mp_gui = gui; mp_guiContext = context; }

#if defined( BEEBEEP_USE_MINI_APPS )
  /** @brief Where `install_plugin_bundle` puts a game (the process's MiniAppInstaller, on Core's thread); not owned. Without one the command answers that this executable installs none. */
  void setBundleInstaller( MiniAppInstaller* installer, CatalogueInstaller* catalogue_installer = nullptr );
#endif

  /**
   * @brief The archived chats the `list_archives`/`get_archive`/`delete_archive` commands read, and whose imports become `chatArchivesImported` events.
   *
   * **Deliberately set from outside**, as the GUI: this class only knows
   * Core, and the archives are ServiceHost's (CoreServices sets it on every
   * start of the console). Until set, the three commands answer with an error.
   * @param service Not owned; must outlive this server or be set back to null first.
   */
  void setChatArchiveService( ChatArchiveService* service );

  /**
   * @brief The watchdog whose ended stalls become `guiStall` events.
   *
   * **Deliberately set from outside**, like setChatArchiveService(): the
   * watchdog is CoreServices', which sets it on every start of the
   * console and whenever the watchdog starts after it.
   * @param watchdog Not owned; living on any thread (its stallEnded() arrives queued). Null stops the events.
   */
  void setGuiStallWatchdog( GuiStallWatchdog* watchdog );

  /**
   * @brief The desktop session became inactive or active again: the `sessionActivityChanged` event.
   *
   * **Deliberately told from outside**, like setGuiStallWatchdog(): the
   * session's state is the interface's (its windows stop drawing while it
   * is away), and this class only knows Core.
   * @param active False while the session is locked or away from the screen.
   * @param reason The fact that decided, one English word (e.g. "screenSaver").
   */
  void reportSessionActivity( bool active, const QString& reason );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief What the "import_legacy_installation" command runs: ServiceHost::importLegacyInstallation(), set by CoreBootstrap.
   *
   * A callback, not a ServiceHost reference: this class only knows Core,
   * and the import is ServiceHost's (it writes beelegacy.db and beehosts.ini).
   * Until set, the command answers with an error.
   */
  inline void setLegacyInstallationImporter( std::function<LegacyImportReport( const QString& folder )> importer ) { m_legacyInstallationImporter = std::move( importer ); }
#endif

signals:
  /**
   * @brief Emitted once a client sends the "quit" command, asking the whole process to shut down cleanly.
   *
   * ConsoleServer itself gains no dependency on QCoreApplication/CoreServices
   * for this -- CoreBootstrap is the only place that connects it to
   * QCoreApplication::quit(), mirroring ShutdownSignalHandler::quitRequested()'s
   * own separation of concerns exactly (see that class's own doc comment).
   * Deferred past the command's own reply -- see handleQuit()'s own doc
   * comment for why.
   */
  void quitRequested();

  /** @brief connectedCount() changed: a program connected or went away. Not emitted while this server is destroyed. */
  void connectedCountChanged( int count );

  /** @brief highestConnectedScope() changed: a connection came, went, or presented a password. Not emitted while this server is destroyed. */
  void highestConnectedScopeChanged( ConsoleScope scope );

  /** @brief The last running command returned: isRunningCommand() is false again. */
  void commandsFinished();

  /** @brief The last farewell closeAll( Linger ) left pending was read or cut: hasPendingFarewells() is false again. */
  void farewellsFinished();

private slots:
  void onNewConnection();
  void onDisconnected( QLocalSocket* socket );
  /** @brief A connection closeAll() closed is gone: read its farewell, or was cut. */
  void onFarewellDone( QLocalSocket* socket );
  /** @brief The budget of closeAll( Linger ) is spent: every farewell still pending is cut. */
  void onFarewellBudgetSpent();

private:
  /**
   * @brief Emits connectedCountChanged() and highestConnectedScopeChanged() for whichever of the two moved since the last call.
   *
   * Called once at the end of every change to m_clients or m_clientScopes,
   * so a slot always reads both values up to date.
   */
  void reportConnectionChanges();
  /** @brief socket is no longer a client: out of every per-client table, so it counts, hears and may do nothing. The socket itself lives on. */
  void forgetClient( QLocalSocket* socket );
  /** @brief Deletes a socket that is no client any more: later, or once the last running command returned (see m_parkedSockets). */
  void releaseSocket( QLocalSocket* socket );

  void onReadyRead( QLocalSocket* socket );
  /**
   * @brief Answers one line of socket's: false when nothing more is read from it now (gone, waiting on the window, its password held).
   * @param may_hold Whether an `auth` that comes during the pause after a wrong password is held (ConsoleAuthPause); false for one released.
   */
  bool answerLine( QLocalSocket* socket, const QByteArray& line, bool may_hold );
  /** @brief Whether socket's password waits for the pause's end: nothing more is read from it meanwhile. */
  [[nodiscard]] bool holdsPassword( const QLocalSocket* socket ) const;
  /** @brief The pause is over: the first held password is answered, its connection read again, and so on while no new pause starts. */
  void releaseHeldPasswords();

  /**
   * @brief Runs func() on Core's own thread, blocking the caller until it completes.
   *
   * A direct, synchronous call when already on Core's thread (always: the
   * services build this class there); otherwise QMetaObject::invokeMethod(
   * &m_core, func, Qt::BlockingQueuedConnection) -- see this class's own
   * comment on why every Core-touching handler goes through this.
   * @param func A callable touching m_core; must not itself block on this ConsoleServer's own thread, or the two would deadlock.
   */
  void runOnCoreThread( const std::function<void()>& func ) const;

  /**
   * @brief Connects six of Core's own signals to broadcastEvent(), once, from the constructor.
   *
   * userConnected()/userDisconnected() and userUpdated()/groupUpdated() are
   * forwarded as id-only "go check now" pointers (a subscribed client
   * re-fetches via the existing get_user/get_group commands);
   * chatMessageAdded()/notificationRaised() carry real payload, reusing
   * chatMessageToJson() for the former. The slots run on Core's thread,
   * this class's, so they read Core in place.
   */
  void wireToCore();

  /**
   * @brief Registers every command (name, description, arguments, handler) into m_commandManager, once, from the constructor.
   *
   * Each handleXxx() private method is simply the lambda target for its
   * own registerCommand() call. See m_commandManager's own class comment
   * (ConsoleCommandManager.h) for what registration buys: required-argument
   * validation and "help" need no separate hand-maintained logic per
   * command.
   */
  void registerCommands();

  /**
   * @brief Writes one `{"banner":"...","version":"...","scope":"..."}` line to socket, once, right after accepting it; `"debug":true` too under `--console-debug`.
   *
   * See this class's own doc comment on why this is unconditional (no
   * authentication required) and why it never collides with a reply or an
   * event line.
   */
  void sendBanner( QLocalSocket* socket ) const;

  /**
   * @brief Writes one `{"event":event_name,"data":data}` line to every currently subscribed client.
   *
   * Deliberately does not call QLocalSocket::flush() -- Qt already drains
   * a socket's write buffer once control returns to the event loop (see
   * QLocalSocket::flush()'s own doc comment), and skipping the forced
   * flush keeps bytesToWrite() a meaningful signal of how far behind a
   * slow client actually is, checked below.
   *
   * **A subscribed client already over c_maxBufferedWriteBytes is
   * disconnected instead of being handed yet more data it hasn't read
   * yet** -- the write-side counterpart to onReadyRead()'s own
   * c_maxBufferedLineBytes guard on the read side, same "never let one
   * misbehaving client hurt this process" reasoning.
   * **A client below the event's scope hears nothing of it**, judged by
   * the scope it holds now (a second `auth` may have lowered it): every
   * event is `read` (a connection that may call get_chat_history may hear
   * chatMessageAdded), which also withholds the whole feed from a `none`
   * connection; the few only a `debug` command produces are `debug`
   * (ConsoleEventWords::eventScope(), the one table). **Then its filter**:
   * a client that subscribed to a list of events hears only those.
   * @param event The event; its wire name and scope come from ConsoleEventWords.
   * @param data The event's payload; may be empty.
   */
  void broadcastEvent( ConsoleEvent event, const QJsonObject& data );

  /**
   * @brief message as the console shows it everywhere (the chatMessageAdded event, get_chat_history): its fields, `senderName` and `chatKind` included.
   *
   * Reads Core's users and groups: call it on Core's thread -- inside
   * runOnCoreThread(), or from a Core signal's slot, which runs there
   * since this class lives on Core's thread.
   */
  [[nodiscard]] QJsonObject chatMessageToJson( const ChatMessage& message ) const;

  /** @brief A poll as the console shows it inside a message, counted as the interface counts it (Core::countedPoll()): its answers, the switch, closed, the counts, every vote by local id and name, this instance's own answers, and who may vote and has not. */
  [[nodiscard]] QJsonObject pollToJson( const ChatMessage& message ) const;

  /**
   * @brief Holds a fileTransferProgress event back for c_fileTransferProgressIntervalMsecs, keeping only the latest one per transfer.
   *
   * **Deliberately coalesced**: Core reports progress at every chunk
   * sent and every ack, two events per 64 KiB on a sender, and hundreds
   * of them can be emitted inside one event-loop pass -- past
   * c_maxBufferedWriteBytes before the socket can write any, so
   * broadcastEvent() dropped even a client that reads at once. A
   * progress event is superseded by the next one for the same transfer,
   * so only the latest is worth sending.
   * @param data The event's payload, as broadcastEvent() would send it.
   */
  void queueFileTransferProgress( const QJsonObject& data );

  /**
   * @brief Broadcasts every fileTransferProgress event queueFileTransferProgress() holds, and forgets them.
   *
   * Called by the timer, and by broadcastEvent() before any other event:
   * no event ever overtakes an older progress, so a transfer's last
   * progress still arrives before its Completed.
   */
  void flushFileTransferProgress();

  /**
   * @brief The authentication gate, then the "cmd" field, then m_commandManager.dispatch() (whose guard, guard(), compares the scopes).
   *
   * **The gate comes first, before anything is looked at**: a socket still
   * at `none` gets `{"ok":false,"error":"not authenticated"}` for anything
   * other than "auth" -- a missing "cmd", an unknown command, help,
   * quit included -- so an unauthenticated caller learns nothing, not even
   * which command names exist. onReadyRead() answers a malformed line from
   * such a socket the same way.
   */
  [[nodiscard]] QJsonObject handleCommand( const QJsonObject& request, QLocalSocket* socket );

  /**
   * @brief The command registry's guard: refuses a command or an argument socket's scope does not allow; nothing else does.
   *
   * In order: the command's own scope; every field the command does not
   * register removed from request, at every scope, so a handler sees only
   * what was judged; every argument present that outranks the connection
   * (CommandArgument::scopeNeededBy(), default-deny on a value the
   * registration does not list). A refusal is
   * `{"ok":false,"error":"not allowed at scope <s>","code":"scopeTooLow"}`,
   * naming the argument (and its value) when one was the reason.
   */
  [[nodiscard]] QJsonObject guard( const QString& name, QJsonObject& request, QLocalSocket* socket ) const;

  /**
   * @brief The command registry's resolver: below `admin`, every path argument (CommandArgument::isLocalPath) inside the file root, **rewritten in request to the canonical path checked** (ConsoleFileRoot::resolve()), a relative one the root's.
   *
   * Run after the values are admitted, so a path is known to be a string
   * (a number is `invalidType`, never a misleading refusal of an empty
   * path). A refusal is `"code":"pathNotAllowed"`, **one text for a path
   * outside the root, a file that does not exist and one that is not a
   * regular file**.
   */
  [[nodiscard]] QJsonObject resolvePaths( const QString& name, QJsonObject& request, QLocalSocket* socket ) const;

  /** @brief The scope a new connection holds before any "auth": debug, none (a password file), else user -- capped by config's maxScope. */
  [[nodiscard]] ConsoleScope initialScope() const noexcept;

  /** @brief socket's current scope; none for a socket not (or no longer) known. */
  [[nodiscard]] ConsoleScope scopeOf( QLocalSocket* socket ) const;
  [[nodiscard]] QJsonObject handleStatus() const;

  /**
   * @brief Applies every field present in request onto the local user's own current UserProfile, then calls Core::updateLocalProfile() with the merged result.
   *
   * Every field is optional -- `displayName`/`firstName`/`lastName`/
   * `birthDate` (ISO date string)/`email`/`phoneNumber`/`location`/`info`/
   * `color`; a field simply absent from request is left exactly as it was.
   * `Core::updateLocalProfile()` itself takes a whole UserProfile -- this
   * partial-update convenience is a ConsoleServer-layer concern, the same
   * "JSON-to-domain-object translation is this class's job, not Core's"
   * split every other handler already follows.
   *
   * **A refused value refuses the whole command**, nothing applied: a
   * changed display name TextRules::validateName() refuses (its text, code
   * `invalidValue`; the saved one is never judged again), or
   * a `birthDate` that is neither `""` (which clears it) nor a date
   * BirthDateRules accepts -- unreadable, in the future by Core's trusted
   * clock, before 1900 -- with code `invalidValue`. Before, an unreadable
   * date silently cleared the saved one.
   */
  [[nodiscard]] QJsonObject handleSetProfile( const QJsonObject& request );

  /** @brief Same merge-then-call shape as handleSetProfile(), for UserPreferences' three optional bools: `participatesInDefaultChat`/`acceptsFileTransfers`/`acceptsVoiceMessages`. */
  [[nodiscard]] QJsonObject handleSetPreferences( const QJsonObject& request );

  /** @brief The local circles and their lock (Core::circles(), Core::isCirclesLocked()). */
  [[nodiscard]] QJsonObject handleGetCircles();
  /** The word get_office says for an offer: "off", "on", "circles", or "" for none. */
  [[nodiscard]] static QString officeOfferWord( OfficeOffer::Offer offer );
  /** @brief `get_office`: Settings > Office's switches as they read, the evidence heard and the Users list's offer. */
  [[nodiscard]] QJsonObject handleGetOffice();
  /** @brief `set_office`: the master switch and the circles' pause; refused while the rc locks Office, in every build. */
  [[nodiscard]] QJsonObject handleSetOffice( const QJsonObject& request );

  /**
   * @brief Replaces the local circles with `circles`, an array of names, through Core::setCircles().
   *
   * **All or nothing**: a locked list, or one name the rules refuse,
   * answers the refusal (code `circlesLocked`, or the name's own with the
   * name and the character) and leaves the list as it was.
   */
  [[nodiscard]] QJsonObject handleSetCircles( const QJsonObject& request );

  /**
   * @brief Turns request's `filePath` into avatar PNG bytes (see setAvatarPreparer()) and sets them as the local user's own avatar, via Core::updateLocalAvatar().
   *
   * No separate pre-validation here -- one combined failure message on
   * Core::updateLocalAvatar() returning false, the same precedent
   * handleSendMessage() already set for not distinguishing every possible
   * cause. Reading an arbitrary local path is not a new privilege this
   * command introduces: ConsoleServer already reads one today
   * (`--console-password-file`), under the same "same privilege as the
   * process itself, local-machine-only by construction" threat model.
   */
  [[nodiscard]] QJsonObject handleSetAvatar( const QJsonObject& request );
  /** @brief set_beep_file: Core::setOwnBeepFile() with filePath, its refusal's reason in the error. */
  [[nodiscard]] QJsonObject handleSetBeepFile( const QJsonObject& request );

  /**
   * @brief Same merge-then-call shape as handleSetPreferences(), for the pre-shared network password: optional `useNetworkPassword` (bool)/`password` (string), via Core::updateNetworkPassword().
   *
   * Unlike every other `set_*` command here, an actual change live-restarts
   * the network+Bluetooth threads (Core::updateNetworkPassword()'s own doc
   * comment) -- every currently-connected peer, this console connection's
   * own transport included if it were ever routed over the network
   * (it isn't; `ConsoleServer` is a local Unix-domain/named-pipe socket,
   * untouched by this), briefly drops and reconnects.
   */
  [[nodiscard]] QJsonObject handleSetNetworkPassword( const QJsonObject& request );

  [[nodiscard]] QJsonObject handleListUsers( const QJsonObject& request ) const;
  [[nodiscard]] QJsonObject handleGetUser( const QJsonObject& request ) const;
  [[nodiscard]] QJsonObject handleListGroups() const;
  [[nodiscard]] QJsonObject handleGetGroup( const QJsonObject& request ) const;

  /**
   * @brief Requests a page of persisted chat history and waits for it, bridging Core's async database-thread reply into one synchronous response line.
   *
   * Unlike every other handler, the underlying work (Core::requestChatHistory())
   * can never be instant -- it always means a genuine database-thread
   * round trip. runOnCoreThread() only covers the (quick) request-minting
   * half; this then runs a local QEventLoop on this thread, Core's, until
   * the answer comes: Core's other events run inside it meanwhile, and the
   * window, on a thread of its own, never waits for it. A 5s timeout
   * guards the "nobody ever replies" case (e.g. the database thread isn't
   * running).
   */
  [[nodiscard]] QJsonObject handleGetChatHistory( const QJsonObject& request ) const;

  [[nodiscard]] QJsonObject handleSendMessage( const QJsonObject& request );

  /** @brief send_message_to_users: Core::sendChatMessageToUsers() -- one result per person, in order, each its messageUuid or its error. */
  [[nodiscard]] QJsonObject handleSendMessageToUsers( const QJsonObject& request );

  /**
   * @brief Offers a local file as a chat attachment via Core::sendFile(), returning immediately with the new message id -- not the completed transfer.
   *
   * Unlike handleSendMessage(), a "success" response here only means the
   * offer was accepted for off-thread hashing/caching -- the announcing
   * ChatMessage itself, and any
   * fileTransferWarning()/fileTransferError() outcome, arrive later via
   * this server's own already-existing auto-subscribed event stream, the
   * same way any other Core signal already does.
   */
  [[nodiscard]] QJsonObject handleSendFile( const QJsonObject& request );

  /** @brief Forwards a message's file or voice note as the interface does, without a picture's reduction: Core::findAttachmentForwardSource(), then sendFile(), or Core::forwardVaultAttachment(). */
  [[nodiscard]] QJsonObject handleForwardAttachment( const QJsonObject& request );

  /**
   * @brief Offers a local audio file as a voice note via Core::sendVoiceMessage() -- handleSendFile()'s shape, plus the duration and optional waveform a voice bubble shows.
   *
   * What a real recording (VoiceRecorder) hands the UI, without a
   * microphone: lets a scripted or manual multi-instance check drive voice
   * notes the way send_file drives attachments.
   */
  [[nodiscard]] QJsonObject handleSendVoiceMessage( const QJsonObject& request );

  /** @brief Every preset message, in the user's order (PresetMessageList). */
  [[nodiscard]] QJsonObject handleListPresetMessages() const;

  /** @brief Adds a preset message through PresetMessageList::add(); answers its id, or the refusal's word as `code`. */
  [[nodiscard]] QJsonObject handleAddPresetMessage( const QJsonObject& request );

  /** @brief Changes a preset message through PresetMessageList::update(); an omitted name or text keeps its value. */
  [[nodiscard]] QJsonObject handleUpdatePresetMessage( const QJsonObject& request );

  /** @brief Removes a preset message through PresetMessageList::remove(). */
  [[nodiscard]] QJsonObject handleRemovePresetMessage( const QJsonObject& request );

  /** @brief Moves a preset message through PresetMessageList::move(). */
  [[nodiscard]] QJsonObject handleMovePresetMessage( const QJsonObject& request );

  /** @brief Sorts the preset messages by name once (PresetMessageList::sortByName()); answers whether the order changed. */
  [[nodiscard]] QJsonObject handleSortPresetMessages();

  /**
   * @brief Sends a preset message through Core::sendPresetMessage() -- the picker's own path, so a scenario drives the real thing.
   *
   * An unknown id answers `presetMessageUnknown`; a refusal of the room
   * answers as send_message does.
   */
  [[nodiscard]] QJsonObject handleSendPresetMessage( const QJsonObject& request );

  /** @brief Accepts a pending incoming file offer via Core::acceptFileTransfer(). */
  [[nodiscard]] QJsonObject handleAcceptFileTransfer( const QJsonObject& request );

  /** @brief Declines a pending incoming file offer via Core::rejectFileTransfer(). */
  [[nodiscard]] QJsonObject handleRejectFileTransfer( const QJsonObject& request );

  /** @brief Pauses an active file transfer via Core::pauseFileTransfer(). */
  [[nodiscard]] QJsonObject handlePauseFileTransfer( const QJsonObject& request );

  /** @brief Resumes a paused file transfer via Core::resumeFileTransfer(). */
  [[nodiscard]] QJsonObject handleResumeFileTransfer( const QJsonObject& request );

  /** @brief Asks the sender again for a failed download via Core::retryFileTransfer(). */
  [[nodiscard]] QJsonObject handleRetryFileTransfer( const QJsonObject& request );

  /** @brief Abandons a file transfer via Core::cancelFileTransfer(). */
  [[nodiscard]] QJsonObject handleCancelFileTransfer( const QJsonObject& request );

  /**
   * @brief Shared request/wait body for handleListFileTransfers()/handleGetFileTransfer() -- same bridging shape as handleGetChatHistory(), see that method's own doc comment.
   * @param message_id_filter Passed straight through to Core::requestFileTransfers() -- null lists every active row, non-null narrows to one message id.
   */
  [[nodiscard]] QJsonObject waitForFileTransfers( const QUuid& message_id_filter ) const;

  /** @brief Lists every currently active file transfer via Core::requestFileTransfers() (null filter). */
  [[nodiscard]] QJsonObject handleListFileTransfers() const;

  /** @brief Returns every file_transfers row for one message id via Core::requestFileTransfers(); error if messageUuid doesn't parse. */
  [[nodiscard]] QJsonObject handleGetFileTransfer( const QJsonObject& request ) const;

  [[nodiscard]] QJsonObject handleCreateGroup( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleAddUserToGroup( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleInviteToGroup( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleListGroupInvitations( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleWithdrawGroupInvitation( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleAnswerGroupInvitation( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleListGroupAcceptances( const QJsonObject& request );

  // Plugins
  [[nodiscard]] QJsonObject handleListPlugins();
  [[nodiscard]] QJsonObject handleInviteToPluginSession( const QJsonObject& request );
  [[nodiscard]] QJsonObject handlePlayPluginAlone( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleAnswerPluginInvite( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleReplacePluginParticipant( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleSendPluginData( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleListPluginSessions();
  [[nodiscard]] QJsonObject handleEndPluginSession( const QJsonObject& request );
  /** @brief `set_plugin_session_option`: PluginHost::setSessionOption(), then the option as it stands. */
  [[nodiscard]] QJsonObject handleSetPluginSessionOption( const QJsonObject& request );
#if defined( BEEBEEP_USE_MINI_APPS )
  [[nodiscard]] QJsonObject handleMiniAppSessionUrl( const QJsonObject& request );
  /** @brief `uninstall_plugin_bundle`: MiniAppInstaller::uninstall() of a pluginId, or uninstallFolder() of a path the loader refused. */
  [[nodiscard]] QJsonObject handleUninstallPluginBundle( const QJsonObject& request );
  /** @brief `install_plugin_bundle`: MiniAppInstaller::install() on the file's bytes. */
  [[nodiscard]] QJsonObject handleInstallPluginBundle( const QJsonObject& request );
  /** @brief `list_mini_apps`: every registered Mini App, turned off or not -- list_plugins' rows stay the ones turned on. */
  [[nodiscard]] QJsonObject handleListMiniApps();
  /** @brief `get_catalogue`: the last good catalogue, each entry with the version installed here. */
  [[nodiscard]] QJsonObject handleGetCatalogue();
  /** @brief `refresh_catalogue`: reads it now; the `catalogueRead` event says how it ended. */
  [[nodiscard]] QJsonObject handleRefreshCatalogue();
  /** @brief `install_from_catalogue`: downloads and installs an entry; the `catalogueInstalled` event says how it ended. */
  [[nodiscard]] QJsonObject handleInstallFromCatalogue( const QJsonObject& request );
  /** @brief `set_mini_app_enabled`: PluginHost::setPluginTurnedOff() of a Mini App, the sessions it ended counted. */
  [[nodiscard]] QJsonObject handleSetMiniAppEnabled( const QJsonObject& request );
  /** @brief `set_games_enabled`: PluginHost::setGamesTurnedOff(), refused where the person does not decide. */
  [[nodiscard]] QJsonObject handleSetGamesEnabled( const QJsonObject& request );
#endif
  [[nodiscard]] QJsonObject handleSuspendPluginSession( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleResumePluginSession( const QJsonObject& request );
  /** @brief `start_plugin_session`: PluginHost::startWithAccepted(). */
  [[nodiscard]] QJsonObject handleStartPluginSession( const QJsonObject& request );
  /** @brief `get_plugin_session_state`: every readable property a session's state object declares beyond QObject's, as JSON -- a plugin's own figures for the scenarios, with no command of its own. */
  [[nodiscard]] QJsonObject handleGetPluginSessionState( const QJsonObject& request );
  /** @brief `live_channel_probe`: EchoTestLiveProbe::start() on the session's probe. */
  [[nodiscard]] QJsonObject handleLiveChannelProbe( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleSetGroupIdentity( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleSetGroupAvatar( const QJsonObject& request );

  /** @brief file_path as avatar PNG bytes: the installed preparer's result, or the file's own bytes when none is installed; empty if unreadable. */
  [[nodiscard]] QByteArray avatarPngFromFile( const QString& file_path ) const;
  [[nodiscard]] QJsonObject handleLeaveGroup( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleRemoveUserFromGroup( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleSetGroupAdmin( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleClaimGroupAdmin( const QJsonObject& request );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  [[nodiscard]] QJsonObject handleImportLegacyInstallation( const QJsonObject& request );
#endif
  /** @return Why the archive commands cannot answer now (no service in this run, the database not open yet); empty when they can. */
  [[nodiscard]] QString archivesUnavailable() const;
  [[nodiscard]] QJsonObject handleListArchives() const;
  /**
   * @brief One archive's metadata and a page of its entries as plain text, oldest first.
   *
   * The content is loaded on the database thread and waited for here, as
   * handleGetChatHistory() waits for its page.
   */
  [[nodiscard]] QJsonObject handleGetArchive( const QJsonObject& request ) const;
  /** @brief Deletes one archive, waiting for the database's answer; the list read after it no longer has it. */
  [[nodiscard]] QJsonObject handleDeleteArchive( const QJsonObject& request ) const;
  /** @brief An archive as the console shows it: the service's metadata and the linked chat's id resolved now. */
  [[nodiscard]] QJsonObject archiveToJson( const ChatArchive& archive ) const;
  void onChatArchivesImported( const ChatArchiveImportResult& result );
  /** @brief A stall of the main thread ended: the `guiStall` event, with its duration and the wall clock at its end. */
  void onGuiStallEnded( qint64 duration_msecs );

  /**
   * @brief Marks or unmarks userId as a favorite -- fire-and-forget, no reply data beyond success/failure.
   *
   * A thin wrapper around Core::setUserFavorite(); a favorite only orders
   * the user list. Error if userId is unknown, the local user, or already in
   * the requested state.
   */
  [[nodiscard]] QJsonObject handleSetFavorite( const QJsonObject& request );

  /**
   * @brief Mutes or unmutes one chat's OS notifications -- a thin wrapper around Core::setChatMuted().
   *
   * Error if chatId names no chat: not the Default chat, a group, or a
   * known peer's private chat. Replies the chat's state afterwards.
   * @param request Carries chatId and muted.
   * @return {chatId, muted}, or an error.
   */
  [[nodiscard]] QJsonObject handleSetChatMuted( const QJsonObject& request );
  /**
   * @brief `set_chat_archived`: archives or unarchives one chat by hand (Core::setChatArchived()); the Default chat is refused.
   * @return {chatId, archived, archivedByHand}, or an error.
   */
  [[nodiscard]] QJsonObject handleSetChatArchived( const QJsonObject& request );

  /**
   * @brief Sets userId's relationship by hand -- a thin wrapper around Core::setUserRelationship(), no reply data.
   *
   * Error for a relationship other than Discovered/Contact (case-insensitive),
   * or when Core reports no change (unknown or local user, or already that
   * relationship by hand).
   */
  [[nodiscard]] QJsonObject handleSetRelationship( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleRemoveFromList( const QJsonObject& request );

  /**
   * @brief Asks userId for its extended profile fields and avatar, if currently online -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::requestUserProfileDetails(). Whether an
   * answer ever comes back depends entirely on the other side's own
   * authorization decision -- surfaces via userUpdated events (data
   * actually applied) if authorized, or a chatMessageAdded auto-response
   * event in userId's own private chat if not; this reply itself only
   * confirms the request was sent, same shape as go_offline/go_online.
   */
  [[nodiscard]] QJsonObject handleRequestProfileDetails( const QJsonObject& request );

  /**
   * @brief Marks every unread message in chatId as Read, fire-and-forget.
   *
   * Unlike handleGetChatHistory(), no QEventLoop bridging: the real effect
   * (which messages flipped, the resulting unreadCountChanged()/
   * chatMessageAdded() events, the batch ReadAck(s) sent to whichever
   * sender(s) are involved) all happen asynchronously on the database
   * thread, surfaced later via the event channel or a fresh
   * get_unread_counts, not this reply. chatId == ID_LOCAL_USER is
   * validated here, not left to Core::markChatRead()'s own silent no-op --
   * same reasoning as handleAddUserToGroup()'s own id validation, so a
   * caller learns which input was wrong.
   */
  [[nodiscard]] QJsonObject handleMarkRead( const QJsonObject& request );

  /** @brief Announces this instance is/isn't typing, or recording a voice note, in one chat -- see Core::sendTypingIndicator(). */
  [[nodiscard]] QJsonObject handleSendTyping( const QJsonObject& request );

  /** @brief Sets, replaces, or removes this instance's own reaction on one message -- see Core::sendChatMessageReaction(); the toggle rule lives there. */
  [[nodiscard]] QJsonObject handleSendReaction( const QJsonObject& request );

  /** @brief Edits one of this instance's own messages -- see Core::editChatMessage(); judged after a look-up, so the outcome is an event. */
  [[nodiscard]] QJsonObject handleEditMessage( const QJsonObject& request );

  /** @brief Sends a poll to a group or a private chat -- see Core::sendPoll(); refused at once, with SmartPollRules' word. */
  [[nodiscard]] QJsonObject handleSendPoll( const QJsonObject& request );

  /** @brief Votes on a poll, changes or takes back this instance's vote -- see Core::votePoll(); judged after a look-up, so the outcome is an event. */
  [[nodiscard]] QJsonObject handleVotePoll( const QJsonObject& request );

  /** @brief Closes one of this instance's own polls -- see Core::closePoll(); judged after a look-up, so the outcome is an event. */
  [[nodiscard]] QJsonObject handleClosePoll( const QJsonObject& request );

  /** @brief Deletes one message for this instance only, or one of its own for everyone -- see Core::deleteMessageForMe() and Core::deleteChatMessageForEveryone(). */
  [[nodiscard]] QJsonObject handleDeleteMessage( const QJsonObject& request );

  /** @brief Returns every chat's current unread-message count (chats with zero unread are simply absent). */
  /** @brief The chats with own messages waiting to be sent, or one chat's (Core::waitingMessagesIn()). */
  [[nodiscard]] QJsonObject handleGetWaitingMessages( const QJsonObject& request ) const;

  /** @brief "Send again" on an own message not delivered (Core::sendChatMessageAgain()): fire-and-forget. */
  [[nodiscard]] QJsonObject handleSendMessageAgain( const QJsonObject& request );

  [[nodiscard]] QJsonObject handleGetUnreadCounts() const;

  /**
   * @brief Disconnects every connected peer, simulating this instance going offline -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::onSystemSuspending() (the same slot a real
   * OS sleep drives via SystemPowerWatcher/CoreServices::onSystemSuspending())
   * -- built for test-driving connect/disconnect behavior on demand,
   * without killing and relaunching the whole process. The real effect
   * (every currently-connected peer disconnecting) surfaces via
   * userDisconnected events on the default-on event feed, not this reply.
   */
  [[nodiscard]] QJsonObject handleGoOffline();
  /**
   * @brief Runs ask on the window's thread (setGui()) and answers socket with what it returns -- later, from the event loop.
   *
   * socket reads no further line until then (onReadyRead() stops at a
   * waiting connection), so its replies keep the order of its commands.
   * The window's answer comes back through mp_guiAnswerRoute; after
   * `consoleGuiTimeoutMsecs` the reply is `interfaceNotAnswering` and a
   * late answer is dropped (answerGui()).
   * @return `noWindow` at once for a start with none; otherwise an empty object: the reply comes later.
   */
  [[nodiscard]] QJsonObject askGui( QLocalSocket* socket, std::function<QJsonObject( ConsoleGuiInterface& gui )> ask );

  /** @brief Writes reply to socket if it still waits on the ask numbered serial, then reads the lines it held; otherwise nothing (late, or the program gone). */
  void answerGui( QLocalSocket* socket, quint64 serial, const QJsonObject& reply );

  /** @brief `gui_set_menu_bar`: ConsoleGuiInterface::setMenuBarVisible(). */
  [[nodiscard]] QJsonObject handleGuiSetMenuBar( const QJsonObject& request, QLocalSocket* socket );
  /** @brief `gui_set_console_banner`: ConsoleGuiInterface::setConsoleBannerVisible(). */
  [[nodiscard]] QJsonObject handleGuiSetConsoleBanner( const QJsonObject& request, QLocalSocket* socket );
  /** @brief `gui_set_text_size`: ConsoleGuiInterface::setTextSize(), an unknown size refused with the known ones. */
  QJsonObject handleGuiSetTextSize( const QJsonObject& request, QLocalSocket* socket );
  /** @brief `gui_set_theme`: ConsoleGuiInterface::setThemeMode(), an unknown mode refused with the known ones. */
  [[nodiscard]] QJsonObject handleGuiSetTheme( const QJsonObject& request, QLocalSocket* socket );
  /** @brief `gui_show`: ConsoleGuiInterface::showScreen(), an unknown screen refused with the known ones. */
  [[nodiscard]] QJsonObject handleGuiShow( const QJsonObject& request, QLocalSocket* socket );

  /**
   * @brief Re-announces this instance's presence if the network is available, simulating coming back online after handleGoOffline() -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::onSystemResumed(). Peers reconnecting as a
   * result surface via userConnected events on the default-on event feed,
   * not this reply -- and only if a peer is actually still running and
   * listening for the resulting broadcast.
   */
  [[nodiscard]] QJsonObject handleGoOnline();

  /**
   * @brief Runs Core::removeInactiveUsers() immediately, rather than waiting for its own tick-throttled schedule -- fire-and-forget, no reply data.
   *
   * Built for the same reason handleGoOffline()/handleGoOnline() were: a
   * script driving multi-instance tests should not have to wait roughly an
   * hour (see Core::onTickEvent()'s own comment) for a real sweep to
   * happen. The real effect (any user actually removed) surfaces via
   * userRemoved events on the default-on event feed, not this reply.
   */
  [[nodiscard]] QJsonObject handleRunInactiveUserCleanup();

  /** @brief Runs Core::applyGroupRules() immediately -- the same reason as handleRunInactiveUserCleanup(); what it did surfaces as groupRulesApplied events. */
  [[nodiscard]] QJsonObject handleRunGroupRules();

  /** @brief Sets a group's rules (Core::setGroupRules()): addMode and removeAfterDays, each optional, unchanged when omitted; answers the group as get_group does. */
  [[nodiscard]] QJsonObject handleSetGroupRules( const QJsonObject& request );

  /**
   * @brief Runs the file-offer expiry sweep immediately -- fire-and-forget, no reply data.
   *
   * Same reason handleRunInactiveUserCleanup() just above exists: a script
   * driving multi-instance tests should not have to wait roughly an hour
   * for a real sweep to happen. The real effect (an offer actually turned
   * Failed, its "expired" auto-response sent) surfaces via
   * fileTransferStateChanged/chatMessageAdded events, not this reply.
   */
  [[nodiscard]] QJsonObject handleRunFileOfferSweep();

  /** @brief The waiting term's sweep at once, activeDaysLater active days ahead (Core::runWaitingCopiesSweepForTest()): debug only. */
  [[nodiscard]] QJsonObject handleRunWaitingCopiesSweep( const QJsonObject& request );

  /** @brief Reports ClockGuard's own state: what time it is here, what the machine says, which floor is broken. */
  [[nodiscard]] QJsonObject handleClockStatus() const;

  /**
   * @brief Hands Core the real time, as the wrong-clock page's "Use this time" does.
   *
   * So that a scripted test drives the whole of the wrong-clock recovery
   * without the window. Refused below this build's own commit date; never
   * touches the system clock.
   */
  [[nodiscard]] QJsonObject handleSetClockTime( const QJsonObject& request );

  /** @brief Tells Core the system clock is right, as the wrong-clock page's "The clock is right" does; refused below the build date. */
  [[nodiscard]] QJsonObject handleConfirmSystemClock();

  /**
   * @brief Starts advertising and scanning for nearby Bluetooth peers -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::startBluetoothSearch() -- the first,
   * hardware-testable trigger, ahead of any real UI button. Peers found
   * surface the same way any other peer does, via
   * userConnected events on the default-on event feed, not this reply.
   */
  [[nodiscard]] QJsonObject handleStartBluetoothSearch();

  /**
   * @brief Stops advertising/scanning for nearby Bluetooth peers -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::stopBluetoothSearch(). Already-established
   * Bluetooth links are unaffected.
   */
  [[nodiscard]] QJsonObject handleStopBluetoothSearch();

  /**
   * @brief Sends a fresh presence announcement over the local LAN subnet broadcast -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::searchNetworkUsers() -- the explicit
   * "Search users" action for the network-broadcast discovery mechanism.
   * Peers found surface the same way any other peer does, via
   * userConnected events on the default-on event feed, not this reply.
   * @param request Optional `distance` (0-2), how far the unicast run around our address looks; out of range: `invalidValue`.
   */
  [[nodiscard]] QJsonObject handleSearchNetworkUsers( const QJsonObject& request );

  /**
   * @brief Joins the well-known multicast group and sends one announcement -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::startMulticastSearch().
   */
  [[nodiscard]] QJsonObject handleStartMulticastSearch();

  /**
   * @brief Leaves the multicast group -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::stopMulticastSearch(). Already-established
   * links are unaffected.
   */
  [[nodiscard]] QJsonObject handleStopMulticastSearch();

  /**
   * @brief Starts one search by every way requested -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::searchUsers() -- the single console
   * equivalent of ContactsScreen.qml's search dialog "Search" button. Peers found
   * surface the same way any other peer does, via userConnected events;
   * the search's end is its own searchCompleted event, broadcast
   * from wireToCore().
   */
  [[nodiscard]] QJsonObject handleSearchUsers( const QJsonObject& request );

  /** @brief Stops the running search (Core::stopSearch()) -- fire-and-forget, no reply data. */
  [[nodiscard]] QJsonObject handleStopSearch();

  /**
   * @brief Makes this instance permanently refuse both dialing out to and accepting from a given host -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::blockNetworkAddress(). Repeatable (call
   * again with another host to block more than one); in-memory only, not
   * persisted. Primarily meant for deterministic multi-instance testing
   * -- forcing two instances to never connect
   * directly, so a relay path is actually exercised rather than possibly
   * bypassed by an ordinary direct connection.
   */
  [[nodiscard]] QJsonObject handleBlockAddress( const QJsonObject& request );

  /**
   * @brief Reverses a previous block_address for the same host/host:port -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::unblockNetworkAddress(). Same "async, not
   * instant" caveat as handleBlockAddress() itself, and for the same
   * reason it can't mirror handleUnblockUser()'s own "is this actually
   * blocked" validation: the blocked-address list lives inside
   * NetworkManager, on its own thread, with no synchronous read-back path
   * the way Core::isUserBlocked() has for identity-based blocking -- this
   * always replies ok once "host" itself parses, whether or not anything
   * currently blocked actually matched it.
   */
  [[nodiscard]] QJsonObject handleUnblockAddress( const QJsonObject& request );

  /**
   * @brief Dials host:port -- fire-and-forget, a thin wrapper around Core::connectToKnownAddress(), the manual "+" flow's own call.
   *
   * Same "async, not instant" caveat as handleBlockAddress(). Lets a
   * scenario give two instances on one machine a second path (127.0.0.1
   * next to the LAN address). Error if "host" is not an address or
   * "port" is out of range; error "network not started" with the code
   * `networkNotStarted` if it arrives before the network services are up
   * (refused, never held).
   */
  [[nodiscard]] QJsonObject handleConnectToAddress( const QJsonObject& request );

  /** @brief Core::addAddress(); a refusal is `invalidValue`, its name in the text. */
  [[nodiscard]] QJsonObject handleAddAddress( const QJsonObject& request );

  /** @brief Core::removeAddedAddress(), the address written as list_addresses says it. */
  [[nodiscard]] QJsonObject handleRemoveAddress( const QJsonObject& request );

  /** @brief Core::addedAddressRows(). */
  [[nodiscard]] QJsonObject handleListAddresses() const;
  /** @brief `test_connection`: starts a connection test (Core::startConnectionTest()) and answers its id; the steps come as events. */
  [[nodiscard]] QJsonObject handleTestConnection( const QJsonObject& request );
  /** @brief `clear_chat`: Core::clearChat(); "chat not found" when the id names no chat. */
  [[nodiscard]] QJsonObject handleClearChat( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleGetKeepMessages() const;
  [[nodiscard]] QJsonObject handleSetKeepMessages( const QJsonObject& request );
  /** @brief Waits for Core::dueMessagesCounted() on this thread, as handleGetChatHistory() waits for its page. */
  [[nodiscard]] QJsonObject handleCountDueMessages( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleRunKeepMessagesSweep( const QJsonObject& request );
  /** @brief `connection_test_status`: the running (or last) connection test as it reads now. */
  [[nodiscard]] QJsonObject handleConnectionTestStatus();
  /** @brief The running (or last) connection test as JSON: id, host, port, running, cause and every step (connectionTestStepToJson()). */
  [[nodiscard]] QJsonObject connectionTestToJson() const;
  /** @brief Core::connectionTestStepsChanged(): one `connectionTestStep` event per step whose verdict or code changed since the last one said. */
  void onConnectionTestStepsChanged( const QUuid& test_id );

  /**
   * @brief Lists a peer's live links, TCP and Bluetooth -- Core::peerLinks() and which one is primary.
   *
   * **linkId as a decimal string**: a 64-bit id does not survive a JSON
   * number, whose readers typically hold doubles. Error if "userId"
   * doesn't name a valid, non-local user.
   */
  [[nodiscard]] QJsonObject handleListLinks( const QJsonObject& request ) const;
  [[nodiscard]] QJsonObject handleListLeases() const;

  /**
   * @brief Reports NetworkStats: bytes and frames per Message::Type, connections, dials, handshakes, worst tick lateness.
   *
   * The tool for measuring a mesh of instances. **Counters are
   * cumulative, the two connection numbers are gauges**: a caller
   * derives a rate by diffing two samples and dividing by the difference
   * of "uptimeMs", which is exactly why nothing here is a pre-computed
   * per-second figure -- an average over a whole run answers no question
   * a scaling measurement asks.
   *
   * **"byType" omits a type with no traffic at all**: a reply polled every
   * few seconds from 200 instances should carry what actually moved, not
   * 32 rows of zeroes. An absent type means zero, never "unknown".
   *
   * With "reset" true, every counter is zeroed and the uptime clock
   * restarted *after* the reply is built, so the caller still sees the
   * window it just closed -- the only way to bound the worst-lateness
   * maximum to one experiment phase.
   */
  [[nodiscard]] QJsonObject handleNetworkStats( const QJsonObject& request ) const;

  /** @brief `mesh_stats`: Core::meshStats(), cumulative as network_stats' counters are; "reset" zeroes them after the reply. */
  [[nodiscard]] QJsonObject handleMeshStats( const QJsonObject& request ) const;
  [[nodiscard]] QJsonObject handleMakeSupportFile() const;

  /**
   * @brief `set_parameter`: sets one named runtime scaling parameter, the same names `--param=` and `beebeep.rc`'s `[Scaling]` take.
   *
   * The whole point of it is changing a number in a live mesh of two
   * hundred without restarting them, during a measurement; the values in
   * force are echoed by `network_stats`. Error for an unknown name or a
   * value that is not a whole number.
   */
  [[nodiscard]] QJsonObject handleSetParameter( const QJsonObject& request );

  /**
   * @brief Closes one link to a peer as if its path had died -- fire-and-forget, a thin wrapper around Core::closePeerLink().
   *
   * Same "async, not instant" caveat as handleBlockAddress(): the reply only
   * confirms the request left Core. Error if "linkId" is not a decimal
   * unsigned number, or names no link Core currently knows for that user.
   */
  [[nodiscard]] QJsonObject handleCloseLink( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleSendPeerCheck( const QJsonObject& request );
  /** @brief `send_unknown_type` -- testing only: Core::sendUnknownTypeForTest(). */
  [[nodiscard]] QJsonObject handleSendUnknownType( const QJsonObject& request );
  /** @brief `note_nearby` -- a Debug build's only: one Bluetooth hearing of a user, through Core::onBluetoothNearbyHeard(). */
  [[nodiscard]] QJsonObject handleNoteNearby( const QJsonObject& request );
  /** @brief `chat_draft` -- a Debug build's only: Core::setChatDraft() when "text" is given, and what Core::chatDraft() holds. */
  [[nodiscard]] QJsonObject handleChatDraft( const QJsonObject& request );
  /** @brief `note_data_folder_not_private`: Core::reportDataFolderPrivate( false ) -- Debug only. */
  [[nodiscard]] QJsonObject handleNoteDataFolderNotPrivate();
  /** @brief `note_master_without_keyring`: Core::reportMasterWithoutKeyring( true ) -- Debug only. */
  [[nodiscard]] QJsonObject handleNoteMasterWithoutKeyring();
  /** @brief `note_newer_version`: Core::noteNewerVersion() -- Debug only. */
  [[nodiscard]] QJsonObject handleNoteNewerVersion( const QJsonObject& request );
  /** @brief `check_updates_now`: UpdateChecker::checkNow() -- Debug only. */
  [[nodiscard]] QJsonObject handleCheckUpdatesNow();
  /** @brief `note_bluetooth_link` -- a Debug build's only: a Bluetooth link of a user that no radio opened, so it is online over Bluetooth. */
  [[nodiscard]] QJsonObject handleNoteBluetoothLink( const QJsonObject& request );
  /** @brief `send_mesh_text` -- a Debug build's only: a private text sent both ways, through Core::sendChatMessageOverMesh(). */
  [[nodiscard]] QJsonObject handleSendMeshText( const QJsonObject& request );

  /** @brief `send_public_announcement` -- a Debug build's only: a venue's announcement through Core::sendDebugPublicAnnouncement(). */
  [[nodiscard]] QJsonObject handleSendPublicAnnouncement( const QJsonObject& request );

  /** @brief `note_public_row` -- a Debug build's only: a row of the square with no radio, through Core::noteDebugPublicRow(). */
  [[nodiscard]] QJsonObject handleNotePublicRow( const QJsonObject& request );

  /** @brief `send_sos` -- a Debug build's only: a call for help through Core::sendDebugCallForHelp(). */
  [[nodiscard]] QJsonObject handleSendSos( const QJsonObject& request );
  /** @brief `send_mesh_frame` -- a Debug build's only: one mesh frame over a peer's Bluetooth link, through Core::sendMeshFrameForTest(). */
  [[nodiscard]] QJsonObject handleSendMeshFrame( const QJsonObject& request );
  /** @brief `force_mesh_order` -- a Debug build's only: this device below or above every neighbour in the Bluetooth mesh's order, or back to the beacon ids. */
  [[nodiscard]] QJsonObject handleForceMeshOrder( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleCrashNow( const QJsonObject& request );
  /** @brief `make_crash_file` -- a Debug build's only: the file Send makes from one report, through SupportFile::writeCrashFile(). */
  [[nodiscard]] QJsonObject handleMakeCrashFile( const QJsonObject& request ) const;
  /** @brief `die_after_receive_checkpoint` -- a Debug build's only: arms one crash after a receive checkpoint, through Core::dieAfterReceiveCheckpointForTest(). */
  [[nodiscard]] QJsonObject handleDieAfterReceiveCheckpoint( const QJsonObject& request );

  /**
   * @brief Blocks a contact by identity -- persisted, and refuses that peer's connections from now on -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::blockUser(). Unlike handleBlockAddress()
   * (raw host:port, in-memory, test-oriented), this is the real "block
   * this contact" action: identity-based (QUuid), persisted across
   * restarts, and closes the peer's current connection immediately if it
   * has one. Error if "userId" doesn't name a valid, non-local user.
   */
  /** @brief `confirm_key_change`: Core::confirmE2EKeyChange(); `changed` false when nothing waited for a confirmation. */
  [[nodiscard]] QJsonObject handleConfirmKeyChange( const QJsonObject& request );
  [[nodiscard]] QJsonObject handleBlockUser( const QJsonObject& request );

  /**
   * @brief Reverses a previous block -- this peer may connect again from now on -- fire-and-forget, no reply data.
   *
   * A thin wrapper around Core::unblockUser(). Takes the peer's own uuid,
   * not a userId -- see that method's own doc comment for why. Error if
   * "userUuid" doesn't parse as a uuid, or names a peer that isn't
   * currently blocked.
   */
  [[nodiscard]] QJsonObject handleUnblockUser( const QJsonObject& request );

  /**
   * @brief Lists every currently blocked peer.
   *
   * A thin wrapper around Core::blockedUsers().
   */
  [[nodiscard]] QJsonObject handleListBlockedUsers() const;

  /**
   * @brief Describes every command socket's scope may call, or one named by request's optional "command" field.
   *
   * A thin wrapper around m_commandManager.describeAll()/describe() at
   * socket's scope -- see their own doc comments: a command, an argument or
   * an enum value above it is left out, and a command above it is answered
   * as an unknown one. Gated behind authentication like every other
   * command, since the command list itself is worth protecting from an
   * unauthenticated caller along with everything else.
   */
  [[nodiscard]] QJsonObject handleHelp( const QJsonObject& request, QLocalSocket* socket ) const;

  /**
   * @brief Sets a named runtime parameter -- "notifications"/"notificationsEnabled"/"notificationSound"/"autoAcceptKeyChanges"/"dropGroupInvitationsFromNonContacts"/"acceptGroupInvitationsFromContacts" (on/off), "shareProfileWith" (everyone/contactsonly), "shareStatusWith" (contacts/nobody), "autoAcceptMaxSizeMiB" (a whole number, 0 for no limit), "inactiveUserDays" (a whole number of active days, 0 for never).
   *
   * "notifications" reuses handleSubscribe()/handleUnsubscribe()
   * directly rather than duplicating their m_subscribedClients
   * mutation -- "set param=notifications value=off" and the plain
   * "unsubscribe" command end up in exactly the same state.
   * "shareProfileWith" (value "everyone"/"contactsonly",
   * case-insensitive) is a thin wrapper around
   * Core::setProfileShareContactsOnly() -- it gates whom the profile
   * details are shared with. An
   * unrecognized param, or a value not valid for that param, is an error
   * naming which was wrong.
   */
  [[nodiscard]] QJsonObject handleSet( const QJsonObject& request, QLocalSocket* socket );

  /**
   * @brief `set` for a setting the window keeps itself: "textSize", "alwaysShowSearch", "compactList" or "showDeviceNames", through askGui().
   *
   * **Without a window refused, `noWindow`, never written for the next
   * start**: each settings key has one writer, and these are the window's.
   * @param value As dispatch() admitted it: "on"/"off", or a text size as the settings file spells it.
   */
  [[nodiscard]] QJsonObject setViewSetting( const QString& param, const QString& value, QLocalSocket* socket );

  /** @brief set_status: available, busy for some minutes, or away as an idle watcher says it. */
  [[nodiscard]] QJsonObject handleSetStatus( const QJsonObject& request );

  /**
   * @brief Gives socket the scope of the role whose password request carries, capped; replies `{scope, capped}`.
   *
   * Compared in constant time against every role (ConsolePasswordFile::
   * scopeFor()). A second "auth" on an authenticated connection replaces
   * its scope. A wrong password leaves the scope as it was and counts
   * against c_maxFailedAuthAttempts for socket; the connection is
   * disconnected (deferred, same reasoning as handleQuit()/
   * handleDisconnect()) once that cap is reached. With no password file
   * (or under `--console-debug`) there is nothing to authenticate against:
   * an error, "no password configured".
   */
  [[nodiscard]] QJsonObject handleAuth( const QJsonObject& request, QLocalSocket* socket );

  /**
   * @brief Starts pushing broadcastEvent() lines to socket, until handleUnsubscribe() or disconnect: every event, or only request's `events`.
   *
   * **A name the connection could not hear is refused, never ignored**:
   * unknown, or above its scope (answered the same, as `help` hides it),
   * code unknownEvent -- a typo must not filter everything out. An empty
   * list is refused too (it would mean "nothing" while subscribed); a name
   * given twice counts once. Plain `subscribe` (and `set notifications on`)
   * drops any filter.
   */
  [[nodiscard]] QJsonObject handleSubscribe( const QJsonObject& request, QLocalSocket* socket );

  /** @brief Stops pushing broadcastEvent() lines to socket, its filter dropped; ordinary command/reply traffic is unaffected. */
  [[nodiscard]] QJsonObject handleUnsubscribe( QLocalSocket* socket );

  /**
   * @brief Replies, then asks the whole process to quit via quitRequested().
   *
   * **The emission is deferred one event-loop trip (QTimer::singleShot(0, ...))**,
   * not fired synchronously from inside this handler: onReadyRead() only
   * writes this command's own reply *after* handleCommand() returns, so
   * quitRequested() must never risk being observed (e.g. by a future
   * aboutToQuit() hook) before that reply is actually queued. Verified
   * against Qt's own QCoreApplication::quit() implementation that this is
   * not a problem today (quit() only posts a quit condition, never a
   * synchronous teardown) -- deferring anyway makes that a structural
   * guarantee instead of an accident of today's code having no
   * aboutToQuit() listener yet.
   */
  [[nodiscard]] QJsonObject handleQuit();

  /**
   * @brief Replies, then closes only the calling client's own socket.
   *
   * Named the same as NetworkManager::disconnectAllPeers()/
   * Core::disconnectAllRequested(), which mean something else entirely
   * (tearing down P2P network connections) -- not ambiguous in practice,
   * since this command is always issued from the very socket it closes
   * and takes no id/target parameter, but flagged here for anyone
   * grepping this codebase for "disconnect". Deferred the same way and for
   * the same reason as handleQuit(): QLocalSocket::disconnectFromServer()
   * itself already flushes any pending write before actually closing, but
   * only once this command's own reply has actually been queued for
   * writing, which happens after this method returns.
   */
  [[nodiscard]] QJsonObject handleDisconnect( QLocalSocket* socket );

  Core& m_core;
  ConsoleServerConfig m_config;
  QList<QLocalSocket*> m_clients;

  /** The name -> handler registry every command dispatches through; see registerCommands(). */
  ConsoleCommandManager m_commandManager;

  /** Clients receiving the event channel -- every connection by default (onNewConnection()); "unsubscribe"/"set param=notifications value=off" opt out. See broadcastEvent(). */
  QSet<QLocalSocket*> m_subscribedClients;

  /** A subscribed client's `subscribe events=[...]`, one bit per ConsoleEvent; absent: every event. Removed on unsubscribe and disconnect. */
  QHash<QLocalSocket*, std::bitset<static_cast<std::size_t>( ConsoleEvent::NumConsoleEvents )>> m_eventFilters;

  /** Every connected client's scope: initialScope() on connect, a role's (capped) after "auth", removed on disconnect. See guard(). */
  QHash<QLocalSocket*, ConsoleScope> m_clientScopes;

  /** Wrong-password count per client since its last success, or since connecting; see handleAuth(). */
  QHash<QLocalSocket*, int> m_failedAuthAttempts;

  /** The console-wide wait after a wrong password, on m_authClock's time; see answerLine(). */
  ConsoleAuthPause m_authPause;
  QElapsedTimer m_authClock;
  /** An `auth` line that came during the pause, with its connection, in arrival order; nothing more is read from that connection until it is answered. */
  QList<QPair<QPointer<QLocalSocket>, QByteArray>> m_heldPasswords;
  QTimer m_heldPasswordsTimer;

  /** The connection test the step events were last said for, and each step's verdict and code then -- see onConnectionTestStepsChanged(). */
  QUuid m_saidConnectionTestId;
  QHash<int, QString> m_saidConnectionTestSteps;

  /** Commands whose handler is on the stack now, nested loops included; see isRunningCommand(). */
  int m_commandsRunning = 0;

  /**
   * Sockets gone while a command ran, deleted once the last command returned.
   *
   * **Deliberately not deleteLater() at once**: a disconnection handled
   * inside a handler's nested event loop would have its deferred delete
   * delivered by that same nested loop, freeing the socket while the frame
   * that emitted its readyRead -- QLocalSocket's own notification code,
   * under onReadyRead() -- is still on the stack. Called from onReadyRead()
   * once the count is back to zero, the delete lands only when control is
   * back in the loop that dispatched readyRead, every frame returned.
   */
  QList<QLocalSocket*> m_parkedSockets;

  /** Connections closeAll() closed whose farewell is still on its way: no longer clients, still this server's children; see hasPendingFarewells(). */
  QList<QLocalSocket*> m_farewellSockets;
  /** closeAll( Linger )'s budget: when it fires, onFarewellBudgetSpent(). */
  QTimer m_farewellTimer;

  /** What reportConnectionChanges() last announced. */
  int m_reportedConnectedCount = 0;
  ConsoleScope m_reportedHighestScope = ConsoleScope::None;

  /** The latest held fileTransferProgress payload per transfer, oldest transfer first; see queueFileTransferProgress(). */
  QList<QJsonObject> m_pendingFileTransferProgress;
  QTimer m_fileTransferProgressTimer;
  std::function<QByteArray( const QString& file_path )> m_avatarPreparer;
  ConsoleGuiInterface* mp_gui = nullptr; /**< See setGui(); not owned. */
  QPointer<QObject> mp_guiContext;       /**< See setGui(): where the calls on mp_gui are posted. */
  /** The window's way back here; closed by the destructor. See askGui(). */
  std::shared_ptr<ConsoleGuiAnswerRoute> mp_guiAnswerRoute;
  /** Each connection waiting on the window, and the number of the ask it waits on: a reply for another number is late. */
  QHash<QLocalSocket*, quint64> m_guiWaits;
  quint64 m_lastGuiAskSerial = 0;
#if defined( BEEBEEP_USE_MINI_APPS )
  MiniAppInstaller* mp_bundleInstaller = nullptr; /**< See setBundleInstaller(); not owned. */
  CatalogueInstaller* mp_catalogueInstaller = nullptr; /**< See setBundleInstaller(); not owned. */
#endif
  ChatArchiveService* mp_chatArchiveService = nullptr; /**< See setChatArchiveService(); not owned. */
  /** See setGuiStallWatchdog(): a connection, not a pointer, since the watchdog is destroyed on its own thread. */
  QMetaObject::Connection m_guiStallConnection;

  QString m_lastAnnouncedNewerVersion; /**< The version newerVersionAvailable last named: each one is announced once. */
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  std::function<LegacyImportReport( const QString& folder )> m_legacyInstallationImporter;
#endif
};

#endif // MM_CONSOLESERVER_H
