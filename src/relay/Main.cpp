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

#include "BrokenPipeSignal.h"
#include "CommitStamp.h"
#include "CoreBootstrap.h"
#include "LocalIdentity.h"
#include "Log.h"
#include "TextRules.h"
#include "Version.h"

#include <QCoreApplication>
#include <QHostInfo>
#include <QString>

#include <optional>

namespace
{

const QString c_executableName = QStringLiteral( "beebeep-relay" );
const QString c_applicationName = QStringLiteral( "BeeBEEP-Relay" );

/**
 * @brief The name this node announces itself with until someone sets one: the host name, or "BeeBEEP Relay".
 *
 * A relay is recognized by the machine it runs on, not by a person, and the
 * OS account name `beebeep` itself would suggest says nothing useful on a
 * server. Only a default: a name set later through the console is persisted
 * and wins (see CoreBootstrap::setDefaultDisplayName()).
 */
QString defaultDisplayName()
{
  const QString host_name = TextRules::cleanName( QHostInfo::localHostName() );
  return host_name.isEmpty() ? QStringLiteral( "BeeBEEP Relay" ) : host_name;
}

} // anonymous namespace

/**
 * @brief The headless BeeBEEP node: the same backend as the GUI, on a plain QCoreApplication.
 *
 * **Deliberately no QPA plugin, no QML, no window**: it links only the core
 * library, so it runs on a server with no display at all. Its first use case
 * is a relay that starts without any GUI; everything it does beyond
 * routing -- its own identity, profile, contacts -- is the ordinary node
 * behavior, driven through the console (`--console-name`) when an admin
 * needs to.
 *
 * **Its own identity and its own data folder**, both distinct from the GUI's
 * on the same machine and OS account: a relay derives its uuid through
 * LocalIdentity::deriveRelayFromAccountAndDomain() (stored once, like the
 * GUI's), and the application name
 * "BeeBEEP-Relay" gives it its own platform default data folder, which is
 * also what SingleInstanceGuard keys on -- otherwise the two would fight
 * over one beebeep.db and look like one peer to everyone else.
 */
int main( int argc, char* argv[] )
{
  BrokenPipeSignal::ignore(); // before any log line: a standard error nobody reads any more must not end the relay
  const QString commit_stamp = CommitStamp::of( QStringLiteral( BEEBEEP_GIT_COMMIT ), BEEBEEP_GIT_DIRTY != 0 ); // the one stamp every line naming this build shows
  if( const std::optional<int> exit_code = CoreBootstrap::handleImmediateOptions( argc, argv, c_executableName, QStringLiteral( BEEBEEP_VERSION_STRING ),
                                                                                          commit_stamp ) )
    return *exit_code;

  const std::optional<QString> data_folder = CoreBootstrap::resolveDataFolder( argc, argv, c_executableName );
  if( !data_folder )
    return 1;

  QCoreApplication app( argc, argv );

  // headless: no first-run screen to confirm anything, and a duplicate
  // launch is an error rather than a request to raise a window.
  CoreBootstrap bootstrap( c_applicationName, QStringLiteral( BEEBEEP_VERSION_STRING ), *data_folder, true, BEEBEEP_BUILD_EPOCH_SECS );
  bootstrap.setCommitHash( commit_stamp );
  bootstrap.setIdentityDerivation( &LocalIdentity::deriveRelayFromAccountAndDomain );
  bootstrap.setDefaultDisplayName( defaultDisplayName() );
  bootstrap.setNodeClass( NodeClass::Relay );

  if( const std::optional<int> exit_code = bootstrap.start() )
    return *exit_code;

  qCDebug( lcApp ) << "BeeBEEP relay node running -- no display, no QML; drive it with --console-name";
  return bootstrap.exec();
}
