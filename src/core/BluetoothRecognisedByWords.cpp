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


#include "BluetoothRecognisedByWords.h"

#include <array>

namespace
{

constexpr std::array c_choices = { BluetoothRecognisedBy::Nobody, BluetoothRecognisedBy::Contacts, BluetoothRecognisedBy::ContactsAndGroupMembers,
                                   BluetoothRecognisedBy::Everyone };

} // anonymous namespace

namespace BluetoothRecognisedByWords
{

QString recognisedByWord( BluetoothRecognisedBy recognised_by )
{
  switch( recognised_by )
  {
  case BluetoothRecognisedBy::Nobody:
    return QStringLiteral( "Nobody" );
  case BluetoothRecognisedBy::Contacts:
    return QStringLiteral( "Contacts" );
  case BluetoothRecognisedBy::ContactsAndGroupMembers:
    return QStringLiteral( "ContactsAndGroupMembers" );
  case BluetoothRecognisedBy::Everyone:
    return QStringLiteral( "Everyone" );
  }
  return QStringLiteral( "Contacts" );
}

bool recognisedByFromWord( const QString& word, BluetoothRecognisedBy* recognised_by )
{
  for( const BluetoothRecognisedBy candidate : c_choices )
  {
    if( word == recognisedByWord( candidate ) )
    {
      *recognised_by = candidate;
      return true;
    }
  }
  return false;
}

} // namespace BluetoothRecognisedByWords
