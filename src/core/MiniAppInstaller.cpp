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


#include "MiniAppInstaller.h"
#include "Log.h"
#include "LogText.h"
#include "PluginHost.h"
#include "PluginId.h"
#include "PluginLoader.h"
#include "PluginManifestFile.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QUuid>
#include <QtConcurrent/QtConcurrentRun>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

#include <cerrno>

namespace
{
/** The installer's own folders beside the games: a dot first, so that no loader ever takes one for a plugin. */
constexpr const char* c_installingPrefix = ".installing-";
constexpr const char* c_replacedPrefix = ".replaced-";
constexpr const char* c_removingPrefix = ".removing-";

/** @brief Forgets the last error, before a call whose failure lastSystemError() will read. */
void clearSystemError()
{
  errno = 0;
#ifdef Q_OS_WIN
  SetLastError( ERROR_SUCCESS );
#endif
}

/**
 * @brief The system's own words for the last failure, with its number: errno, or on Windows GetLastError().
 *
 * **Deliberately per platform**: QDir's mkpath() and rename() call Win32 on Windows, which leaves errno alone -- a
 * refused move logged "The operation completed successfully" there.
 */
QString lastSystemError()
{
#ifdef Q_OS_WIN
  const DWORD error = GetLastError();
  return QStringLiteral( "%1 (Windows error %2)" ).arg( qt_error_string( static_cast<int>( error ) ) ).arg( error );
#else
  const int error = errno;
  return QStringLiteral( "%1 (errno %2)" ).arg( qt_error_string( error ) ).arg( error );
#endif
}

/** mkpath() of folder, saying where and why when it fails: QDir itself keeps no error. */
bool makeFolder( const QString& folder )
{
  clearSystemError();
  if( QDir().mkpath( folder ) )
    return true;
  qCWarning( lcPlugins ) << "MiniAppInstaller cannot make the folder" << LogText::ownPath( folder ) << "--" << qPrintable( lastSystemError() );
  return false;
}

/** rename() of from to to, saying both and why when it fails. */
bool moveFolder( const QString& from, const QString& to )
{
  clearSystemError();
  if( QDir().rename( from, to ) )
    return true;
  qCWarning( lcPlugins ) << "MiniAppInstaller cannot move" << LogText::ownPath( from ) << "to" << LogText::ownPath( to ) << "--" << qPrintable( lastSystemError() );
  return false;
}

/**
 * The installer's words for an emoji or sticker pack, the twins of a Mini
 * App's, and its refusals of a pack too large or a disk too full: worded
 * and translated before the code that says them, so every language has
 * them on the day it lands. **Deliberately unused until then**; each moves
 * to where it is said.
 */
[[maybe_unused]] constexpr const char* c_packWords[] = {
  //: A pack: emoji animations or stickers to install in BeeBEEP.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "This pack is too big to install." ),
  //: %1 the reader's own detail, never translated.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "This is not a pack BeeBEEP can install: %1." ),
  //: %1 the parser's detail, never translated.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "This pack cannot be installed: its description is not valid (%1)." ),
  //: %1 the pack's name.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: it holds files a pack may not carry." ),
  //: %1 the pack's name.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: emoji and sticker packs are switched off here." ),
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "Something else is being installed: try again once it is done." ),
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "This pack is not installed." ),
  //: %1 the pack's name: on screen a pack is removed, a Mini App uninstalled.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 removed." ),
  //: %1 the pack's name.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 could not be removed: this device does not let BeeBEEP remove its folder." ),
  //: %1 the name of a Mini App or pack, %2 a size, e.g. "68 MB".
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: it needs %2 of free space." ),
  //: %1 the name of a Mini App or pack.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: it is larger than BeeBEEP allows." )
};

/**
 * The installer's words for a style (colors, corners and a chat background
 * installed as data), the twins of a pack's: worded and translated before the
 * code that says them. **Deliberately unused until then**; each moves to where
 * it is said.
 */
[[maybe_unused]] constexpr const char* c_styleWords[] = {
  //: A style's colors refused: %1 the style's name, %2 the reader's detail, never translated.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: its colors are not valid (%2)." ),
  //: A style's background picture refused (too large, animated, unreadable): %1 the style's name, %2 the detail, never translated.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: its background picture is not valid (%2)." ),
  //: A style refused for too little contrast between some text and its background: %1 the style's name.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: some of its text would be hard to read." ),
  //: The administrator turned off everything installed from outside but Mini Apps: %1 the style's name.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: styles are switched off here." ),
  //: A style over its size limit.
  QT_TRANSLATE_NOOP( "MiniAppInstaller", "This style is too big to install." )
};

} // anonymous namespace

