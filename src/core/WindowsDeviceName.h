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

#ifndef MM_WINDOWSDEVICENAME_H
#define MM_WINDOWSDEVICENAME_H

#include <QSet>
#include <QString>

/**
 * @brief True for a name Windows keeps for a device whatever folder it is in: CON, PRN, AUX, NUL, CONIN$, CONOUT$, COM1-9, LPT1-9
 * and COM/LPT followed by a superscript one, two or three, in any case.
 *
 * The whole name, as given: a caller that receives "con.txt" or "NUL " checks
 * the part Windows reads, the base before the first dot, trimmed.
 * **On every platform**: a name written on Linux may be copied to a Windows
 * share, and a peer's name is checked the same on every receiver.
 */
[[nodiscard]] inline bool isReservedWindowsDeviceName( const QString& candidate )
{
  static const QSet<QString> c_reserved = {
    QStringLiteral( "CON" ), QStringLiteral( "PRN" ), QStringLiteral( "AUX" ), QStringLiteral( "NUL" ),
    QStringLiteral( "COM1" ), QStringLiteral( "COM2" ), QStringLiteral( "COM3" ), QStringLiteral( "COM4" ),
    QStringLiteral( "COM5" ), QStringLiteral( "COM6" ), QStringLiteral( "COM7" ), QStringLiteral( "COM8" ), QStringLiteral( "COM9" ),
    QStringLiteral( "LPT1" ), QStringLiteral( "LPT2" ), QStringLiteral( "LPT3" ), QStringLiteral( "LPT4" ),
    QStringLiteral( "LPT5" ), QStringLiteral( "LPT6" ), QStringLiteral( "LPT7" ), QStringLiteral( "LPT8" ), QStringLiteral( "LPT9" ),
    QStringLiteral( "CONIN$" ), QStringLiteral( "CONOUT$" ),
    QStringLiteral( "COM\u00B9" ), QStringLiteral( "COM\u00B2" ), QStringLiteral( "COM\u00B3" ),
    QStringLiteral( "LPT\u00B9" ), QStringLiteral( "LPT\u00B2" ), QStringLiteral( "LPT\u00B3" )
  };
  return c_reserved.contains( candidate.toUpper() );
}

#endif // MM_WINDOWSDEVICENAME_H
