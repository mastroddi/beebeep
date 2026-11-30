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


#ifndef MM_MINIAPPINSTALLER_H
#define MM_MINIAPPINSTALLER_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>

#include "MiniAppArchive.h"
#include "MiniAppManifest.h"
#include "PluginPolicy.h"
#include "TranslatableText.h"

class PluginHost;
class PluginLoader;

/**
 * @class MiniAppInstaller
 * @brief Puts a Mini App that arrived as a `.beebundle` file into the data folder's `plugins/` and registers it, after checking all of it; and takes it away again.
 *
 * The one door a Mini App comes in by on a desktop where no package carries one: installed from a file the person downloaded or was given,
 * and -- the same call -- from the bytes a contact sent. **Nothing reaches the disk before everything is checked**, in this order:
 * the framing and its bounds (MiniAppArchive); the manifest read and valid (MiniAppManifest) and written for a command set this BeeBEEP
 * offers; the category not switched off (`DisabledCategories`, the administrator's, refused with a word); the signature of the manifest's
 * own bytes under the plugin key, unless `AllowUnsigned`; every file the manifest lists present with its SHA-256, and no file it does not
 * list. Then the files are written to a staging folder beside the target and moved into place -- the older copy aside first, then removed
 * -- so a crash leaves a whole bundle or none, and the plugin loader registers it by the same version rule as a scan: **the highest
 * version wins**, so a copy no newer than the one already here is "already have it", not an error, and touches nothing.
 *
 * **What a crash leaves is tidied** at construction (before the loader's scan) and before each install: the staging folders
 * (`.installing-*`) are removed, and so is a copy put aside (`.replaced-*`) -- unless its place is empty, the crash having come between
 * the two renames: then it is the game, and is put back first. The loader never takes a dot-folder for a plugin.
 *
 * **Off the core thread, in four steps** (startInstall()): the file read and every check above on a worker, on copies taken at the
 * start (the size bound, the policy, the key, the language) and nothing of the loader's or the host's; on the core thread the rules on
 * what is here (the version, another form of the same id, a live game); the files written to the staging folder on a worker -- the
 * slow part, each file synced to disk; then on the core thread those rules again (a live game may have started meanwhile), the moves
 * and the registration. install() runs the same four steps one after the other on the calling thread. **One install at a time**: another
 * one asked meanwhile is refused in words. Destroyed mid-install, the worker still ends and leaves at most a staging folder, tidied as
 * any crash's.
 *
 * **And the way out**: uninstall() for a Mini App installed from a file -- nothing refuses it but the disk, its sessions under way
 * ended, its folder moved aside first so a refusal leaves everything whole -- and uninstallFolder() for a folder the loader refused.
 *
 * **Only a live game being played blocks the upgrade** (a session of a live mode inviting or running): the person is told to end it
 * first. A correspondence game or one put aside never does: the loader replaces the older copy in place, so no session ends, and each
 * opens on the files it finds when it starts. Every message keeps its English source, for the log and the console, and the interface translates it where it shows it; this class
 * logs nothing a user need not read.
 */
class MiniAppInstaller : public QObject
{
  Q_OBJECT
public:
  /** @brief What happened to the bundle. */
  enum class Status : quint8
  {
    Installed = 0,   /**< New here: written and registered. */
    Replaced = 1,    /**< A newer version than the one here: written over it and registered. */
    AlreadyHave = 2, /**< This version or a newer one is here already: nothing was touched. */
    Refused = 3,     /**< Not installed (or not uninstalled); message() says why. */
    Uninstalled = 4  /**< uninstall() or uninstallFolder(): its folder gone, the plugin unregistered. */
  };

  struct Result
  {
    Status status{ Status::Refused };
    QString pluginId;
    QString name;      /**< The bundle's name in BeeBEEP's language, when it could be read. */
    quint32 version{ 0 };
    TranslatableText message; /**< What the person reads: english() on the console, translated() on the screen. */
    int sessionsEnded{ 0 };   /**< uninstall(): the sessions under way it ended. */
  };

  /**
   * @param loader Registers what is installed; borrowed, must outlive this object.
   * @param host Ends the sessions of an uninstalled plugin; borrowed, must outlive this object.
   * @param data_plugins_folder The data folder's `plugins/`: where a game is installed (created when missing).
   * @param language The language the bundle's name is shown in (`it`, `pt_BR`, empty: English).
   * @param parent Owner; null for a parentless object.
   */
  MiniAppInstaller( PluginLoader& loader, PluginHost& host, const QString& data_plugins_folder, const QString& language, QObject* parent = nullptr );

  /** @brief Checks archive_bytes and installs the bundle it holds, every step on the calling thread. */
  [[nodiscard]] Result install( const QByteArray& archive_bytes );

  /**
   * @brief Installs the `.beebundle` file at file_name, the reading, the checks and the writing off this thread.
   * @param file_name A path, or the content:// string Android's picker gives (QFile opens it by that string).
   *
   * @param expected_id When not empty, the id its manifest must carry: the catalogue's entry, which lists what the bundle proves.
   * @param expected_version The version its manifest must carry, with \p expected_id.
   *
   * installFinished() follows once for each call, never before this returns: a call while another install runs is refused.
   */
  void startInstall( const QString& file_name, const QString& expected_id = QString(), quint32 expected_version = 0 );

  [[nodiscard]] bool isInstalling() const noexcept { return m_isInstalling; }

  /** @brief True when plugin_id is a Mini App this installer put in the data folder's `plugins/` (PluginHost::isInstalledFromFile()): one that came with BeeBEEP never is. */
  [[nodiscard]] bool canUninstall( const QString& plugin_id ) const;