MiniAppInstaller::MiniAppInstaller( PluginLoader& loader, PluginHost& host, const QString& data_plugins_folder, const QString& language, QObject* parent )
  : QObject( parent ),
    m_loader( loader ),
    m_host( host ),
    m_dataPluginsFolder( data_plugins_folder ),
    m_language( language )
{
  setObjectName( QStringLiteral( "MiniAppInstaller" ) );
  connect( &m_checking, &QFutureWatcher<Checked>::finished, this, &MiniAppInstaller::onChecked );
  connect( &m_writing, &QFutureWatcher<bool>::finished, this, &MiniAppInstaller::onWritten );
  m_host.setInstallFolder( m_dataPluginsFolder ); // what was put there from a file, and may be uninstalled
  removeLeftovers();
}

void MiniAppInstaller::removeLeftovers() const
{
  const QDir root( m_dataPluginsFolder );
  if( !root.exists() )
    return;
  // Literal prefixes, real folders only (never a link: removing through one would empty what it points at), each by its full path.
  const QDir::Filters filters = QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks;
  for( const QString& name : root.entryList( { QStringLiteral( "%1*" ).arg( QLatin1String( c_replacedPrefix ) ) }, filters, QDir::Name ) )
  {
    const QString aside = root.filePath( name );
    QFile manifest_file( QDir( aside ).filePath( PluginManifestFile::c_fileName ) );
    const MiniAppManifest manifest = manifest_file.open( QIODevice::ReadOnly ) ? MiniAppManifest::fromJson( manifest_file.readAll() ) : MiniAppManifest();
    manifest_file.close();
    // The crash came between the two renames: the older copy is the game, and goes back to its place (its id is a folder name, checked).
    const QString place = manifest.isValid() ? root.filePath( manifest.id() ) : QString();
    if( !place.isEmpty() && !QFileInfo::exists( place ) && QDir().rename( aside, place ) )
    {
      qCWarning( lcPlugins ) << qPrintable( objectName() ) << "put back" << qPrintable( manifest.id() ) << "from" << LogText::ownPath( aside ) << "-- an install was interrupted";
      continue;
    }
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "removing the leftover" << LogText::ownPath( aside );
    QDir( aside ).removeRecursively();
  }
  // An uninstall that was interrupted: never put back, it was being removed.
  for( const QString& name : root.entryList( { QStringLiteral( "%1*" ).arg( QLatin1String( c_installingPrefix ) ), QStringLiteral( "%1*" ).arg( QLatin1String( c_removingPrefix ) ) }, filters, QDir::Name ) )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "removing the leftover" << LogText::ownPath( root.filePath( name ) );
    QDir( root.filePath( name ) ).removeRecursively();
  }
}

MiniAppInstaller::Result MiniAppInstaller::refusal( const TranslatableText& message, const QString& plugin_id )
{
  Result result;
  result.status = Status::Refused;
  result.pluginId = plugin_id;
  result.message = message;
  return result;
}

MiniAppInstaller::Checks MiniAppInstaller::checks() const
{
  return { static_cast<qint64>( m_host.config().bundleMaxBytes ), m_loader.policy(), m_loader.signingPublicKey(), m_language };
}

MiniAppInstaller::Checked MiniAppInstaller::readAndCheck( const QString& file_name, const Checks& checks )
{
  Checked checked;
  QFile source( file_name );
  if( !source.open( QIODevice::ReadOnly ) )
  {
    checked.result = refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "This file cannot be read." ) ) );
    return checked;
  }
  // The framing is bounded by the host's own limit: a file far over it is no Mini App and is never read whole.
  if( source.size() > checks.maxBytes + 4 * 1024 * 1024 )
  {
    checked.result = refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "This file is too big to be a Mini App." ) ) );
    return checked;
  }
  return check( source.readAll(), checks );
}

