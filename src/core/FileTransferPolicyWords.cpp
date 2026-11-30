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

#include "FileTransferPolicyWords.h"

namespace
{
/** @brief What follows the last dot of file_name, upper case: what FileTransferPolicy::allows() judges. */
QString upperExtension( const QString& file_name )
{
  const qsizetype dot = file_name.lastIndexOf( QLatin1Char( '.' ) );
  return dot < 0 ? QString() : file_name.mid( dot + 1 ).toUpper();
}
} // anonymous namespace

namespace FileTransferPolicyWords
{

TranslatableText refusedHere( const QString& file_name )
{
  const QString extension = upperExtension( file_name );
  if( extension.isEmpty() )
    return TranslatableText( "FileTransferPolicyWords", QT_TRANSLATE_NOOP( "FileTransferPolicyWords", "Files without an extension cannot be transferred on this computer." ) );
  //: %1 is a file type, upper case: PDF, DOCX.
  return TranslatableText( "FileTransferPolicyWords", QT_TRANSLATE_NOOP( "FileTransferPolicyWords", "%1 files cannot be transferred on this computer." ), { extension } );
}

TranslatableText refusedThere( const QString& file_name, const QString& peer_name )
{
  const QString extension = upperExtension( file_name );
  if( extension.isEmpty() )
    //: %1 is a person's name.
    return TranslatableText( "FileTransferPolicyWords", QT_TRANSLATE_NOOP( "FileTransferPolicyWords", "Files without an extension cannot be transferred on %1's computer." ), { peer_name } );
  //: %1 is a file type, upper case: PDF, DOCX. %2 is a person's name.
  return TranslatableText( "FileTransferPolicyWords", QT_TRANSLATE_NOOP( "FileTransferPolicyWords", "%1 files cannot be transferred on %2's computer." ), { extension, peer_name } );
}

} // namespace FileTransferPolicyWords
