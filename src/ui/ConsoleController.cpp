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

#include "ConsoleController.h"
#include "ConsolePasswordFile.h"
#include "ConsoleScopeWords.h"
#include "ConsoleServerConfig.h"
#include "CoreClient.h"
#include "Log.h"

#include <QDir>
#include <QRandomGenerator>

#include <algorithm>
#include <cstring>

namespace
{

constexpr int c_socketNameLetters = 8;

/** @brief One character of alphabet, uniformly, from the system's CSPRNG. */
QChar randomCharacter( const char* alphabet )
{
  const int size = static_cast<int>( std::strlen( alphabet ) );
  return QLatin1Char( alphabet[ QRandomGenerator::system()->bounded( size ) ] );
}

} // anonymous namespace

ConsoleController::ConsoleController( CoreClient& core_client, QObject* parent )
  : QObject( parent ),
    m_coreClient( core_client )
{
  setObjectName( QStringLiteral( "ConsoleController" ) );
  connect( &m_coreClient, &CoreClient::consoleFactsChanged, this, &ConsoleController::onConsoleFactsChanged );
  onConsoleFactsChanged();
  refreshFolder();
}

ConsoleController::~ConsoleController()
{
  // The console itself outlives this controller (Main.cpp builds it after
  // CoreServices): it ends with CoreServices, whose farewell says quitting.
  forgetPassword();
}

bool ConsoleController::isAvailable() const noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return false;
#else
  return true;
#endif
}

bool ConsoleController::isOn() const noexcept
{
  return facts().on;
}

bool ConsoleController::isStartedFromCommandLine() const noexcept
{
  return isOn() && !m_ownConsole;
}

QString ConsoleController::commandLineDescription() const
{
  if( !isStartedFromCommandLine() )
    return QString();

  // What a program can really reach, the cap and the roles together: a note shown must be true.
  const ConsoleFacts& console = facts();
  if( console.debug )
    return tr( "Development mode: any program on this computer may do anything, with no password." );
  const ConsoleScope reachable = console.reachableScope;
  if( !console.hasPasswords )
    return reachable >= ConsoleScope::User ? tr( "Started from the command line. No password: any program of yours on this computer may act as you." )
                                           : tr( "Started from the command line. No password: any program of yours on this computer may look at your chats and contacts." );
  if( reachable < ConsoleScope::Admin )
    //: %1 is the name of the strongest right a program can have ('Look only' or 'Act as you'); the sentence is a fragment.
    return tr( "Started from the command line, with passwords, at most: %1." ).arg( reachable >= ConsoleScope::User ? tr( "Act as you" ) : tr( "Look only" ) );
  return tr( "Started from the command line, with passwords." );
}

QString ConsoleController::commandLineFiles() const
{
  if( !isStartedFromCommandLine() )
    return QString();

  // Every sentence here is true of this start: below admin a path must
  // lie inside the root.
  const ConsoleFacts& console = facts();
  if( console.debug )
    return QString();
  const bool admin_reachable = console.reachableScope >= ConsoleScope::Admin;
  if( console.fileRootFolder.isEmpty() )
    return admin_reachable
      ? tr( "Files: only with the administrator's password." )
      //: 'It' is the program connected through the console.
      : tr( "It cannot name files on this computer." );
  const QString folder = console.fileRootFolder;
  return admin_reachable ? tr( "Files: only inside %1, anywhere with the administrator's password." ).arg( folder )
                         : tr( "Files: only inside %1." ).arg( folder );
}

bool ConsoleController::isCommandLineDebug() const noexcept
{
  return isStartedFromCommandLine() && facts().debug;
}

QString ConsoleController::scope() const
{
  return ConsoleScopeWords::scopeWord( m_scope );
}

void ConsoleController::setScope( const QString& scope_word )
{
  ConsoleScope scope = ConsoleScope::None;
  if( !ConsoleScopeWords::scopeFromWord( scope_word, &scope ) || ( scope != ConsoleScope::Read && scope != ConsoleScope::User ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refuses the scope" << scope_word << "-- only read or user";
    return;
  }
  if( isOn() || m_starting || scope == m_scope )
    return;

  m_scope = scope;
  emit scopeChanged();
}

QString ConsoleController::address() const
{
  return facts().address;
}

int ConsoleController::connectedCount() const noexcept
{
  return m_connectedCount;
}

bool ConsoleController::programMayAct() const noexcept
{
  return m_programMayAct;
}

QString ConsoleController::bannerText() const
{
  if( m_connectedCount == 0 )
    return QString();
  return m_programMayAct ? tr( "A program is controlling BeeBEEP" ) : tr( "A program is watching BeeBEEP" );
}

bool ConsoleController::switchOn()
{
  if( !isAvailable() || isOn() || m_starting )
    return false;

  const QString password = generatePassword();
  QString error;
  ConsoleServerConfig config;
  config.passwords = ConsolePasswordFile::parse( QStringLiteral( "%1:%2" ).arg( ConsoleScopeWords::scopeWord( m_scope ), password ).toUtf8(), &error );
  config.maxScope = m_scope;
  if( config.passwords.isEmpty() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not build its role file:" << error; // never the password
    m_lastError = error;
    emit stateChanged();
    return false;
  }

  // Set before the answer: the facts that say the console runs come first.
  m_ownConsole = true;
  m_starting = true;
  m_password = password;
  m_lastError.clear();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "asks for the console at" << ConsoleScopeWords::scopeWord( m_scope );
  m_coreClient.askStartConsole( generateSocketName(), config, this, [ this ]( const QString& start_error )
  {
    m_starting = false;
    if( !start_error.isEmpty() )
    {
      qCWarning( lcUi ) << qPrintable( objectName() ) << "could not switch the console on:" << start_error;
      m_ownConsole = false;
      forgetPassword();
      m_lastError = start_error;
    }
    else
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "switched the console on at" << ConsoleScopeWords::scopeWord( m_scope );
    }
    refreshFolder(); // what the start has just judged: a folder gone bad since it was chosen gave no root
    emit stateChanged();
  } );
  emit stateChanged();
  return true;
}

