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


#ifndef MM_CORESTATENETWORK_H
#define MM_CORESTATENETWORK_H

#include "AnnounceConfig.h"
#include "ConnectionTestStep.h"
#include "FirewallWatcher.h"
#include "JoinedNetwork.h"
#include "NetworkClassification.h"
#include "SearchDistance.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QUuid>

class Core;

/**
 * @class CoreStateNetwork
 * @brief The networks this installation is on and how each is classified, the firewall's verdict, how far a search looks, and the connection test under way.
 *
 * One domain of CoreState. The getters keep Core's own names.
 *
 * **Deliberately no secret**: names, ids, categories, addresses, dates and
 * flags only. The network password and anything derived from it stay in
 * Core and the secret store; a change that needs them is asked of Core.
 *
 * **Deliberately rebuilt whole when told**: a few networks and seven
 * steps, copied, never patched. The verify mode compares a turn that did
 * not mark the domain with a whole rebuild.
 */
class CoreStateNetwork
{
public:
  CoreStateNetwork() = default;

  /** @brief Reads Core as it is now. */
  [[nodiscard]] static CoreStateNetwork fromCore( const Core& core );

  /** @brief NetworkClassifier::joinedNetworks(). */
  [[nodiscard]] inline const QList<JoinedNetwork>& joinedNetworks() const noexcept;

  /** @brief NetworkClassifier::classifications(), in no particular order. */
  [[nodiscard]] inline const QList<NetworkClassification>& classifications() const noexcept;

  /** @brief NetworkClassifier::classification(): the row for network_id; one with a null rowId for none. */
  [[nodiscard]] NetworkClassification classification( const QString& network_id ) const;

  /** @brief FirewallWatcher::verdict(). */
  [[nodiscard]] inline FirewallWatcher::Verdict firewallVerdict() const noexcept;

  /** @brief FirewallWatcher::reason(). */
  [[nodiscard]] inline FirewallWatcher::Reason firewallReason() const noexcept;

  /** @brief FirewallWatcher::isCertain(). */
  [[nodiscard]] inline bool firewallIsCertain() const noexcept;

  /** @brief FirewallWatcher::allowedAppsFileName(). */
  [[nodiscard]] inline const QString& firewallAllowedAppsFileName() const noexcept;

  /** @brief FirewallWatcher::programPath(), native separators. */
  [[nodiscard]] inline const QString& firewallProgramPath() const noexcept;

  /** @brief The facts' isAdministrator: false also while nothing was read. */
  [[nodiscard]] inline bool firewallIsAdministrator() const noexcept;

  /** @brief The facts' otherCopyPaths: rows of the same name in "Allowed apps" for other files. */
  [[nodiscard]] inline const QStringList& firewallOtherCopyPaths() const noexcept;

  /** @brief FirewallWatcher::isDisproved(): a peer that came in set the verdict aside. */
  [[nodiscard]] inline bool isFirewallDisproved() const noexcept;

  /** @brief Core::announceConfig(). */
  [[nodiscard]] inline const AnnounceConfig& announceConfig() const noexcept;

  /** @brief Core::unansweredRunAddresses(). */
  [[nodiscard]] inline int unansweredRunAddresses() const noexcept;

  /** @brief Core::searchDistance(). */
  [[nodiscard]] inline SearchDistance searchDistance() const noexcept;

  /** @brief Core::searchesBeyondOwnNetwork(). */
  [[nodiscard]] inline bool searchesBeyondOwnNetwork() const noexcept;

  /** @brief ConnectionTestRunner::isRunning(). */
  [[nodiscard]] inline bool isConnectionTestRunning() const noexcept;

  /** @brief ConnectionTestRunner::testId(): the last test started; null before the first. */
  [[nodiscard]] inline const QUuid& connectionTestId() const noexcept;

  /** @brief ConnectionTestRunner::host(). */
  [[nodiscard]] inline const QString& connectionTestHost() const noexcept;