  /** @brief plugin_id's sessions not over -- inviting, active, put aside, live or not: what uninstall() ends, for the question asked first. */
  [[nodiscard]] int sessionsUnderWay( const QString& plugin_id ) const;

  /**
   * @brief Removes the Mini App plugin_id installed from a file: its sessions under way ended, its folder gone, the plugin unregistered.
   *
   * **Nothing refuses it but the disk**: a session under way, live or not, is ended for everybody (Unavailable, as a Mini App
   * missing here); the question that counted them was asked first. **Nothing half-done**: the folder is renamed aside
   * (`.removing-*`) before anything else, so a folder the system will not let go (one made by another tool) refuses in words
   * with every session and the registration as they were; once aside it is removed by its full path, and what a crash leaves
   * is tidied at the next start. A copy it shadowed (the package's, an older version) is registered again. **Its saved state
   * is kept**: the settings under its id are not BeeBEEP's to forget, so the same Mini App installed again finds them. One at
   * a time with installs.
   */
  [[nodiscard]] Result uninstall( const QString& plugin_id );

  /** @brief PluginHost::isRemovableFolder(): a real folder (no link), a direct child of the data folder's `plugins/`, holding no registered plugin -- one the loader refused. */
  [[nodiscard]] bool canUninstallFolder( const QString& folder ) const;

  /** @brief Removes folder, one canUninstallFolder() allows, as uninstall() removes a Mini App's: aside first, then gone, its notices taken off the host's list. */
  [[nodiscard]] Result uninstallFolder( const QString& folder );

  /** The step that writes the files to the staging folder, run on a worker thread. */
  using StagingWriter = std::function<bool( const MiniAppArchive::Content& content, const QString& staging )>;
  /** @brief Every file of content written to the staging folder, each synced: the writer by default. A failure is logged with its path and the system's reason. */
  [[nodiscard]] static bool writeStaging( const MiniAppArchive::Content& content, const QString& staging );
  /** @brief Replaces the staging write: for a test that must act while the files are being written. */
  void setStagingWriter( StagingWriter writer ) { m_stagingWriter = std::move( writer ); }

signals:
  void installFinished( const MiniAppInstaller::Result& result );
  /** @brief uninstall()'s or uninstallFolder()'s result, either way, emitted before it returns: what the interface says. */
  void uninstallFinished( const MiniAppInstaller::Result& result );

private:
  /** What the worker's checks read, copied at the start. */
  struct Checks
  {
    qint64 maxBytes{ 0 };
    PluginPolicy policy;
    QByteArray signingPublicKey;
    QString language;
    QString expectedId;         /**< Not empty for a catalogue's download: the id its entry lists. */
    quint32 expectedVersion{ 0 }; /**< The version its entry lists. */
  };

  /** The worker's verdict on an archive: refused (result says why) or passed, with what it holds. */
  struct Checked
  {
    bool passed{ false };
    Result result;
    std::optional<MiniAppArchive::Content> content;
    MiniAppManifest manifest;
  };

  [[nodiscard]] static Result refusal( const TranslatableText& message, const QString& plugin_id = QString() );
  [[nodiscard]] Checks checks() const;
  /** @brief Worker: the file read within the size bound, then check(). */
  [[nodiscard]] static Checked readAndCheck( const QString& file_name, const Checks& checks );
  /** @brief Worker: the framing, the manifest, the SDK, the category, the signature and every file's hash. */
  [[nodiscard]] static Checked check( const QByteArray& archive_bytes, const Checks& checks );
  /** @brief Core thread: the rules on what is here; a result when the install stops (refused, or already installed), none to go on. */
  [[nodiscard]] std::optional<Result> checkWhatIsHere( const Checked& checked, bool* replaces ) const;
  /** @brief Core thread, before writing: checkWhatIsHere() and the folder; none to go on, with staging the folder to write. */
  [[nodiscard]] std::optional<Result> prepare( const Checked& checked, QString* staging ) const;
  /** @brief Core thread, after writing: the rules again, then the moves into place and the registration. */
  [[nodiscard]] Result putInPlace( const Checked& checked, const QString& staging );
  /** @brief The end of an install, either way: logged, the next one allowed. */
  Result finish( const Result& result );
  void onChecked();
  void onWritten();
  /** @brief Moves folder (a direct child of m_dataPluginsFolder) aside as `.removing-*`, then removes it; false, nothing moved, when the system refuses the move. */
  [[nodiscard]] bool removeFolder( const QString& folder ) const;
  /** @brief uninstall()'s work, before its signal. */
  [[nodiscard]] Result uninstallNow( const QString& plugin_id );
  /** @brief uninstallFolder()'s work, before its signal. */
  [[nodiscard]] Result uninstallFolderNow( const QString& folder );
  /** @brief Removes the `.installing-*`, `.replaced-*` and `.removing-*` folders of m_dataPluginsFolder, putting back first a copy put aside whose place is empty. */
  void removeLeftovers() const;

  PluginLoader& m_loader;
  PluginHost& m_host;
  QString m_dataPluginsFolder;
  QString m_language;
  StagingWriter m_stagingWriter{ &MiniAppInstaller::writeStaging };
  bool m_isInstalling{ false };
  QElapsedTimer m_elapsed;
  QFutureWatcher<Checked> m_checking;
  QFutureWatcher<bool> m_writing;
  Checked m_checked;   /**< startInstall()'s archive between the steps. */
  QString m_staging;
};

#endif // MM_MINIAPPINSTALLER_H
