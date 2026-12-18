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


#ifndef MM_FIRSTCONTACTCONTROLLER_H
#define MM_FIRSTCONTACTCONTROLLER_H

#include <QList>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include <functional>

class CoreClient;
struct JoinedNetwork;

/**
 * @class FirstContactController
 * @brief What the Users tab tells someone who has met nobody yet: how long BeeBEEP has been looking, and this device's own address.
 *
 * The first device of every new office is alone, so an empty Users list
 * explains itself in two times: at once "BeeBEEP is looking...", and once
 * looking() has been false for a while, the likeliest causes and the two
 * ways out ("Search again", "Add a user"). Which of the two to show, and
 * whether the person counts as a newcomer at all (nobody listed), is the
 * screen's; this class owns the clock and the address.
 *
 * **Deliberately the address BeeBEEP announces on**: chooseShownAddress()
 * reads the networks the presence datagrams leave from
 * (LocalNetworks::joinedNetworks(): up, running, not virtual -- a VPN or
 * a container bridge is never shown), IPv4 only, the cable before the
 * Wi-Fi. A device on two networks shows the first; ownAddresses() keeps
 * them all, for a screen that would show more than one.
 *
 * It also carries the distance control under "Search again": the step the
 * person chose last (Core::searchDistance(), the next search's default) and
 * what each step would cover from here (SmartUnicastAnnounce::searchReach()),
 * read again whenever the networks or the `[Scaling]` numbers change.
 *
 * **Deliberately looking while a system question is open, and the
 * patience counted from its end**: a question the system puts about
 * BeeBEEP's network (Windows Firewall's, today the only one that can be
 * read -- macOS cannot read its own Local Network answer) dims the screen
 * and takes every input, so the time under it is time nobody saw. While
 * isSystemQuestionPending(), looking() stays true; when the question ends
 * the patience starts again, so "BeeBEEP is looking..." is what the person
 * returns to, and the causes come patienceMsecs after that. The fact is
 * given: the firewall's verdict PromptComes once we listen
 * (FirewallWatcher's question pending), set here from the published state.
 */