MiniAppInstaller::Checked MiniAppInstaller::check( const QByteArray& archive_bytes, const Checks& checks )
{
  Checked checked;
  QString error;
  checked.content = MiniAppArchive::unpack( archive_bytes, checks.maxBytes, &error );
  if( !checked.content )
  {
    checked.result = refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "This is not a Mini App BeeBEEP can install: %1." ), { error } ) );
    return checked;
  }

  checked.manifest = MiniAppManifest::fromJson( checked.content->manifest, &error );
  const MiniAppManifest& manifest = checked.manifest;
  if( !manifest.isValid() )
  {
    checked.result = refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "This Mini App cannot be installed: its description is not valid (%1)." ), { error } ) );
    return checked;
  }
  Result& result = checked.result;
  result.pluginId = manifest.id();
  result.name = manifest.nameFor( checks.language );
  result.version = manifest.version();
  const auto refuse = [ &checked ]( const TranslatableText& message ) -> Checked
  {
    Result named = refusal( message, checked.result.pluginId );
    named.name = checked.result.name;
    named.version = checked.result.version;
    checked.result = named;
    return checked;
  };
  // The catalogue lists, the bundle proves: a signed bundle other than the one its entry names never goes further.
  if( !checks.expectedId.isEmpty() && ( manifest.id() != checks.expectedId || manifest.version() != checks.expectedVersion ) )
    return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 was not installed: what was downloaded is not the file the catalogue lists. Try again later." ), { result.name } ) );

  if( !manifest.isSdkSupported() )
    return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 needs a newer BeeBEEP: update BeeBEEP to use it." ), { result.name } ) );
  if( !checks.policy.enabled || !checks.policy.allows( manifest.category() ) )
    return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: Mini Apps of its kind are switched off here." ), { result.name } ) );
  // AllowUnsigned never covers BeeBEEP's own prefix: only BeeBEEP's key signs a net.beebeep. Mini App.
  if( ( !checks.policy.allowUnsigned || PluginId::isReserved( manifest.id() ) )
      && !PluginLoader::isManifestSignatureValid( checks.signingPublicKey, checked.content->manifest, checked.content->signature ) )
    return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: it is not signed with BeeBEEP's key." ), { result.name } ) );

  // What is listed and what is in the file are one and the same, byte for byte.
  QHash<QString, const QByteArray*> by_path;
  for( const auto& entry : checked.content->files )
    by_path.insert( entry.first, &entry.second );
  if( by_path.size() != manifest.files().size() )
    return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: the file does not hold exactly what its description lists." ), { result.name } ) );
  for( auto it = manifest.files().constBegin(); it != manifest.files().constEnd(); ++it )
  {
    const QByteArray* bytes = by_path.value( it.key(), nullptr );
    if( bytes == nullptr || QCryptographicHash::hash( *bytes, QCryptographicHash::Sha256 ) != it.value() )
      return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: %2 is missing or was changed." ), { result.name, it.key() } ) );
  }
  checked.passed = true;
  return checked;
}

std::optional<MiniAppInstaller::Result> MiniAppInstaller::checkWhatIsHere( const Checked& checked, bool* replaces ) const
{
  const MiniAppManifest& manifest = checked.manifest;
  Result result = checked.result;
  const auto refuse = [ &result ]( const TranslatableText& message )
  {
    result.status = Status::Refused;
    result.message = message;
    return result;
  };
  // The version rule, before anything is written: this one or a newer one is here already -- turned off or not.
  const PluginInterface* loaded = m_host.findRegisteredPlugin( manifest.id() );
  *replaces = loaded != nullptr;
  if( loaded == nullptr )
    return std::nullopt;
  const quint32 here = m_loader.loadedBundleVersion( manifest.id() );
  if( here == 0 )
    return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: another Mini App of the same name is already part of BeeBEEP." ), { result.name } ) );
  if( here >= manifest.version() )
  {
    result.status = Status::AlreadyHave;
    result.message = TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 is already installed." ), { result.name } );
    return result;
  }
  // A live game is played now, by people at the table together: its pages would be met by a newer copy's mid-match. A correspondence
  // game, and any game put aside, never blocks -- it lasts weeks, and its next session opens on the new files (the replacement is in
  // place: no session of the older copy ends).
  for( const PluginSession& session : m_host.sessions() )
  {
    if( session.pluginId != manifest.id() || ( session.state != PluginSessionState::Inviting && session.state != PluginSessionState::Active ) )
      continue;
    if( loaded->manifest().mode( session.modeId ).pace != PluginMode::Pace::Correspondence )
      return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 is in use: end its session first, then install the new version." ), { result.name } ) );
  }
  return std::nullopt;
}

