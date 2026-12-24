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

#ifndef MM_COMMANDLINEARGUMENTS_H
#define MM_COMMANDLINEARGUMENTS_H

#include "NetworkAddress.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

/**
 * @struct CommandLineArguments
 * @brief The values of every `--name=value` flag a BeeBEEP executable understands, as CommandLineOptions::parse() read them.
 *
 * A plain value: parsing has no side effects, so a test checks it directly
 * and the bootstrap (CoreBootstrap) decides what each value does. An empty
 * string or an empty optional means the flag was not given.
 */
struct CommandLineArguments
{
  std::optional<quint16> listenPort;            /**< --listen-port; an unparsable value reads as 0, as it always has. */
  QString identitySeed;                         /**< --identity-seed. */
  QString catalogueSource;                      /**< --catalogue-source: Debug builds only. */
  QString displayName;                          /**< --display-name. */
  QString language;                             /**< --language. */
  QList<NetworkAddress> blockedAddresses;       /**< Every parsable --block-address, in order. */
  QStringList unparsableBlockedAddresses;       /**< Every --block-address value NetworkAddress could not parse, to warn about. */
  QString consoleName;                          /**< --console-name. */
  QString consolePasswordFile;                  /**< --console-password-file: the role file. */
  QString consoleMaxScope;                      /**< --console-max-scope, as written; validated by the bootstrap (read, user or admin). */
  QString consoleFileRoot;                      /**< --console-file-root, as written; validated and made canonical by the bootstrap. */
  QStringList consoleFlagsWithoutValue;         /**< A console flag with no value (`--console-max-scope` last, or before another `--` option): refused by the bootstrap, never read as absent. */
  QString secretFile;                           /**< --secret-file. */
  QString networkPasswordFile;                  /**< --network-password-file. */
  QString appVersion;                           /**< --app-version: this run announces it instead of the build's own; never stored. */
  QString rcFile;                               /**< --rc-file: this run's rc in place of the system's (development builds only, CoreBootstrap::rcFilePath()); null when not given, empty when given with no path. */
  bool rcFileWithoutValue = false;              /**< --rc-file given bare (`--rc-file /x.rc`): refused by the bootstrap, never read as absent (the system's policy in silence). */
  QString formFactor;                           /**< --form-factor: "phone", "tablet" or "desktop", the device the window lays out as (development builds only, CoreBootstrap::formFactorError()); null when not given. */
  bool formFactorWithoutValue = false;          /**< --form-factor given bare: refused by the bootstrap. */
  QString firewallFacts;                        /**< --firewall-facts: the firewall case every read answers with (PresetFirewallProbe; development builds only, CoreBootstrap::firewallFactsError()); null when not given. */
  bool firewallFactsWithoutValue = false;       /**< --firewall-facts given bare: refused by the bootstrap. */
  QString bluetooth;                            /**< --bluetooth: "on" or "off" in place of this system's answer (BluetoothTurnedOff; development builds only, CoreBootstrap::bluetoothError()); null when not given. */
  bool bluetoothWithoutValue = false;           /**< --bluetooth given bare: refused by the bootstrap. */
  bool startedAtLogin = false;                  /**< --started-at-login: the system's login entry started this run, so the window stays out of the way. */
  bool resetWindows = false;                    /**< --reset-windows: every window's saved place and size forgotten, here or by the instance already running. */
  bool hideMenuBar = false;                     /**< --hide-menu-bar: the window shows no menu bar (development builds only, CoreBootstrap::hideMenuBarError()); for the screenshots. */
  bool syntheticMicrophone = false;             /**< --synthetic-microphone: a synthetic microphone listed, voice notes recorded from its voice (development builds only, CoreBootstrap::syntheticMicrophoneError()); for the tests. */
  bool noMicrophone = false;                    /**< --no-microphone: the window lists no microphone (development builds only, CoreBootstrap::noMicrophoneError()); for the screenshots. */
  QStringList parameters;                       /**< Every --param={name}={value}, in order, as written; validated only when applied (Core::setNamedParameter()). */
  bool panicMode = false;                       /**< --panic-mode. */
  bool noGui = false;                           /**< --no-gui (desktop GUI executable only). */
  bool noDiscovery = false;                     /**< --no-discovery: never announce, never listen for announcements. */
  QString restoreBackup;                        /**< --restore-backup: the .beebackup restored at this start (BackupRestoreAtStart). */
  QString restoreBackupPasswordFile;            /**< --restore-backup-password-file: the backup's password, read once; the file is never touched. */
  bool restoreBackupWithoutValue = false;       /**< A restore flag given bare: refused by the bootstrap, never read as absent. */
  bool acceptNewKeys = false;                   /**< --accept-new-keys: the answer "Start with new keys" (MasterSecretStore::open()). */
  bool takeOverDataFolder = false;              /**< --take-over-data-folder: the answer "it is not open there" to another computer's lock (SingleInstanceGuard::tryAcquire()). */
  bool testPlugin = false;                      /**< --test-plugin: the in-process EchoTestPlugin is registered (a Debug build of the GUI executable only). */
  bool consoleDebug = false;                    /**< --console-debug: every console connection holds `debug`, no password (the harness's start). */
};

#endif // MM_COMMANDLINEARGUMENTS_H
