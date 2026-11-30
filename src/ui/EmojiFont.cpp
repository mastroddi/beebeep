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

#include "EmojiFont.h"
#include "Log.h"
#include "LogText.h"

#include <QElapsedTimer>
#include <QFontDatabase>
#include <QStringList>

namespace EmojiFont
{

QString install( const QString& font_file_path )
{
  QElapsedTimer timer;
  timer.start();

  const int font_id = QFontDatabase::addApplicationFont( font_file_path );
  if( font_id < 0 )
  {
    qCWarning( lcUi ) << "EmojiFont: unable to load" << qPrintable( LogText::ownPath( font_file_path ) );
    return QString();
  }

  const QStringList families = QFontDatabase::applicationFontFamilies( font_id );
  if( families.isEmpty() )
  {
    qCWarning( lcUi ) << "EmojiFont:" << qPrintable( LogText::ownPath( font_file_path ) ) << "has no font family";
    QFontDatabase::removeApplicationFont( font_id );
    return QString();
  }

  const QString family = families.first();
  QFontDatabase::addApplicationEmojiFontFamily( family );
  qCDebug( lcUi ) << "EmojiFont: installed" << family << "from" << qPrintable( LogText::ownPath( font_file_path ) ) << "in" << timer.elapsed() << "ms";
  return family;
}

}