  /** @brief ConnectionTestRunner::port(). */
  [[nodiscard]] inline quint16 connectionTestPort() const noexcept;

  /** @brief ConnectionTestRunner::steps(). */
  [[nodiscard]] inline const QList<ConnectionTestStep>& connectionTestSteps() const noexcept;

  /** @brief ConnectionTestRunner::cause(). */
  [[nodiscard]] inline const QString& connectionTestCause() const noexcept;

  /** @brief What differs from whole, one name per field: empty when the two are the same. */
  [[nodiscard]] QStringList differences( const CoreStateNetwork& whole ) const;

private:
  QList<JoinedNetwork> m_joinedNetworks;
  QList<NetworkClassification> m_classifications;
  FirewallWatcher::Judgement m_firewallJudgement;
  QString m_firewallAllowedAppsFileName;
  QString m_firewallProgramPath;
  bool m_firewallIsAdministrator{ false };
  QStringList m_firewallOtherCopyPaths;
  bool m_firewallDisproved{ false };
  AnnounceConfig m_announceConfig;
  SearchDistance m_searchDistance{ SearchDistance::Near };
  int m_unansweredRunAddresses{ 0 };
  bool m_searchesBeyondOwnNetwork{ false };
  bool m_connectionTestRunning{ false };
  QUuid m_connectionTestId;
  QString m_connectionTestHost;
  quint16 m_connectionTestPort{ 0 };
  QList<ConnectionTestStep> m_connectionTestSteps;
  QString m_connectionTestCause;
};

inline const QList<JoinedNetwork>& CoreStateNetwork::joinedNetworks() const noexcept { return m_joinedNetworks; }
inline const QList<NetworkClassification>& CoreStateNetwork::classifications() const noexcept { return m_classifications; }
inline FirewallWatcher::Verdict CoreStateNetwork::firewallVerdict() const noexcept { return m_firewallJudgement.verdict; }
inline FirewallWatcher::Reason CoreStateNetwork::firewallReason() const noexcept { return m_firewallJudgement.reason; }
inline bool CoreStateNetwork::firewallIsCertain() const noexcept { return m_firewallJudgement.isCertain; }
inline const QString& CoreStateNetwork::firewallAllowedAppsFileName() const noexcept { return m_firewallAllowedAppsFileName; }
inline const QString& CoreStateNetwork::firewallProgramPath() const noexcept { return m_firewallProgramPath; }
inline bool CoreStateNetwork::firewallIsAdministrator() const noexcept { return m_firewallIsAdministrator; }
inline const QStringList& CoreStateNetwork::firewallOtherCopyPaths() const noexcept { return m_firewallOtherCopyPaths; }
inline bool CoreStateNetwork::isFirewallDisproved() const noexcept { return m_firewallDisproved; }
inline const AnnounceConfig& CoreStateNetwork::announceConfig() const noexcept { return m_announceConfig; }
inline SearchDistance CoreStateNetwork::searchDistance() const noexcept { return m_searchDistance; }
inline int CoreStateNetwork::unansweredRunAddresses() const noexcept { return m_unansweredRunAddresses; }
inline bool CoreStateNetwork::searchesBeyondOwnNetwork() const noexcept { return m_searchesBeyondOwnNetwork; }
inline bool CoreStateNetwork::isConnectionTestRunning() const noexcept { return m_connectionTestRunning; }
inline const QUuid& CoreStateNetwork::connectionTestId() const noexcept { return m_connectionTestId; }
inline const QString& CoreStateNetwork::connectionTestHost() const noexcept { return m_connectionTestHost; }
inline quint16 CoreStateNetwork::connectionTestPort() const noexcept { return m_connectionTestPort; }
inline const QList<ConnectionTestStep>& CoreStateNetwork::connectionTestSteps() const noexcept { return m_connectionTestSteps; }
inline const QString& CoreStateNetwork::connectionTestCause() const noexcept { return m_connectionTestCause; }

#endif // MM_CORESTATENETWORK_H
