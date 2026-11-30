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

#include "SmartAttachmentQuality.h"
#include "MeshConfig.h"

#include <QMimeDatabase>

#include <algorithm>
#include <iterator>

namespace
{

/** The pictures ever reduced, by canonical name: an SVG is drawn as a picture, its vectors lost, rather than wait for a network. */
constexpr const char* c_reducibleMimeTypes[] = { "image/jpeg", "image/png", "image/webp", "image/bmp", "image/tiff", "image/heif",
                                                 "image/gif", "image/svg+xml", "image/svg+xml-compressed" };

/**
 * The pictures every build reads, never converted: a recipient's list that
 * leaves one out, or an unknown list (a 6.x before the list, a 5.x), still
 * draws it -- Qt carries them all.
 */
constexpr const char* c_everyonesMimeTypes[] = { "image/jpeg", "image/png", "image/gif", "image/bmp" };

/** What a conversion writes: never converted into itself. */
constexpr const char* c_convertedMimeType = "image/webp";

/** @brief names as a list. */
template<std::size_t N>
QStringList listOf( const char* const ( &names )[ N ] )
{
  QStringList list;
  for( const char* name : names )
    list.append( QLatin1String( name ) );
  return list;
}

/** @brief mime_type's canonical name: a reader may list an alias (image/x-bmp for image/bmp). */
QString canonicalMimeType( const QMimeDatabase& mime_database, const QString& mime_type )
{
  const QMimeType known = mime_database.mimeTypeForName( mime_type );
  return known.isValid() ? known.name() : mime_type;
}

/**
 * @brief Whether a reader of one of listed reads a file of mime_type: the same type by its canonical name, or a type it is a kind of.
 *
 * **Deliberately both**: the MIME databases disagree on HEIC -- Debian's
 * makes image/heic an alias of image/heif, the one Qt carries (macOS, iOS,
 * Android) a kind of it -- and a reader of HEIF reads HEIC either way.
 */
bool isAmong( const QMimeDatabase& mime_database, const QString& mime_type, const QStringList& listed )
{
  const QMimeType type = mime_database.mimeTypeForName( mime_type );
  const QString name = type.isValid() ? type.name() : mime_type;
  return std::any_of( listed.cbegin(), listed.cend(), [ & ]( const QString& readable )
  {
    const QString readable_name = canonicalMimeType( mime_database, readable );
    return readable_name == name || ( type.isValid() && type.inherits( readable_name ) );
  } );
}

} // anonymous namespace

SmartAttachmentQuality::Verdict SmartAttachmentQuality::decide( const Facts& facts, const MeshConfig& mesh_config )
{
  Verdict verdict = reductionVerdict( facts, mesh_config );
  if( !verdict.reduce() && conversionDue( facts ) )
    verdict.reason = Reason::Convert;
  return verdict;
}

bool SmartAttachmentQuality::conversionDue( const Facts& facts )
{
  if( !facts.convertsUnreadable || facts.animated || facts.recipientsReadableMimeTypes.isEmpty() )
    return false;
  const QMimeDatabase mime_database;
  const QString mime_type = canonicalMimeType( mime_database, facts.mimeType );
  if( !isAmong( mime_database, mime_type, listOf( c_reducibleMimeTypes ) ) || !isAmong( mime_database, mime_type, facts.readableMimeTypes ) )
    return false; // not a picture, or one this device cannot decode
  if( isAmong( mime_database, mime_type, listOf( c_everyonesMimeTypes ) ) || mime_type == QLatin1String( c_convertedMimeType ) )
    return false;
  return std::any_of( facts.recipientsReadableMimeTypes.cbegin(), facts.recipientsReadableMimeTypes.cend(),
                      [ & ]( const QStringList& readable ) { return !isAmong( mime_database, mime_type, readable ); } ); // an unknown list reads none
}

SmartAttachmentQuality::Verdict SmartAttachmentQuality::reductionVerdict( const Facts& facts, const MeshConfig& mesh_config )
{
  Verdict verdict;
  if( !facts.privateChat )
  {
    verdict.reason = Reason::NotPrivateChat;
    return verdict;
  }
  if( !facts.peerOverBluetooth )
  {
    verdict.reason = Reason::NotOverBluetooth;
    return verdict;
  }
  if( !facts.peerShowsReducedPhotos )
  {
    verdict.reason = Reason::PeerCannotShow;
    return verdict;
  }

  const QMimeDatabase mime_database;
  const QString mime_type = canonicalMimeType( mime_database, facts.mimeType );
  if( !isAmong( mime_database, mime_type, listOf( c_reducibleMimeTypes ) ) )
  {
    verdict.reason = Reason::NotAPicture;
    return verdict;
  }
  if( !isAmong( mime_database, mime_type, facts.readableMimeTypes ) )
  {
    verdict.reason = Reason::NoReader;
    return verdict;
  }

  if( facts.animated )
  {
    verdict.reason = Reason::Animated;
    return verdict;
  }

  const qint64 target_bytes = mesh_config.bluetoothPhotoTargetBytes;
  if( facts.fileSize <= target_bytes )
  {
    verdict.reason = Reason::AlreadySmall;
    return verdict;
  }

  verdict.reason = Reason::Reduce;
  verdict.longestSide = mesh_config.bluetoothPhotoLongestSide;
  verdict.smallestSide = mesh_config.bluetoothPhotoSmallestSide;
  verdict.targetBytes = target_bytes;
  return verdict;
}

QString SmartAttachmentQuality::reasonName( Reason reason )
{
  switch( reason )
  {
  case Reason::Reduce:
    return QStringLiteral( "reduce" );
  case Reason::NotPrivateChat:
    return QStringLiteral( "notPrivateChat" );
  case Reason::NotOverBluetooth:
    return QStringLiteral( "notOverBluetooth" );
  case Reason::PeerCannotShow:
    return QStringLiteral( "peerCannotShow" );
  case Reason::NotAPicture:
    return QStringLiteral( "notAPicture" );
  case Reason::NoReader:
    return QStringLiteral( "noReader" );
  case Reason::Animated:
    return QStringLiteral( "animated" );
  case Reason::AlreadySmall:
    return QStringLiteral( "alreadySmall" );
  case Reason::Convert:
    return QStringLiteral( "convert" );
  }
  return QString();
}
