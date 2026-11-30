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

#include "RcParameterLayer.h"

RcParameterLayer RcParameterLayer::plan( const QList<QPair<QString, QString>>& rc_parameters, const QStringList& command_line, bool development_build )
{
  RcParameterLayer layer;
  for( const auto& [name, value] : rc_parameters )
  {
    if( !layer.locked.contains( name ) )
      layer.locked.append( name );
  }

  QList<QPair<QString, QString>> from_command_line;
  for( const QString& parameter : command_line )
  {
    const qsizetype separator = parameter.indexOf( QLatin1Char( '=' ) );
    if( separator <= 0 )
    {
      layer.warnings.append( QStringLiteral( "ignoring --param=%1 -- expected name=value" ).arg( parameter ) );
      continue;
    }
    const QString name = parameter.left( separator );
    if( layer.locked.contains( name ) )
    {
      if( !development_build )
      {
        layer.warnings.append( QStringLiteral( "ignoring --param=%1 -- the parameter is set by the administrator (beebeep.rc)" ).arg( parameter ) );
        continue;
      }
      layer.warnings.append( QStringLiteral( "--param=%1 overrides the administrator's beebeep.rc for this run -- a development build's" ).arg( parameter ) );
    }
    from_command_line.append( { name, parameter.mid( separator + 1 ) } );
  }

  // The rc on top: after the command line in a release; before it in a
  // development build, so a --param there may still override it.
  if( development_build )
    layer.toApply = rc_parameters + from_command_line;
  else
    layer.toApply = from_command_line + rc_parameters;
  return layer;
}