std::optional<MiniAppInstaller::Result> MiniAppInstaller::prepare( const Checked& checked, QString* staging ) const
{
  if( !checked.passed )
    return checked.result;
  bool replaces = false;
  if( std::optional<Result> stop = checkWhatIsHere( checked, &replaces ) )
    return stop;
  if( !makeFolder( m_dataPluginsFolder ) )
  {
    Result result = checked.result;
    result.status = Status::Refused;
    result.message = TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: the folder %2 cannot be written." ), { result.name, m_dataPluginsFolder } );
    return result;
  }
  *staging = QDir( m_dataPluginsFolder ).filePath( QLatin1String( c_installingPrefix ) + QUuid::createUuid().toString( QUuid::Id128 ).left( 12 ) );
  return std::nullopt;
}

bool MiniAppInstaller::writeStaging( const MiniAppArchive::Content& content, const QString& staging )
{
  const auto write = [ &staging ]( const QString& relative, const QByteArray& bytes ) -> bool
  {
    const QString target = QDir( staging ).filePath( relative );
    if( !makeFolder( QFileInfo( target ).absolutePath() ) )
      return false;
    QSaveFile file( target );
    const char* step = !file.open( QIODevice::WriteOnly ) ? "open" : file.write( bytes ) != bytes.size() ? "write" : !file.commit() ? "commit" : nullptr;
    if( !step )
      return true;
    qCWarning( lcPlugins ) << "MiniAppInstaller cannot" << step << LogText::ownPath( target ) << "--" << qPrintable( file.errorString() );
    return false;
  };
  if( !write( PluginManifestFile::c_fileName, content.manifest ) )
    return false;
  if( !content.signature.isEmpty() && !write( PluginManifestFile::c_fileName + QStringLiteral( ".sig" ), content.signature ) )
    return false;
  for( const auto& entry : content.files )
  {
    if( !write( entry.first, entry.second ) )
      return false;
  }
  return true;
}

MiniAppInstaller::Result MiniAppInstaller::putInPlace( const Checked& checked, const QString& staging )
{
  const MiniAppManifest& manifest = checked.manifest;
  Result result = checked.result;
  const auto discard_staging = [ &staging ]() { QDir( staging ).removeRecursively(); };
  const auto refuse = [ &result, &discard_staging ]( const TranslatableText& message )
  {
    discard_staging();
    result.status = Status::Refused;
    result.message = message;
    return result;
  };
  // The rules again: while the files were written, a live game may have started, or another copy come in.
  bool replaces = false;
  if( std::optional<Result> stop = checkWhatIsHere( checked, &replaces ) )
  {
    discard_staging();
    return *stop;
  }

  // Staged beside the target and moved into place, the older copy aside first: a crash leaves a whole bundle or none.
  const QDir root( m_dataPluginsFolder );
  const QString target = root.filePath( manifest.id() );
  QString aside;
  if( QFileInfo::exists( target ) )
  {
    aside = root.filePath( QLatin1String( c_replacedPrefix ) + QFileInfo( staging ).fileName().mid( static_cast<int>( qstrlen( c_installingPrefix ) ) ) );
    if( !moveFolder( target, aside ) )
      return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: the older copy cannot be replaced." ), { result.name } ) );
  }
  if( !moveFolder( staging, target ) )
  {
    if( !aside.isEmpty() )
      QDir().rename( aside, target ); // put the older copy back
    return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: the files could not be put in place." ), { result.name } ) );
  }

  if( !m_loader.registerBundleFolder( target ) )
  {
    // Not registered (a copy of the same id in another root wins, or the host refused): what was put in place stays out of the way.
    QDir( target ).removeRecursively();
    if( !aside.isEmpty() )
      QDir().rename( aside, target );
    result.status = Status::Refused;
    result.message = TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 was not installed: BeeBEEP could not use it." ), { result.name } );
    return result;
  }
  if( !aside.isEmpty() )
    QDir( aside ).removeRecursively();
  result.status = replaces ? Status::Replaced : Status::Installed;
  result.message = result.status == Status::Installed ? TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 is installed." ), { result.name } ) : TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 is now at its newest version." ), { result.name } );
  return result;
}

