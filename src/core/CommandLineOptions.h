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

#ifndef MM_COMMANDLINEOPTIONS_H
#define MM_COMMANDLINEOPTIONS_H

#include "CommandLineArguments.h"

#include <QList>
#include <QString>
#include <QStringList>

/**
 * @namespace CommandLineOptions
 * @brief The table of BeeBEEP command-line flags, `--help`/`--version` handling, and parsing every flag's value into CommandLineArguments.
 *
 * **Deliberately in core**: every executable (the GUI `beebeep`, the
 * headless `beebeep-relay`) accepts the same flags and must agree on them
 * by name. The raw-argv functions run before any `Q*Application` exists
 * (a help request must exit before a QPA platform plugin is loaded or any
 * service is started); parse() runs on `QCoreApplication::arguments()`.
 */
namespace CommandLineOptions
{

/** @brief One flag's own name and one-line description, as shown by printUsage(). */
struct Option
{
  QString flag;
  QString description;
};

/** @brief Every command-line flag, in the order printUsage() shows them. */
const QList<Option>& all();

/** @brief Scans raw argv for "--help" or "-h". Plain argv scanning: nothing Qt-side exists yet. */
[[nodiscard]] bool helpRequested( int argc, char* argv[] );

/** @brief Scans raw argv for "--version". */
[[nodiscard]] bool versionRequested( int argc, char* argv[] );

/** @brief Scans raw argv for an exact bare flag, e.g. "--no-gui". */
[[nodiscard]] bool rawFlagPresent( int argc, char* argv[], const char* flag );

/**
 * @brief Returns the value of the first raw argv "--name=value" whose prefix is prefix, or a null QString.
 *
 * For the flags that must be known before the application object exists
 * (--data-folder decides where the settings file is opened).
 */
[[nodiscard]] QString rawArgumentValue( int argc, char* argv[], const char* prefix );

/** @brief The `--data-folder=` prefix, for rawArgumentValue(). */
[[nodiscard]] const char* dataFolderPrefix() noexcept;

/** @brief The `--rc-file=` prefix, for rawArgumentValue(): the rc is read before the application object exists (its DataFolder). */
[[nodiscard]] const char* rcFilePrefix() noexcept;

/** @brief --form-factor's words, in FormFactor::Kind's order: "phone", "tablet", "desktop" -- the one list the bootstrap checks and the UI maps. */
[[nodiscard]] const QStringList& formFactorWords();

/**
 * @brief Every single-valued "--name=value" flag given more than once in arguments, by its name ("--console-max-scope"), in the table's order.
 *
 * **A repeat is refused, never resolved to one of its values** (the
 * console's rule, for every flag):
 * `--console-max-scope=read --console-max-scope=admin` would otherwise run
 * at whichever a wrapper script happened to write first. The repeatable
 * flags (--param, --block-address) are not single-valued, and a bare flag
 * (--no-gui) given twice says the same thing twice: neither is counted.
 */
[[nodiscard]] QStringList repeatedFlags( const QStringList& arguments );

/**
 * @brief arguments with every value flag written apart ("--data-folder", "/srv/anna") joined as "--data-folder=/srv/anna".
 *
 * **Deliberately both forms, never one ignored**: written apart the flag
 * used to read as unknown and the start went on without it -- a typo in a
 * shortcut started on the default profile. The next argument is the value
 * unless it begins with "--": then the flag is left bare, and its own
 * check refuses it as missing its value. Every reader goes through it:
 * rawArgumentValue(), repeatedFlags(), parse(), unknownOptions().
 */
[[nodiscard]] QStringList normalized( const QStringList& arguments );

/**
 * @brief arguments (normalized()) without the answers of one start: the restore's two options, in either form or bare, --accept-new-keys and --started-at-login -- what any start again starts with.
 *
 * **Deliberately both forms and the bare flag**: a restore must never relaunch into itself, nor a "Start with new keys"
 * given for one start answer for the next. **--started-at-login too**: every start again follows a person's action (a
 * restore, a separate identity), so its window shows, whoever started the run before it.
 */
[[nodiscard]] QStringList withoutOneStartAnswers( const QStringList& arguments );

/**
 * @brief The answers of one start that restore backup_file: what a window's "Restore from a backup file..." starts BeeBEEP again with, after the arguments any start again keeps (withoutOneStartAnswers()).
 *
 * "--restore-backup=<backup_file>" as one argument, whatever spaces the path holds, then "--accept-new-keys" when
 * accept_new_keys: the screen that says this computer lacks the key of its data has no store to restore into.
 */
[[nodiscard]] QStringList restoreAnswers( const QString& backup_file, bool accept_new_keys );

/**
 * @brief Every "--" argument in arguments that is neither one of ours nor one of Qt's own, in order: a start refuses them.
 *
 * Qt's own (QGuiApplication takes "--platform", "--style", "--qmljsdebugger=..."
 * as it takes them with one dash) pass; a single-dash argument is never
 * judged -- the system's own (macOS's -psn_ and -NS..., Windows' -Embedding),
 * Qt's, a value. arguments[0] is the program.
 */
[[nodiscard]] QStringList unknownOptions( const QStringList& arguments );

/**
 * @brief Reads every "--name=value" flag's value from arguments (a single-valued flag's only occurrence, see repeatedFlags(); every --param and --block-address).
 * @param arguments The process arguments, e.g. QCoreApplication::arguments(); unknown entries are ignored.
 */
[[nodiscard]] CommandLineArguments parse( const QStringList& arguments );

/** @brief Prints every option from all() to stdout, under a usage line naming executable_name. Called before logging is installed, so plain std::cout. */
void printUsage( const QString& executable_name );

/**
 * @brief The `--version` line: executable name, application version, the network format version and the commit.
 *
 * The network format version (Message's leading byte, 100 on) says which
 * frame fields a build writes; any build from 100 on reads any other's
 * frames, the fields it knows, so an admin comparing two nodes sees it
 * next to the release. The commit, its first seven characters and "+dirty"
 * for a build from uncommitted changes, answers "which build are you on" in
 * a support mail.
 * @param executable_name The program's name as the line shows it (beebeep, beebeep-relay).
 * @param application_version The release (Version.txt with the build number).
 * @param commit_hash The build's CommitStamp (passed down by main()): shown shortened, "+dirty" kept.
 */
[[nodiscard]] QString versionText( const QString& executable_name, const QString& application_version, const QString& commit_hash );

} // namespace CommandLineOptions

#endif // MM_COMMANDLINEOPTIONS_H
