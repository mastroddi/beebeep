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

#include "StartAtLoginDesktopFile.h"

#include "Log.h"
#include "LogText.h"
#include "StartAtLogin.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace
{

/** @brief The value of key in the entry's text; empty when it has none. */
QString valueOf( const QString& text, const QString& key )
{
  const QString prefix = key + QLatin1Char( '=' );
  const QStringList lines = text.split( QLatin1Char( '\n' ) );
  for( const QString& line : lines )
    if( line.startsWith( prefix ) )
      return line.mid( prefix.size() ).trimmed();
  return QString();
}

QString entryText( const QString& path )
{
  QFile file( path );
  return file.open( QIODevice::ReadOnly ) ? QString::fromUtf8( file.readAll() ) : QString();
}

/** @brief The executable as the first argument of Exec, in XDG's two layers: the quoted argument, then the value's own backslashes. */
QString execArgument( QString executable )
{
  executable.replace( QLatin1Char( '\\' ), QLatin1String( "\\\\" ) );
  for( const QChar reserved : { QLatin1Char( '"' ), QLatin1Char( '`' ), QLatin1Char( '$' ) } )
    executable.replace( reserved, QLatin1Char( '\\' ) + QString( reserved ) );
  executable.replace( QLatin1Char( '%' ), QLatin1String( "%%" ) );
  executable.replace( QLatin1Char( '\\' ), QLatin1String( "\\\\" ) );
  return QLatin1Char( '"' ) + executable + QLatin1Char( '"' );
}

/** @brief The executable as a plain string value (TryExec): only the value's own escapes, never Exec's quoting. */
QString stringValue( QString executable )
{
  executable.replace( QLatin1Char( '\\' ), QLatin1String( "\\\\" ) );
  executable.replace( QLatin1Char( '\n' ), QLatin1String( "\\n" ) );
  executable.replace( QLatin1Char( '\t' ), QLatin1String( "\\t" ) );
  executable.replace( QLatin1Char( '\r' ), QLatin1String( "\\r" ) );
  return executable;
}

/** @brief execArgument()'s reverse, on the Exec value as read. */
QString firstArgument( const QString& exec )
{
  QString value;
  for( int i = 0; i < exec.size(); ++i ) // the value's layer
  {
    if( exec.at( i ) == QLatin1Char( '\\' ) && i + 1 < exec.size() && exec.at( i + 1 ) == QLatin1Char( '\\' ) )
      ++i;
    value += exec.at( i );
  }
  if( !value.startsWith( QLatin1Char( '"' ) ) )
    return value.section( QLatin1Char( ' ' ), 0, 0 );
  QString argument;
  for( int i = 1; i < value.size() && value.at( i ) != QLatin1Char( '"' ); ++i ) // the quoted argument's layer
  {
    if( value.at( i ) == QLatin1Char( '\\' ) && i + 1 < value.size() )
      ++i;
    argument += value.at( i );
  }
  return argument.replace( QLatin1String( "%%" ), QLatin1String( "%" ) );
}

} // anonymous namespace

StartAtLoginDesktopFile::StartAtLoginDesktopFile( const QString& file_path )
  : m_filePath( file_path )
{
}

QString StartAtLoginDesktopFile::defaultPath()
{
  return QDir( QStandardPaths::writableLocation( QStandardPaths::GenericConfigLocation ) ).filePath( QStringLiteral( "autostart/beebeep.desktop" ) );
}

bool StartAtLoginDesktopFile::isOn() const
{
  const QString text = entryText( m_filePath );
  if( valueOf( text, QStringLiteral( "Exec" ) ).isEmpty() )
    return false;
  // What a desktop's own autostart settings leave behind when they turn it off.
  return valueOf( text, QStringLiteral( "Hidden" ) ).compare( QLatin1String( "true" ), Qt::CaseInsensitive ) != 0
    && valueOf( text, QStringLiteral( "X-GNOME-Autostart-enabled" ) ).compare( QLatin1String( "false" ), Qt::CaseInsensitive ) != 0;
}

QString StartAtLoginDesktopFile::registeredExecutable() const
{
  const QString exec = valueOf( entryText( m_filePath ), QStringLiteral( "Exec" ) );
  return exec.isEmpty() ? QString() : firstArgument( exec );
}

bool StartAtLoginDesktopFile::turnOn( const QString& executable )
{
  if( !QDir().mkpath( QFileInfo( m_filePath ).absolutePath() ) )
  {
    qCWarning( lcUi ) << "StartAtLoginDesktopFile cannot make the folder of" << qPrintable( LogText::ownPath( m_filePath ) );
    return false;
  }
  QSaveFile file( m_filePath );
  if( !file.open( QIODevice::WriteOnly ) )
  {
    qCWarning( lcUi ) << "StartAtLoginDesktopFile cannot write" << qPrintable( LogText::ownPath( m_filePath ) ) << "--" << qPrintable( file.errorString() );
    return false;
  }
  // **TryExec names the program**: a desktop skips the entry once it is gone -- a package removed, an AppImage
  // deleted -- since no package may remove a file in a person's home folder.
  const QString text = QStringLiteral( "[Desktop Entry]\nType=Application\nName=BeeBEEP\nIcon=beebeep\nTryExec=%1\nExec=%2 %3\nTerminal=false\n" )
                         .arg( stringValue( executable ), execArgument( executable ), QLatin1String( StartAtLogin::c_argument ) );
  file.write( text.toUtf8() );
  return file.commit();
}

bool StartAtLoginDesktopFile::turnOff()
{
  return !QFile::exists( m_filePath ) || QFile::remove( m_filePath );
}