MiniAppInstaller::Result MiniAppInstaller::finish( const Result& result )
{
  m_isInstalling = false;
  m_checked = Checked();
  m_staging.clear();
  // **Installing turns it on**: a person who chose the file wants it, even one they had turned off (the same version included).
  if( result.status != Status::Refused && !result.pluginId.isEmpty() && m_host.setPluginTurnedOff( result.pluginId, false ) )
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "turned" << qPrintable( result.pluginId ) << "on again by installing it";
  // And the games with it, where they are all off: who installs a game wants to play.
  if( result.status != Status::Refused )
  {
    const PluginInterface* plugin = m_host.findRegisteredPlugin( result.pluginId );
    if( plugin != nullptr && plugin->manifest().category == PluginManifest::Category::Game && m_host.setGamesTurnedOff( false ) )
      qCDebug( lcPlugins ) << qPrintable( objectName() ) << "turned the games on by installing" << qPrintable( result.pluginId );
  }
  if( result.status == Status::Refused )
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "refused a bundle:" << qPrintable( result.message.english() );
  else
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << ( result.status == Status::AlreadyHave ? "already has" : "installed" ) << "bundle"
                         << qPrintable( result.pluginId ) << "version" << result.version << "in" << m_elapsed.elapsed() << "ms";
  return result;
}

MiniAppInstaller::Result MiniAppInstaller::install( const QByteArray& archive_bytes )
{
  if( m_isInstalling )
    return refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "Another Mini App is being installed: try again once it is done." ) ) );
  m_isInstalling = true;
  m_elapsed.start();
  removeLeftovers();
  const Checked checked = check( archive_bytes, checks() );
  QString staging;
  if( std::optional<Result> stop = prepare( checked, &staging ) )
    return finish( *stop );
  if( !m_stagingWriter( *checked.content, staging ) )
  {
    QDir( staging ).removeRecursively();
    Result result = checked.result;
    result.status = Status::Refused;
    result.message = TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: the files could not be written." ), { result.name } );
    return finish( result );
  }
  return finish( putInPlace( checked, staging ) );
}

void MiniAppInstaller::startInstall( const QString& file_name, const QString& expected_id, quint32 expected_version )
{
  if( m_isInstalling )
  {
    const Result busy = refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "Another Mini App is being installed: try again once it is done." ) ) );
    QMetaObject::invokeMethod( this, [ this, busy ]() { emit installFinished( busy ); }, Qt::QueuedConnection );
    return;
  }
  m_isInstalling = true;
  m_elapsed.start();
  removeLeftovers();
  Checks to_check = checks();
  to_check.expectedId = expected_id;
  to_check.expectedVersion = expected_version;
  m_checking.setFuture( QtConcurrent::run( &MiniAppInstaller::readAndCheck, file_name, to_check ) );
}

void MiniAppInstaller::onChecked()
{
  m_checked = m_checking.result();
  if( std::optional<Result> stop = prepare( m_checked, &m_staging ) )
  {
    emit installFinished( finish( *stop ) );
    return;
  }
  // The content is shared, not copied: the worker reads it while this thread keeps it for putInPlace().
  m_writing.setFuture( QtConcurrent::run( [ writer = m_stagingWriter, content = *m_checked.content, staging = m_staging ]() { return writer( content, staging ); } ) );
}

void MiniAppInstaller::onWritten()
{
  if( !m_writing.result() )
  {
    QDir( m_staging ).removeRecursively();
    Result result = m_checked.result;
    result.status = Status::Refused;
    result.message = TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 cannot be installed: the files could not be written." ), { result.name } );
    emit installFinished( finish( result ) );
    return;
  }
  emit installFinished( finish( putInPlace( m_checked, m_staging ) ) );
}

bool MiniAppInstaller::canUninstall( const QString& plugin_id ) const
{
  return m_host.isInstalledFromFile( plugin_id ) && m_loader.loadedBundleVersion( plugin_id ) > 0;
}

int MiniAppInstaller::sessionsUnderWay( const QString& plugin_id ) const
{
  return m_host.sessionsUnderWay( plugin_id );
}

