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

#include "ClipboardController.h"
#include "InertTextDocument.h"

#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMimeData>

#include <algorithm>

ClipboardController::ClipboardController( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "ClipboardController" ) );
}

void ClipboardController::setText( const QString& text )
{
  QGuiApplication::clipboard()->setText( text );
}

QString ClipboardController::text() const
{
  return QGuiApplication::clipboard()->text();
}

bool ClipboardController::hasText() const
{
  return !QGuiApplication::clipboard()->text().isEmpty();
}

bool ClipboardController::hasImage() const
{
  const QMimeData* mime_data = QGuiApplication::clipboard()->mimeData();
  return mime_data && mime_data->hasImage();
}

QImage ClipboardController::image() const
{
  return QGuiApplication::clipboard()->image();
}

bool ClipboardController::hasFileUrls() const
{
  return !fileUrls().isEmpty();
}

QList<QUrl> ClipboardController::fileUrls() const
{
  const QMimeData* mime_data = QGuiApplication::clipboard()->mimeData();
  if( !mime_data || !mime_data->hasUrls() )
    return {};
  const QList<QUrl> urls = mime_data->urls();
  const bool all_files = std::all_of( urls.cbegin(), urls.cend(), []( const QUrl& url ) { return url.isLocalFile() && QFileInfo( url.toLocalFile() ).isFile(); } );
  return all_files ? urls : QList<QUrl>();
}

QString ClipboardController::pasteKind() const
{
  const QMimeData* mime_data = QGuiApplication::clipboard()->mimeData();
  if( !mime_data )
    return QString();
  if( hasFileUrls() )
    return QStringLiteral( "files" );
  if( hasPlainText( *mime_data ) )
    return QStringLiteral( "text" );
  if( mime_data->hasImage() && ( !mime_data->hasHtml() || htmlShowsOnlyPictures( mime_data->html() ) ) )
    return QStringLiteral( "image" );
  if( !mime_data->text().isEmpty() ) // URLs that are not files: QMimeData::text() writes them out
    return QStringLiteral( "text" );
  return QString();
}

bool ClipboardController::hasPlainText( const QMimeData& mime_data )
{
  // Not QMimeData::text(): it falls back to the URLs, which pasteKind() weighs on their own.
  const bool plain = mime_data.hasFormat( QStringLiteral( "text/plain" ) ) || mime_data.hasFormat( QStringLiteral( "text/plain;charset=utf-8" ) );
  return plain && !mime_data.text().isEmpty();
}

bool ClipboardController::htmlShowsOnlyPictures( const QString& html )
{
  // Each <img> is one object replacement character in the plain text; nothing else but spaces means no words.
  // The HTML is a web page's: read so that no file it names is opened.
  QString words = InertTextDocument::plainText( html );
  words.remove( QChar::ObjectReplacementCharacter );
  return words.trimmed().isEmpty();
}
