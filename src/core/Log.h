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

#ifndef MM_LOG_H
#define MM_LOG_H

#include <QDate>
#include <QDateTime>
#include <QLoggingCategory>

class QString;
class QSettings;

/**
 * One category per subsystem, not per class -- fine-grained enough to
 * filter (e.g. "just the network stack") without fragmenting into a
 * category per file. Categories are debug-enabled by default (Qt only
 * disables debug output by default for its own "qt.*" categories), so
 * every qCDebug() using one of these already shows up in a normal run --
 * no configuration needed to "follow the startup from the console".
 */
Q_DECLARE_LOGGING_CATEGORY( lcApp )         ///< CoreServices and application bootstrap: settings, translations, lifecycle.
Q_DECLARE_LOGGING_CATEGORY( lcCore )        ///< Core/UserManager/VNumberManager: identity resolution, local user.
Q_DECLARE_LOGGING_CATEGORY( lcNetwork )     ///< The whole network stack: NetworkManager, NetworkServer, NetworkBroadcaster, Connection(Socket), crypto handshake.
Q_DECLARE_LOGGING_CATEGORY( lcDatabase )    ///< DatabaseTaskRunner/DatabaseMain.
Q_DECLARE_LOGGING_CATEGORY( lcServiceHost ) ///< ServiceHost: starting/stopping the database and network threads.
Q_DECLARE_LOGGING_CATEGORY( lcUi )          ///< src/ui: controllers, models, and image providers bridging Core to QML.
Q_DECLARE_LOGGING_CATEGORY( lcPlugins )     ///< The plugin host and everything a plugin session does: the wire, the loader, the sessions, the bridge.

/**
 * @namespace Log
 * @brief Installs BeeBEEP's own message handler: human-readable console output, plus a dated, rotating log file where the filesystem allows it.
 *
 * Deliberately not gated behind any debug/release build flag: the whole
 * point is that a user running an ordinary release build can be asked to
 * reproduce a problem and send back the resulting log, the same workflow
 * the legacy codebase's own Log class supported. Verbosity is controlled at
 * runtime instead (see enablePanicMode()), never by shipping a different
 * binary.
 *
 * **Daily rotation**: one file per calendar day
 * (`dailyLogFilePath()`, `"beebeep-YYYY-MM-DD.log"`), appended to across
 * however many runs land on the same day -- BeeBEEP is meant to stay
 * running/reconnected for a long time (a P2P messenger, not a
 * launch-and-quit tool), so a single long session rotates onto a fresh
 * file at the next local-midnight boundary too, checked cheaply on every
 * logged line (see the implementation's own `messageHandler()`) rather
 * than needing a timer of its own. Any `beebeep-*.log` file in the same
 * directory older than `c_logRetentionDays` is deleted at both `install()`
 * and every rotation -- see `pruneOldLogFiles()`.
 */
namespace Log
{

/** How many days' worth of dated log files to keep before pruneOldLogFiles() deletes one -- not user-configurable today. */
constexpr int c_logRetentionDays = 7;

/**
 * @brief Installs the message handler for the remainder of the process's lifetime.
 * @param log_dir Directory to write this run's dated log file into (see dailyLogFilePath()) -- never a
 * fixed filename, since which file is current changes at each local-midnight rollover. Console output
 * always happens regardless; if this is empty, or the directory can't be written to (some mobile
 * sandboxes have no such writable location at all), logging is simply console-only -- never a hard
 * failure.
 */
void install( const QString& log_dir = QString() );

/**
 * @brief Until install(), every line goes to the console and is kept, to be written into the file install() opens.
 *
 * A start's first steps (the data folder made private, its reason when it
 * cannot be) run before the folder holding the log may be written to: what
 * they say would otherwise reach the console alone, never the log or a
 * support file. **The run header stays the file's first line** (set it
 * before install()): it names the build, which a reader needs before
 * anything that build said; the kept lines follow it, each with its own
 * time. At most c_maxHeldLines are kept; the file says how many more went.
 */
void holdUntilInstalled();

constexpr int c_maxHeldLines = 64;

/**
 * @brief Logs line now, and writes it again at the top of every log file this process opens later.
 *
 * Meant for the line that names the build: a support file carries only the
 * dated log files, and a run that crosses midnight goes on in a new file
 * that would otherwise never say which build wrote it.
 * **Deliberately written straight into the reopened file**, not logged: the
 * reopen happens inside the message handler, holding the lock a log call
 * would take again.
 * @param line The text, without timestamp or level; empty stops the repeat.
 */
void setRunHeader( const QString& line );

/**
 * @brief Builds the dated log file path a given calendar date's own entries belong in.
 * @param log_dir Directory the file lives in.
 * @param date The calendar date to build a path for -- typically QDate::currentDate().
 * @return `<log_dir>/beebeep-YYYY-MM-DD.log`.
 */
[[nodiscard]] QString dailyLogFilePath( const QString& log_dir, const QDate& date );

/**
 * @brief Deletes every "beebeep-*.log" file directly inside log_dir whose last write is more than c_logRetentionDays old.
 *
 * A pure, self-contained file operation -- callable and testable on its
 * own, with no message handler installed and no global state touched,
 * unlike the rest of this namespace (installing the handler itself is
 * not covered by the tests, only checked by hand). Only ever touches
 * files matching the exact naming dailyLogFilePath() produces, never
 * anything else in log_dir (the database, settings, ...).
 * @param log_dir Directory to sweep; a no-op if it doesn't exist or isn't a directory.
 * @param now Reference point "today" is measured from; defaults to QDateTime::currentDateTime(),
 * overridable for a deterministic test.
 * @return How many files were removed.
 */
int pruneOldLogFiles( const QString& log_dir, const QDateTime& now = QDateTime::currentDateTime() );

/**
 * @brief Enables debug/info output for BeeBEEP's logging categories and for the few of Qt's a report needs (PanicLogCategories).
 *
 * **Deliberately not every category of Qt's**: some write the text of what is drawn, messages and passwords shown included.
 * QT_LOGGING_RULES, which Qt reads after these rules, turns one of them on for a developer.
 *
 * Meant for troubleshooting one specific report: triggered by the
 * `--panic-mode` command-line argument, or by a persisted "Log/PanicMode"
 * settings flag a user can be asked to turn on and leave on across
 * restarts, without needing a special build or to remember a flag every
 * time.
 */
void enablePanicMode();

/**
 * @brief Returns whether panic mode is currently persisted as enabled -- the single source of truth `CoreBootstrap::start()` and a settings screen both read.
 * @param settings Backing store; must already be open/usable.
 * @return The persisted `Log/PanicMode` value, or false if never set.
 */
[[nodiscard]] bool isPanicModeEnabled( QSettings& settings );

/**
 * @brief Persists whether panic mode should be enabled -- does not itself call enablePanicMode().
 *
 * Turning it on takes effect immediately if the caller also calls
 * enablePanicMode() right after (as `CoreBootstrap::start()` does);
 * turning it off only ever takes effect at this process's own next start --
 * there is no matching "disable" call, since `QLoggingCategory::setFilterRules()`
 * has no way to restore whatever narrower rules were in effect before.
 * @param settings Backing store; must already be open/usable.
 * @param enabled New value for `Log/PanicMode`.
 */
void setPanicModeEnabled( QSettings& settings, bool enabled );

} // namespace Log

#endif // MM_LOG_H
