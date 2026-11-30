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

#include "FileTransferPreparationWords.h"

namespace FileTransferPreparationWords
{

TranslatableText reasonFor( FileTransferPreparationResult::Failure failure, const QString& file_name )
{
  switch( failure )
  {
  case FileTransferPreparationResult::Failure::Unreadable:
    //: A file picked to send could not be read (permissions, gone, a cloud placeholder that failed), so it was not sent: %1 is its name, not its path.
    return TranslatableText( "FileTransferPreparationWords", QT_TRANSLATE_NOOP( "FileTransferPreparationWords", "'%1' could not be read, so it was not sent." ), { file_name } );
  case FileTransferPreparationResult::Failure::NoSpace:
    //: A copy BeeBEEP keeps of its own content for sending could not be written, most often a full disk: %1 is the file's name.
    return TranslatableText( "FileTransferPreparationWords", QT_TRANSLATE_NOOP( "FileTransferPreparationWords", "There is not enough space to send \"%1\"." ), { file_name } );
  case FileTransferPreparationResult::Failure::None:
    break;
  }
  return TranslatableText();
}

TranslatableText voiceMessageNotSent()
{
  //: A recorded voice message could not be sent: its recording could not be read, or there was no room to keep it.
  return TranslatableText( "FileTransferPreparationWords", QT_TRANSLATE_NOOP( "FileTransferPreparationWords", "The voice message could not be sent." ) );
}

} // namespace FileTransferPreparationWords