bool MiniAppInstaller::removeFolder( const QString& folder ) const
{
  // Aside first: what the system will not let go stays whole, and nothing else has changed yet.
  const QString aside = QDir( m_dataPluginsFolder ).filePath( QLatin1String( c_removingPrefix ) + QUuid::createUuid().toString( QUuid::Id128 ).left( 12 ) );
  if( !moveFolder( folder, aside ) )
    return false;
  if( !QDir( aside ).removeRecursively() )
    qCWarning( lcPlugins ) << qPrintable( objectName() ) << "could not remove all of" << LogText::ownPath( aside ) << "-- removed at the next start";
  return true;
}

MiniAppInstaller::Result MiniAppInstaller::uninstall( const QString& plugin_id )
{
  const Result result = uninstallNow( plugin_id );
  emit uninstallFinished( result );
  return result;
}

MiniAppInstaller::Result MiniAppInstaller::uninstallNow( const QString& plugin_id )
{
  if( m_isInstalling )
    return refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "Another Mini App is being installed: try again once it is done." ) ), plugin_id );
  const PluginInterface* plugin = m_host.findPlugin( plugin_id );
  if( plugin == nullptr )
    return refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "This Mini App is not installed." ) ), plugin_id );
  Result result;
  result.pluginId = plugin_id;
  result.name = plugin->manifest().name; // in the loader's language: BeeBEEP's
  result.version = plugin->manifest().version;
  const auto refuse = [ &result ]( const TranslatableText& message )
  {
    result.status = Status::Refused;
    result.message = message;
    return result;
  };
  if( !canUninstall( plugin_id ) )
    return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 is part of BeeBEEP and cannot be uninstalled." ), { result.name } ) );

  m_isInstalling = true;
  m_elapsed.start();
  const QString folder = m_host.pluginOrigin( plugin_id );
  if( !removeFolder( folder ) )
  {
    m_isInstalling = false;
    return refuse( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 could not be uninstalled: this device does not let BeeBEEP remove its folder." ), { result.name } ) );
  }
  // Nothing refuses it: every session under way ends for everybody, as a Mini App missing here would.
  for( const PluginSession& session : m_host.sessions() )
  {
    if( session.pluginId == plugin_id && ( session.state == PluginSessionState::Inviting || session.state == PluginSessionState::Active
                                           || session.state == PluginSessionState::Suspended )
        && m_host.endSession( session.sessionId, PluginSessionControlPayload::Reason::Unavailable ) )
      ++result.sessionsEnded;
  }
  m_loader.unloadBundle( plugin_id ); // a copy it shadowed comes back
  m_isInstalling = false;
  result.status = Status::Uninstalled;
  result.message = TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 uninstalled." ), { result.name } );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "uninstalled" << qPrintable( plugin_id ) << "from" << LogText::ownPath( folder ) << "--" << result.sessionsEnded
                       << "session(s) ended, in" << m_elapsed.elapsed() << "ms";
  return result;
}

bool MiniAppInstaller::canUninstallFolder( const QString& folder ) const
{
  return m_host.isRemovableFolder( folder );
}

MiniAppInstaller::Result MiniAppInstaller::uninstallFolder( const QString& folder )
{
  const Result result = uninstallFolderNow( folder );
  emit uninstallFinished( result );
  return result;
}

MiniAppInstaller::Result MiniAppInstaller::uninstallFolderNow( const QString& folder )
{
  Result result;
  result.name = QFileInfo( folder ).fileName(); // nothing else is known of what never loaded
  if( m_isInstalling )
    return refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "Another Mini App is being installed: try again once it is done." ) ) );
  if( !canUninstallFolder( folder ) )
    return refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "This folder is not one BeeBEEP may remove." ) ) );
  const QString clean = QDir::cleanPath( QFileInfo( folder ).absoluteFilePath() );
  if( !removeFolder( clean ) )
  {
    Result refused = refusal( TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 could not be uninstalled: this device does not let BeeBEEP remove its folder." ), { result.name } ) );
    refused.name = result.name;
    return refused;
  }
  m_host.removeLoadNotices( clean );
  result.status = Status::Uninstalled;
  result.message = TranslatableText( "MiniAppInstaller", QT_TRANSLATE_NOOP( "MiniAppInstaller", "%1 uninstalled." ), { result.name } );
  qCDebug( lcPlugins ) << qPrintable( objectName() ) << "removed the folder" << LogText::ownPath( clean ) << "that could not be loaded";
  return result;
}
