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

#include "PresetMessageRefusalWords.h"

namespace PresetMessageRefusalWords
{

QString refusalWord( PresetMessageRefusal refusal )
{
  switch( refusal )
  {
  case PresetMessageRefusal::EmptyText:
    return QStringLiteral( "presetMessageEmptyText" );
  case PresetMessageRefusal::TextTooLong:
    return QStringLiteral( "presetMessageTextTooLong" );
  case PresetMessageRefusal::NameTooLong:
    return QStringLiteral( "presetMessageNameTooLong" );
  case PresetMessageRefusal::ListFull:
    return QStringLiteral( "presetMessagesFull" );
  case PresetMessageRefusal::UnknownId:
    return QStringLiteral( "presetMessageUnknown" );
  case PresetMessageRefusal::None:
  case PresetMessageRefusal::NumPresetMessageRefusals:
    break;
  }
  return QString();
}

QString refusalText( PresetMessageRefusal refusal )
{
  switch( refusal )
  {
  case PresetMessageRefusal::EmptyText:
    return QStringLiteral( "the text is empty" );
  case PresetMessageRefusal::TextTooLong:
    return QStringLiteral( "the text is longer than a chat message may be" );
  case PresetMessageRefusal::NameTooLong:
    return QStringLiteral( "the name is too long" );
  case PresetMessageRefusal::ListFull:
    return QStringLiteral( "the list of preset messages is full" );
  case PresetMessageRefusal::UnknownId:
    return QStringLiteral( "no preset message has that id" );
  case PresetMessageRefusal::None:
  case PresetMessageRefusal::NumPresetMessageRefusals:
    break;
  }
  return QString();
}

} // namespace PresetMessageRefusalWords