void ConsoleController::switchOff()
{
  if( !m_ownConsole )
    return;

  qCDebug( lcUi ) << qPrintable( objectName() ) << "switches the console off";
  m_ownConsole = false;
  forgetPassword();
  m_coreClient.stopConsole(); // the facts that follow notify
  emit stateChanged();
}

QString ConsoleController::folder() const
{
  return QDir::toNativeSeparators( m_folderState.folder );
}

QUrl ConsoleController::folderUrl() const
{
  return m_folderState.folder.isEmpty() ? QUrl() : QUrl::fromLocalFile( m_folderState.folder );
}

QString ConsoleController::folderRefusal() const
{
  const QString folder = QDir::toNativeSeparators( m_folderState.refusedFolder );
  switch( m_folderState.refusal )
  {
  case ConsoleFileRootRefusal::None:
    break;
  case ConsoleFileRootRefusal::NotAbsolute:
    //: The Console page, under "Folder for files": %1 is a folder's path, refused because it is not a full one.
    return tr( "%1: not a full path." ).arg( folder );
  case ConsoleFileRootRefusal::Missing:
    //: The Console page, under "Folder for files": %1 is a folder's path.
    return tr( "%1: this folder does not exist." ).arg( folder );
  case ConsoleFileRootRefusal::NotAFolder:
    //: The Console page, under "Folder for files": %1 is the path of something that is not a folder.
    return tr( "%1: this is not a folder." ).arg( folder );
  case ConsoleFileRootRefusal::NotReadable:
    //: The Console page, under "Folder for files": %1 is a folder's path.
    return tr( "%1: BeeBEEP cannot read this folder." ).arg( folder );
  case ConsoleFileRootRefusal::HoldsDataFolder:
    //: The Console page, under "Folder for files": %1 is a folder that is, or contains, BeeBEEP's data folder.
    return tr( "%1: it holds BeeBEEP's data, and a program could send your database and your keys. Choose another folder." ).arg( folder );
  case ConsoleFileRootRefusal::HoldsSecretFile:
    //: The Console page, under "Folder for files": %1 is a folder that contains a file of BeeBEEP's secrets.
    return tr( "%1: it holds a secret file of BeeBEEP's, and a program could send it. Choose another folder." ).arg( folder );
  }
  return QString();
}

void ConsoleController::chooseFolder( const QUrl& folder_url )
{
  if( isOn() || m_starting || !folder_url.isLocalFile() )
    return;
  m_coreClient.askChooseConsoleFolder( folder_url.toLocalFile(), this, [ this ]( const ConsoleFolderState& folder_state ) { applyFolderState( folder_state ); } );
}

void ConsoleController::forgetFolder()
{
  if( isOn() || m_starting )
    return;
  m_coreClient.askForgetConsoleFolder( this, [ this ]( const ConsoleFolderState& folder_state ) { applyFolderState( folder_state ); } );
}

void ConsoleController::refreshFolder()
{
  m_coreClient.askConsoleFolder( this, [ this ]( const ConsoleFolderState& folder_state ) { applyFolderState( folder_state ); } );
}

void ConsoleController::applyFolderState( const ConsoleFolderState& folder_state )
{
  m_folderState = folder_state;
  emit folderChanged();
}

QString ConsoleController::generatePassword()
{
  QString password;
  for( int group = 0; group < c_passwordGroups; ++group )
  {
    if( group > 0 )
      password += QLatin1Char( '-' );
    for( int i = 0; i < c_passwordGroupLength; ++i )
      password += randomCharacter( c_passwordAlphabet );
  }
  return password;
}

QString ConsoleController::generateSocketName()
{
  QString name = QStringLiteral( "gui-" );
  for( int i = 0; i < c_socketNameLetters; ++i )
    name += randomCharacter( "abcdefghijklmnopqrstuvwxyz" );
  return name;
}

void ConsoleController::onConsoleFactsChanged()
{
  const ConsoleFacts& console = facts();
  if( m_wasOn && !console.on && m_ownConsole && !m_starting )
  {
    // Stopped by someone else than switchOff(): nothing of it is kept.
    m_ownConsole = false;
    forgetPassword();
  }
  m_wasOn = console.on;

  emit stateChanged();
  updateConnections( console.connectedCount, console.highestConnectedScope >= ConsoleScope::User );
}

const ConsoleFacts& ConsoleController::facts() const noexcept
{
  return m_coreClient.state().app().console();
}

void ConsoleController::updateConnections( int count, bool may_act )
{
  const QString previous_banner_text = bannerText();
  const bool count_changed = count != m_connectedCount;
  const bool may_act_changed = may_act != m_programMayAct;
  m_connectedCount = count;
  m_programMayAct = may_act;
  if( count_changed )
    emit connectedCountChanged();
  if( may_act_changed )
    emit programMayActChanged();
  if( bannerText() != previous_banner_text )
    emit bannerTextChanged();
}

void ConsoleController::forgetPassword()
{
  m_password.fill( QLatin1Char( '\0' ) );
  m_password.clear();
}
