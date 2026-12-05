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

#include "FirewallNotice.h"

#include "CoreClient.h"
#include "Log.h"
#include "SmartFirewallJudge.h"

#include <QSettings>

namespace
{
constexpr auto c_hiddenSettingsKey = "Network/FirewallNoticeHiddenFor";
}

FirewallNotice::FirewallNotice( CoreClient& client, QSettings& settings, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_settings( settings )
{
  setObjectName( QStringLiteral( "FirewallNotice" ) );
  connect( &m_client, &CoreClient::firewallVerdictChanged, this, &FirewallNotice::refresh );
  refresh();
}

bool FirewallNotice::isBlocking() const
{
  return keepsOut() && !m_disproved;
}

bool FirewallNotice::keepsOut() const
{
  return m_verdict == SmartFirewallJudge::verdictName( SmartFirewallJudge::Verdict::Blocked )
         || m_verdict == SmartFirewallJudge::verdictName( SmartFirewallJudge::Verdict::ThirdParty )
         || m_verdict == SmartFirewallJudge::verdictName( SmartFirewallJudge::Verdict::Policy );
}

bool FirewallNotice::isShownOnTop() const
{
  return m_verdict.isEmpty() || m_settings.value( QLatin1String( c_hiddenSettingsKey ) ).toString() != m_verdict;
}

void FirewallNotice::setShownOnTop( bool shown )
{
  if( shown == isShownOnTop() || ( !shown && !keepsOut() ) )
    return;
  if( shown )
    m_settings.remove( QLatin1String( c_hiddenSettingsKey ) );
  else
    m_settings.setValue( QLatin1String( c_hiddenSettingsKey ), m_verdict );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the firewall's banner is" << ( shown ? "shown" : "not shown" ) << "while the verdict is" << m_verdict;
  emit shownOnTopChanged();
  if( shown )
    m_closedVerdict.clear(); // brought back from Settings: shown now, not only at the next start
  updateDue();
}

void FirewallNotice::close()
{
  if( !m_due )
    return;
  m_closedVerdict = m_verdict;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the firewall's banner is closed while the verdict" << m_verdict << "lasts in this run";
  updateDue();
}

void FirewallNotice::refresh()
{
  const SmartFirewallJudge::Verdict verdict = m_client.state().network().firewallVerdict();
  const QString name = SmartFirewallJudge::verdictName( verdict ); // empty while nothing is read
  const bool disproved = m_client.state().network().isFirewallDisproved();
  if( name == m_verdict && disproved == m_disproved )
    return;
  m_disproved = disproved;
  if( name == m_verdict )
  {
    emit verdictChanged();
    updateDue();
    return;
  }
  const bool shown_before = isShownOnTop();
  m_verdict = name;
  if( !name.isEmpty() && name != m_closedVerdict )
    m_closedVerdict.clear(); // another verdict read: if the closed one comes back, it is said again
  if( ( verdict == SmartFirewallJudge::Verdict::Allowed || verdict == SmartFirewallJudge::Verdict::Open )
      && m_settings.contains( QLatin1String( c_hiddenSettingsKey ) ) )
  {
    m_settings.remove( QLatin1String( c_hiddenSettingsKey ) ); // let through now: a block that comes back is news
    qCDebug( lcUi ) << qPrintable( objectName() ) << "forgets the hidden firewall's banner: the firewall lets BeeBEEP through";
  }
  emit verdictChanged();
  if( shown_before != isShownOnTop() )
    emit shownOnTopChanged();
  updateDue();
}

void FirewallNotice::updateDue()
{
  const bool due = isBlocking() && isShownOnTop() && m_closedVerdict != m_verdict;
  if( due == m_due )
    return;
  m_due = due;
  emit dueChanged();
}