class FirstContactController : public QObject
{
  Q_OBJECT
  /** @brief True for patienceMsecs after the start, a new address, or restart(), and while a search somebody asked for runs: the first time, "looking"; false, the second, "not found yet". */
  Q_PROPERTY( bool looking READ isLooking NOTIFY lookingChanged )
  /** @brief This device's address as a colleague would type it; empty when no network gives one. */
  Q_PROPERTY( QString ownAddress READ ownAddress NOTIFY ownAddressChanged )
  /** @brief Every address chooseShownAddress() ranks, the shown one first. */
  Q_PROPERTY( QStringList ownAddresses READ ownAddresses NOTIFY ownAddressChanged )
  /** @brief ownAddress() up to its last dot ("192.168.1.") when its network is a /24, so "Add a user" needs only the last number; empty otherwise. */
  Q_PROPERTY( QString ownSubnetPrefix READ ownSubnetPrefix NOTIFY ownAddressChanged )
  /** @brief The UDP port the presence datagrams use, for a firewall to let through beside the listening one. */
  Q_PROPERTY( int discoveryPort READ discoveryPort CONSTANT )
  /** @brief What the system's firewall does to our inbound traffic: SmartFirewallJudge's word ("blocked", "thirdParty", ...), empty while unknown (and on every system but Windows). */
  Q_PROPERTY( QString firewallVerdict READ firewallVerdict NOTIFY firewallVerdictChanged )
  /** @brief The word for this program in Windows' "Allowed apps": its file's name, or the application's where the installer's rule is the row (or nothing was read). */
  Q_PROPERTY( QString firewallRowName READ firewallRowName NOTIFY firewallVerdictChanged )
  /** @brief Why the verdict is "blocked": SmartFirewallJudge's reason word ("blockAll", "blockRule", "noRule", "ruleDisabled", "ruleOtherProfile", "oneProtocol"); empty for every other verdict. */
  Q_PROPERTY( QString firewallReason READ firewallReason NOTIFY firewallVerdictChanged )
  /** @brief False when "blocked" only may be blocking: on a profile none of our networks is on, or past an allow rule for every program. */
  Q_PROPERTY( bool firewallCertain READ isFirewallCertain NOTIFY firewallVerdictChanged )
  /** @brief True when this account can change the firewall with a confirmation; false: Windows asks for an administrator's password (also while nothing was read). */
  Q_PROPERTY( bool firewallAdministrator READ isFirewallAdministrator NOTIFY firewallVerdictChanged )
  /** @brief This program's full path as the firewall's rules name it, native separators: what "Details..." shows for its row. */
  Q_PROPERTY( QString firewallProgramPath READ firewallProgramPath NOTIFY firewallVerdictChanged )
  /** @brief How many other files of this program's name inbound rules name: more rows of the same name in "Allowed apps". */
  Q_PROPERTY( int firewallOtherCopies READ firewallOtherCopies NOTIFY firewallVerdictChanged )
  /** @brief Why "blocked" is, for the person: the sentences firewallWhyFor() makes of the facts; empty for every other verdict. */
  Q_PROPERTY( QString firewallWhy READ firewallWhy NOTIFY firewallVerdictChanged )
  /** @brief The way out when it is not Allowed apps ("Block all incoming connections": Windows Security's switch); empty: the usual one. */
  Q_PROPERTY( QString firewallWayOut READ firewallWayOut NOTIFY firewallVerdictChanged )
  /** @brief The addresses the last finished own-subnet run asked when nobody answered; 0 otherwise (Core::unansweredRunAddresses()). */
  Q_PROPERTY( int unansweredRunAddresses READ unansweredRunAddresses NOTIFY unansweredRunAddressesChanged )
  /** @brief How far "Search again" looks: 0 Near, 1 Medium, 2 Far (SearchDistance); remembered, so the next search starts from it. */
  Q_PROPERTY( int searchDistance READ searchDistance WRITE setSearchDistance NOTIFY searchDistanceChanged )
  /** @brief One map per distance, Near first: `seconds` (about how long its run takes) and `beyondOwnNetwork` (it looks in the networks next to ours). */
  Q_PROPERTY( QVariantList searchSteps READ searchSteps NOTIFY searchStepsChanged )
  /** @brief False when no step reaches further than Near from here (a /24 with the crossing forbidden, no IPv4 network, no own-subnet run): the control is not shown. */
  Q_PROPERTY( bool searchDistanceMatters READ searchDistanceMatters NOTIFY searchStepsChanged )

public:
  /** @brief How long the first time lasts. */
  static constexpr int c_defaultPatienceMsecs = 15000;

  /**
   * @brief Starts looking at once.
   * @param core_client Must outlive this controller.
   * @param patience_msecs How long looking() stays true after each start; tests pass a short one.
   * @param parent Optional QObject parent.
   */
  explicit FirstContactController( CoreClient& core_client, int patience_msecs = c_defaultPatienceMsecs, QObject* parent = nullptr );

  [[nodiscard]] bool isLooking() const;
  /** @brief True while a system question about BeeBEEP's network is open (Windows Firewall's, today). */
  [[nodiscard]] bool isSystemQuestionPending() const noexcept;
  /** @brief Gives the fact: while true looking() stays true; turned false, the patience starts again from now. */
  void setSystemQuestionPending( bool pending );
  [[nodiscard]] const QString& ownAddress() const noexcept;
  [[nodiscard]] const QStringList& ownAddresses() const noexcept;
  [[nodiscard]] QString ownSubnetPrefix() const;
  [[nodiscard]] int discoveryPort() const noexcept;
  [[nodiscard]] QString firewallVerdict() const;
  [[nodiscard]] QString firewallRowName() const;
  [[nodiscard]] QString firewallReason() const;
  [[nodiscard]] bool isFirewallCertain() const;
  [[nodiscard]] bool isFirewallAdministrator() const;
  [[nodiscard]] QString firewallProgramPath() const;
  [[nodiscard]] int firewallOtherCopies() const;
  [[nodiscard]] QString firewallWhy() const;
  [[nodiscard]] QString firewallWayOut() const;

