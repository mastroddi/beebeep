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

#include "BirthDateRules.h"

namespace
{
constexpr int c_isoTextLength = 10;
const QString c_isoFormat = QStringLiteral( "yyyy-MM-dd" );
} // anonymous namespace

namespace BirthDateRules
{

BirthDateProblem birthDateProblem( const QDate& date, const QDate& today ) noexcept
{
  if( !date.isValid() )
    return BirthDateProblem::None;
  if( date.year() < c_earliestYear )
    return BirthDateProblem::Before1900;
  if( today.isValid() && date > today )
    return BirthDateProblem::InFuture;
  return BirthDateProblem::None;
}

QDate fromIsoText( const QString& text, bool* ok )
{
  if( ok )
    *ok = true;
  if( text.isEmpty() )
    return QDate();

  const QDate date = text.size() == c_isoTextLength ? QDate::fromString( text, c_isoFormat ) : QDate();
  if( !date.isValid() && ok )
    *ok = false;
  return date;
}

QString toIsoText( const QDate& date )
{
  return date.isValid() ? date.toString( c_isoFormat ) : QString();
}

} // namespace BirthDateRules
