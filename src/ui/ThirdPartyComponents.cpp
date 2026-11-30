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

#include "ThirdPartyComponents.h"
#include "BoundedInflate.h"
#include "EmojiFont.h"
#include "Log.h"
#include "LogText.h"

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QVariantMap>

#include <openssl/crypto.h>

namespace
{
  const QString c_sqliteConnectionName = QStringLiteral( "beebeep-third-party-components" );

  // A list item ("a)", "(b)", "0.", "4d1)", "-", "*") or a rule line
  // ("-----") keeps its own display line; see reflowForDisplay().
  const QRegularExpression c_listItemLine( QStringLiteral( "^\\s*(\\(?[0-9a-z]{1,3}[.)]|[-*])\\s" ) );
  const QRegularExpression c_ruleLine( QStringLiteral( "^\\s*[-=_*]{3,}\\s*$" ) );

  // License files are hard-wrapped at ~72 columns; drawn with WordWrap in
  // a narrow window every such break splits a sentence. Joins the lines of
  // a paragraph with a space, keeping blank lines, list items and rule
  // lines as breaks. Display only: the resource files stay verbatim.
  QString reflowForDisplay( const QString& text )
  {
    const QStringList lines = text.split( QLatin1Char( '\n' ) );
    QString reflowed;
    bool previous_ends_paragraph = true;
    for( const QString& line : lines )
    {
      const QString trimmed = line.trimmed();
      if( trimmed.isEmpty() )
      {
        reflowed += QStringLiteral( "\n\n" );
        previous_ends_paragraph = true;
        continue;
      }

      const bool is_rule = c_ruleLine.match( line ).hasMatch();
      const bool starts_own_line = previous_ends_paragraph || is_rule || c_listItemLine.match( line ).hasMatch();
      if( !starts_own_line )
        reflowed += QLatin1Char( ' ' );
      else if( !reflowed.isEmpty() && !reflowed.endsWith( QLatin1Char( '\n' ) ) )
        reflowed += QLatin1Char( '\n' );
      reflowed += trimmed;
      if( is_rule )
        reflowed += QLatin1Char( '\n' );
      previous_ends_paragraph = is_rule;
    }

    static const QRegularExpression c_extraBlankLines( QStringLiteral( "\n{3,}" ) );
    return reflowed.replace( c_extraBlankLines, QStringLiteral( "\n\n" ) ).trimmed();
  }

  QString licenseText( const QString& license_file_name )
  {
    const QString path = QStringLiteral( ":/licenses/" ) + license_file_name;
    QFile file( path );
    if( !file.open( QIODevice::ReadOnly | QIODevice::Text ) )
    {
      qCWarning( lcUi ) << "ThirdPartyComponents: unable to read license text" << qPrintable( LogText::ownPath( path ) );
      return QString();
    }
    return reflowForDisplay( QString::fromUtf8( file.readAll() ) );
  }

  QVariantMap component( const QString& name, const QString& version, const QString& license, const QString& url, const QString& license_file_name )
  {
    return QVariantMap {
      { QStringLiteral( "name" ), name },
      { QStringLiteral( "version" ), version },
      { QStringLiteral( "license" ), license },
      { QStringLiteral( "url" ), url },
      { QStringLiteral( "licenseText" ), licenseText( license_file_name ) }
    };
  }

  // OpenSSL_version( OPENSSL_VERSION ) reads "OpenSSL 3.0.17 1 Jul 2025".
  QString openSslVersion()
  {
    return QString::fromLatin1( OpenSSL_version( OPENSSL_VERSION ) ).section( QLatin1Char( ' ' ), 1, 1 );
  }

  QString sqliteVersion()
  {
    QString version;
    {
      QSqlDatabase db = QSqlDatabase::addDatabase( QStringLiteral( "QSQLITE" ), c_sqliteConnectionName );
      db.setDatabaseName( QStringLiteral( ":memory:" ) );
      if( db.open() )
      {
        QSqlQuery query( db );
        if( query.exec( QStringLiteral( "SELECT sqlite_version()" ) ) && query.next() )
          version = query.value( 0 ).toString();
        db.close();
      }
      else
      {
        qCWarning( lcUi ) << "ThirdPartyComponents: unable to open an in-memory SQLite database to read its version";
      }
    }
    QSqlDatabase::removeDatabase( c_sqliteConnectionName );
    return version;
  }
}

