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

#include "TipController.h"
#include "Log.h"
#include "TipCatalogue.h"
#include "TipSchedule.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QSettings>

namespace
{
constexpr auto c_enabledKey = "Tips/Enabled";
constexpr auto c_seenKey = "Tips/Seen";
constexpr auto c_lastShownDayKey = "Tips/LastShownDay";

/** A tip's words as a StyledText label shows them: escaped, the words between ** in bold. */
QString styled( const QString& words )
{
  static const QRegularExpression c_bold( QStringLiteral( R"(\*\*(.+?)\*\*)" ) );
  return QString( words ).toHtmlEscaped().replace( c_bold, QStringLiteral( "<b>\\1</b>" ) );
}
}

TipController::TipController( QSettings& settings, const QStringList& tip_ids, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_tipIds( tip_ids )
{
  setObjectName( QStringLiteral( "TipController" ) );
  m_enabled = m_settings.value( QLatin1String( c_enabledKey ), true ).toBool();
}

void TipController::setWords( TipText::Platform platform, std::function<QString( TipText::Key )> key_text )
{
  m_platform = platform;
  m_keyText = std::move( key_text );
}

QString TipController::currentTipId() const
{
  return m_currentTipId;
}

QString TipController::currentTitle() const
{
  return titleOf( m_currentTipId );
}

QString TipController::titleOf( const QString& tip_id ) const
{
  const Tip* p_tip = TipCatalogue::find( tip_id );
  const TipText* p_text = p_tip ? TipCatalogue::textFor( *p_tip, m_platform ) : nullptr;
  return p_text ? QCoreApplication::translate( "Tips", p_text->title ) : QString();
}

QString TipController::wordsOf( const QString& tip_id ) const
{
  const Tip* p_tip = TipCatalogue::find( tip_id );
  const TipText* p_text = p_tip ? TipCatalogue::textFor( *p_tip, m_platform ) : nullptr;
  if( !p_text )
    return QString();
  QString words = QCoreApplication::translate( "Tips", p_text->text );
  if( p_text->key != TipText::Key::None )
    words = words.arg( m_keyText ? m_keyText( p_text->key ) : QString() );
  return words;
}

QString TipController::currentText() const
{
  return styled( wordsOf( m_currentTipId ) );
}

QString TipController::currentPlainText() const
{
  return wordsOf( m_currentTipId ).remove( QStringLiteral( "**" ) );
}

QVariantList TipController::allTips() const
{
  QVariantList tips;
  for( const QString& tip_id : m_tipIds )
  {
    const QString words = wordsOf( tip_id );
    if( words.isEmpty() )
      continue;
    tips.append( QVariantMap{ { QStringLiteral( "title" ), titleOf( tip_id ) },
                              { QStringLiteral( "text" ), styled( words ) },
                              { QStringLiteral( "plainText" ), QString( words ).remove( QStringLiteral( "**" ) ) } } );
  }
  return tips;
}

bool TipController::isCardShown() const noexcept
{
  return !m_currentTipId.isEmpty() && ( m_room || m_askedNow );
}

void TipController::setRoom( bool room )
{
  if( m_room == room )
    return;
  m_room = room;
  emit currentTipChanged();
  if( m_room && m_postponedDay.isValid() )
  {
    const QDate day = m_postponedDay;
    m_postponedDay = QDate();
    qCDebug( lcUi ) << qPrintable( objectName() ) << "has room for the tip postponed on" << day.toString( Qt::ISODate );
    showAtStart( day );
  }
}

bool TipController::allSeen() const noexcept
{
  return m_allSeen;
}

bool TipController::isEnabled() const noexcept
{
  return m_enabled;
}

void TipController::setEnabled( bool enabled )
{
  if( m_enabled == enabled )
    return;
  m_enabled = enabled;
  m_settings.setValue( QLatin1String( c_enabledKey ), enabled );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "tips" << ( enabled ? "on" : "off" );
  emit enabledChanged();
  if( !enabled )
    show( QString(), false );
}

void TipController::showAtStart()
{
  showAtStart( QDate::currentDate() );
}

void TipController::showAtStart( const QDate& today )
{
  if( !m_room )
  {
    m_postponedDay = today; // the day is not spent: the tip comes with the room
    return;
  }
  const QDate last_shown_day = QDate::fromString( m_settings.value( QLatin1String( c_lastShownDayKey ) ).toString(), Qt::ISODate );
  const QString tip_id = TipSchedule::atStart( m_tipIds, seenIds(), m_enabled, last_shown_day, today );
  if( tip_id.isEmpty() )
    return;
  m_settings.setValue( QLatin1String( c_lastShownDayKey ), today.toString( Qt::ISODate ) );
  show( tip_id, false );
}

void TipController::gotIt()
{
  if( m_currentTipId.isEmpty() )
    return;
  QStringList seen = seenIds();
  if( !seen.contains( m_currentTipId ) )
  {
    seen.append( m_currentTipId );
    m_settings.setValue( QLatin1String( c_seenKey ), seen );
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "seen" << m_currentTipId;
  show( QString(), false );
}

void TipController::noMoreTips()
{
  setEnabled( false );
}

void TipController::showNow()
{
  const bool asked_before = m_askedNow;
  m_askedNow = true;
  bool all_seen = false;
  const QString tip_id = TipSchedule::onDemand( m_tipIds, seenIds(), &all_seen );
  show( tip_id, all_seen );
  if( !asked_before )
    emit currentTipChanged(); // the same tip, hidden for want of room, is on screen now
}

void TipController::show( const QString& tip_id, bool all_seen )
{
  if( m_currentTipId == tip_id && m_allSeen == all_seen )
    return;
  m_currentTipId = tip_id;
  m_allSeen = all_seen;
  if( tip_id.isEmpty() )
    m_askedNow = false;
  emit currentTipChanged();
}

QStringList TipController::seenIds() const
{
  return m_settings.value( QLatin1String( c_seenKey ) ).toStringList();
}