  /**
   * @struct FirewallWhyFacts
   * @brief What firewallWhyFor() words: the published facts, so that every case is a test row with no Core behind it.
   */
  struct FirewallWhyFacts
  {
    QString verdict;
    QString reason;
    bool isCertain{ true };
    bool isAdministrator{ false };
    int otherCopies{ 0 };
    QString rowName;      /**< How "Allowed apps" names this program's row: the file's name, or the application's for the installer's rule. */
    QString programPath;  /**< What "Details..." shows for this program's row. */
  };

  /**
   * @brief The sentences on why the firewall blocks, in this order: how sure, the reason, who can change it, which row.
   *
   * Empty for every verdict but "blocked". The row's sentence only when
   * Allowed apps lists other rows of the same file name, the one
   * case where its name alone does not find it; the administrator's when
   * this account is not one, since Windows then asks for another person's
   * password.
   */
  [[nodiscard]] static QString firewallWhyFor( const FirewallWhyFacts& facts );
  /** @brief Core::unansweredRunAddresses(), as published. */
  [[nodiscard]] int unansweredRunAddresses() const;
  [[nodiscard]] int searchDistance() const;
  [[nodiscard]] inline const QVariantList& searchSteps() const noexcept { return m_searchSteps; }
  [[nodiscard]] inline bool searchDistanceMatters() const noexcept { return m_searchDistanceMatters; }

  /** @brief Remembers distance as the next searches' default (Core::setSearchDistance()); a value out of range is ignored. */
  void setSearchDistance( int distance );

  /** @brief Looking again from now: "Search again" pressed. The firewall is read again too: the person may just have changed it. */
  Q_INVOKABLE void restart();

  /**
   * @brief Opens the system's window where the person can do something about the current verdict; false when there is none.
   *
   * Blocked: Windows' "Allowed apps" (it opens for anyone; changing a tick
   * asks for an administrator) -- but Windows Security's firewall page when
   * "Block all incoming connections" is the reason, since no tick in
   * "Allowed apps" lets anything in then. Another firewall: Windows
   * Security's firewall page, which names it. An administrator's policy:
   * nothing a person can open.
   */
  Q_INVOKABLE bool openFirewallSettings();

  /**
   * @enum FirewallWindow
   * @brief Which system window openFirewallSettings() opens for a verdict.
   */
  enum class FirewallWindow
  {
    None,
    AllowedApps,
    WindowsSecurity
  };

  /** @brief The window for a verdict's word and its reason's: the one choice openFirewallSettings() makes, testable without opening anything. */
  [[nodiscard]] static FirewallWindow firewallWindowFor( const QString& verdict, const QString& reason = QString() ) noexcept;

  /**
   * @brief The IPv4 addresses of networks, ranked: a cable first, then a Wi-Fi, then the rest, each group in networks' order.
   * @param networks What LocalNetworks::joinedNetworks() holds.
   * @param type_of The kind of the interface with that QNetworkInterface::index().
   * @return One entry per address, its prefix length with it; empty when no network has an IPv4 address.
   */
  [[nodiscard]] static QList<QNetworkAddressEntry> rankShownAddresses( const QList<JoinedNetwork>& networks,
                                                                      const std::function<QNetworkInterface::InterfaceType( int )>& type_of );

signals:
  void lookingChanged();
  void ownAddressChanged();
  void firewallVerdictChanged();
  void unansweredRunAddressesChanged();
  void searchDistanceChanged();
  void searchStepsChanged();

private:
  /** @brief Reads the joined networks again; a new shown address starts looking again, a refresh that changes nothing does not. */
  void refreshAddresses();

  /** @brief Works out again what each distance would cover from the joined networks; says so only when something changed. */
  void refreshSearchSteps();

  CoreClient& m_coreClient;
  QTimer m_patienceTimer;
  bool m_isSearching{ false }; /**< A search somebody asked for is running: looking() as long as it does. */
  bool m_isSystemQuestionPending{ false };
  QList<QNetworkAddressEntry> m_ranked;
  QString m_ownAddress;
  QStringList m_ownAddresses;
  QVariantList m_searchSteps;
  bool m_searchDistanceMatters{ false };
};

#endif // MM_FIRSTCONTACTCONTROLLER_H