namespace ThirdPartyComponents
{

QVariantList list( const QString& qtkeychain_version, const QString& emoji_font_family, const QString& emoji_font_version,
                   const QString& unicode_emoji_version,
                   const std::optional<QString>& opus_version, const std::optional<QString>& ogg_version,
                   const std::optional<QString>& webrtc_apm_version, const std::optional<QString>& abseil_version )
{
  QVariantList components;
  components.append( component( QStringLiteral( "Qt" ), QString::fromLatin1( qVersion() ),
                                QStringLiteral( "LGPL 3.0, GPL 3.0" ), QStringLiteral( "https://www.qt.io/licensing/" ), QStringLiteral( "Qt.txt" ) ) ); // Qt HTTP Server: GPL-3 only
  components.append( component( QStringLiteral( "OpenSSL" ), openSslVersion(),
                                QStringLiteral( "Apache License 2.0" ), QStringLiteral( "https://www.openssl.org/source/license.html" ), QStringLiteral( "OpenSSL.txt" ) ) );
  components.append( component( QStringLiteral( "SQLite" ), sqliteVersion(),
                                QCoreApplication::translate( "ThirdPartyComponents", "Public domain" ), QStringLiteral( "https://sqlite.org/copyright.html" ), QStringLiteral( "SQLite.txt" ) ) );
  // Built into core: the key derivation of the secret store's file.
  components.append( component( QStringLiteral( "Argon2" ), QStringLiteral( "20190702" ),
                                QStringLiteral( "CC0 1.0 / Apache License 2.0" ), QStringLiteral( "https://github.com/P-H-C/phc-winner-argon2" ), QStringLiteral( "Argon2.txt" ) ) );
  // Inflates what a peer compressed, within a bound: the system's zlib, Qt's own on Windows.
  components.append( component( QStringLiteral( "zlib" ), BoundedInflate::zlibRuntimeVersion(),
                                QStringLiteral( "zlib License" ), QStringLiteral( "https://zlib.net/zlib_license.html" ), QStringLiteral( "zlib.txt" ) ) );
  // The interface's icons, but BeeBEEP's own few: SVGs of one commit of the repository, by its date.
  components.append( component( QStringLiteral( "Material Symbols" ), QStringLiteral( "2026-10-23" ),
                                QStringLiteral( "Apache License 2.0" ), QStringLiteral( "https://github.com/google/material-design-icons" ), QStringLiteral( "MaterialSymbols.txt" ) ) );
  if( !qtkeychain_version.isEmpty() )
    components.append( component( QStringLiteral( "QtKeychain" ), qtkeychain_version,
                                  QStringLiteral( "BSD 3-Clause" ), QStringLiteral( "https://github.com/frankosterfeld/qtkeychain" ), QStringLiteral( "QtKeychain.txt" ) ) );
  if( !emoji_font_family.isEmpty() )
    components.append( component( EmojiFont::c_bundledCreditName, emoji_font_version,
                                  QStringLiteral( "SIL Open Font License 1.1" ), QStringLiteral( "https://github.com/googlefonts/noto-emoji" ), QStringLiteral( "NotoColorEmoji.txt" ) ) );
  if( !unicode_emoji_version.isEmpty() )
    components.append( component( QStringLiteral( "Unicode Emoji" ), unicode_emoji_version,
                                  QStringLiteral( "Unicode License v3" ), QStringLiteral( "https://www.unicode.org/license.txt" ), QStringLiteral( "Unicode.txt" ) ) );
  if( opus_version.has_value() )
    components.append( component( QStringLiteral( "Opus" ), *opus_version,
                                  QStringLiteral( "BSD 3-Clause" ), QStringLiteral( "https://opus-codec.org/license/" ), QStringLiteral( "Opus.txt" ) ) );
  if( ogg_version.has_value() )
    components.append( component( QStringLiteral( "Ogg" ), *ogg_version,
                                  QStringLiteral( "BSD 3-Clause" ), QStringLiteral( "https://xiph.org/licenses/bsd/" ), QStringLiteral( "Ogg.txt" ) ) );
  if( webrtc_apm_version.has_value() )
    components.append( component( QStringLiteral( "webrtc-audio-processing" ), *webrtc_apm_version,
                                  QStringLiteral( "BSD 3-Clause" ), QStringLiteral( "https://gitlab.freedesktop.org/pulseaudio/webrtc-audio-processing" ),
                                  QStringLiteral( "WebRtcAudioProcessing.txt" ) ) );
  if( abseil_version.has_value() )
    components.append( component( QStringLiteral( "Abseil" ), *abseil_version,
                                  QStringLiteral( "Apache License 2.0" ), QStringLiteral( "https://github.com/abseil/abseil-cpp" ), QStringLiteral( "Abseil.txt" ) ) );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // The legacy bridge's vendored crypto: no
  // version of their own, public domain both.
  components.append( component( QStringLiteral( "tiny-ECDH-c" ), QString(),
                                QStringLiteral( "Unlicense" ), QStringLiteral( "https://github.com/kokke/tiny-ECDH-c" ), QStringLiteral( "TinyECDH.txt" ) ) );
  components.append( component( QStringLiteral( "Rijndael" ), QString(),
                                QCoreApplication::translate( "ThirdPartyComponents", "Public domain" ), QStringLiteral( "http://www.efgh.com/software/rijndael.htm" ), QStringLiteral( "Rijndael.txt" ) ) );
#endif
  return components;
}

}
