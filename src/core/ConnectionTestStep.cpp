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

#include "ConnectionTestStep.h"

QString ConnectionTestStep::stepName( Step step )
{
  switch( step )
  {
  case Step::Name: return QStringLiteral( "name" );
  case Step::Place: return QStringLiteral( "place" );
  case Step::Tcp: return QStringLiteral( "tcp" );
  case Step::Answerer: return QStringLiteral( "answerer" );
  case Step::TheirView: return QStringLiteral( "theirView" );
  case Step::WayBack: return QStringLiteral( "wayBack" );
  case Step::OurSide: return QStringLiteral( "ourSide" );
  case Step::NumSteps: break;
  }
  return QStringLiteral( "unknown" );
}

QString ConnectionTestStep::verdictName( Verdict verdict )
{
  switch( verdict )
  {
  case Verdict::Pending: return QStringLiteral( "pending" );
  case Verdict::Passed: return QStringLiteral( "passed" );
  case Verdict::Failed: return QStringLiteral( "failed" );
  case Verdict::Warning: return QStringLiteral( "warning" );
  case Verdict::Info: return QStringLiteral( "info" );
  case Verdict::Skipped: return QStringLiteral( "skipped" );
  case Verdict::NotAvailable: return QStringLiteral( "notAvailable" );
  }
  return QStringLiteral( "unknown" );
}
