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

#include "AttachmentOpener.h"
#include "ChatArchiveLink.h"
#include "Log.h"
#include "LogText.h"
#include "PickedFile.h"
#include "RemoteFileName.h"
#include "RunnableFileType.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace
{
const QString c_kindRunnable = QStringLiteral( "runnable" );
const QString c_kindNetwork = QStringLiteral( "network" );
const QString c_kindStore = QStringLiteral( "store" );

/**
 * @brief What a confirmed network target is handed to the system as; an invalid QUrl when it is nothing to open.
 *
 * A network scheme (`smb:`, `cifs:`, `afp:`, `nfs:`) is the URL itself. A
 * share however written -- `\\host\share`, `//host/share`, `\\?\UNC\host\share`,
 * `file://host/share`, `file:////host/share`, the old schemes on a share,
 * percent-encoded -- becomes the UNC path `//host/share/...`, whose
 * QUrl::fromLocalFile() is `file://host/share/...`. **Deliberately not
 * QUrl::fromLocalFile() of the text as written**: "file://host/x" is not a
 * path, and the link failed after the person said yes. A device or a long
 * local path (`\\.\`, `\\?\C:`) is refused: nothing on another computer.
 */
QUrl networkUrlOf( const QString& target )
{
  const QString trimmed = target.trimmed();
  static const QRegularExpression scheme_pattern( QStringLiteral( "^([A-Za-z][A-Za-z0-9+.-]+):" ) );
  const QRegularExpressionMatch match = scheme_pattern.match( trimmed );
  const QString scheme = match.hasMatch() ? match.captured( 1 ).toLower() : QString();
  if( scheme == QLatin1String( "smb" ) || scheme == QLatin1String( "cifs" ) || scheme == QLatin1String( "afp" ) || scheme == QLatin1String( "nfs" ) )
  {
    const QUrl url( trimmed );
    return url.isValid() && !url.host().isEmpty() ? url : QUrl();
  }

  QString rest = trimmed;
  if( scheme == QLatin1String( "file" ) || scheme == QLatin1String( "beeshowfileinfolder" ) || scheme == QLatin1String( "beevoicemessage" ) )
    rest = QUrl::fromPercentEncoding( trimmed.mid( scheme.size() + 1 ).toUtf8() );
  else if( !scheme.isEmpty() )
    return QUrl();
  rest.replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) );
  while( rest.startsWith( QLatin1Char( '/' ) ) )
    rest.remove( 0, 1 );
  if( rest.startsWith( QLatin1String( "?/UNC/" ), Qt::CaseInsensitive ) )
    rest.remove( 0, 6 );
  else if( rest.startsWith( QLatin1String( "?/" ) ) || rest.startsWith( QLatin1String( "./" ) ) )
    return QUrl();
  if( rest.section( QLatin1Char( '/' ), 0, 0 ).isEmpty() )
    return QUrl();
  return QUrl::fromLocalFile( QStringLiteral( "//" ) + rest );
}
}

AttachmentOpener::AttachmentOpener( QObject* parent )
 : AttachmentOpener( []( const QUrl& url ) { return QDesktopServices::openUrl( url ); }, parent )
{
}

AttachmentOpener::AttachmentOpener( SystemOpener system_opener, QObject* parent )
 : QObject( parent ),
   m_systemOpener( std::move( system_opener ) )
{
  setObjectName( QStringLiteral( "AttachmentOpener" ) );
}

bool AttachmentOpener::openWithSystem( const QUrl& url )
{
  if( m_systemOpener( url ) )
    return true;
  // Never the address: it is a link or a file of the person's, and a support file carries this line.
  qCWarning( lcUi ) << qPrintable( objectName() ) << "the system opened nothing for an address of scheme" << url.scheme();
  return false;
}

QString AttachmentOpener::openFile( const QString& path, const QString& sender )
{
  if( path.isEmpty() )
    return QStringLiteral( "missing" );
  // Before any look at it: on Windows a look alone hands another computer the person's sign-in.
  if( ChatArchiveLink::isNetworkPath( path ) )
  {
    emit confirmationNeeded( c_kindNetwork, path, QVariantMap{ { QStringLiteral( "host" ), ChatArchiveLink::networkHost( path ) } } );
    return QStringLiteral( "asked" );
  }
  if( !QFileInfo( path ).isFile() )
    return QStringLiteral( "missing" );
  if( RunnableFileType::isRunnable( path ) )
  {
    emit confirmationNeeded( c_kindRunnable, path, QVariantMap{ { QStringLiteral( "fileName" ), RemoteFileName::shownName( QFileInfo( path ).fileName() ) },
                                                                { QStringLiteral( "sender" ), sender } } );
    return QStringLiteral( "asked" );
  }
  return openWithSystem( PickedFile::urlOf( path ) ) ? QStringLiteral( "opened" ) : QStringLiteral( "refused" );
}

QString AttachmentOpener::openLink( const QString& link, const QString& sender )
{
  const QString trimmed = link.trimmed();
  if( ChatArchiveLink::isNetworkPath( trimmed ) )
    return openFile( trimmed, sender );
  const QUrl url( trimmed );
  const QString scheme = url.scheme().toLower();
  if( scheme == QLatin1String( "file" ) )
    return openFile( url.toLocalFile(), sender );
  if( scheme != QLatin1String( "https" ) && scheme != QLatin1String( "http" ) && scheme != QLatin1String( "mailto" ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refuses to open a link of scheme" << ( scheme.isEmpty() ? QStringLiteral( "(none)" ) : scheme );
    return QStringLiteral( "refused" );
  }
  return openWithSystem( url ) ? QStringLiteral( "opened" ) : QStringLiteral( "refused" );
}

QString AttachmentOpener::openStoreLink( const QString& link, const QString& sender, const QString& plugin_name )
{
  const QUrl url( link.trimmed(), QUrl::StrictMode );
  if( !url.isValid() || url.scheme().toLower() != QLatin1String( "https" ) || url.host().isEmpty() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "refuses a store address that is not https";
    return QStringLiteral( "refused" );
  }
  emit confirmationNeeded( c_kindStore, url.toString(), QVariantMap{ { QStringLiteral( "host" ), url.host() }, { QStringLiteral( "sender" ), sender },
                                                                     { QStringLiteral( "plugin" ), plugin_name } } );
  return QStringLiteral( "asked" );
}

bool AttachmentOpener::openConfirmed( const QString& kind, const QString& target )
{
  if( kind == c_kindStore )
  {
    const QUrl url( target, QUrl::StrictMode );
    if( url.scheme().toLower() != QLatin1String( "https" ) )
      return false;
    qCDebug( lcUi ) << qPrintable( objectName() ) << "opens a store address the person agreed to";
    return openWithSystem( url );
  }
  if( kind == c_kindNetwork )
  {
    const QUrl url = networkUrlOf( target );
    if( !url.isValid() )
    {
      qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot open the network target the person agreed to:" << qPrintable( LogText::path( target ) );
      return false;
    }
    qCDebug( lcUi ) << qPrintable( objectName() ) << "opens a network file the person agreed to:" << qPrintable( url.scheme() );
    return openWithSystem( url );
  }
  if( kind != c_kindRunnable )
    return false;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "opens a" << kind << "file the person agreed to";
  return openWithSystem( PickedFile::urlOf( QDir::fromNativeSeparators( target ) ) );
}
