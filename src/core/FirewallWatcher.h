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

#ifndef MM_FIREWALLWATCHER_H
#define MM_FIREWALLWATCHER_H

#include "FirewallFacts.h"
#include "HandedFutureWatcher.h"
#include "JoinedNetwork.h"
#include "SmartFirewallJudge.h"

#include <QObject>
#include <QString>
#include <QTimer>

class FirewallProbeInterface;

/**
 * @class FirewallWatcher
 * @brief Keeps the firewall's current verdict on BeeBEEP's inbound traffic: reads the facts off this thread, judges them, says when the verdict changes.
 *
 * Owned by Core, fed by an externally owned FirewallProbeInterface
 * (CoreServices sets the real FirewallProbe on Windows; elsewhere, and in
 * a bare-Core unit test, there is none and the verdict stays Unknown).
 * SmartFirewallJudge decides; this only asks and remembers.
 *
 * **Nothing is read before our listener is up**: Windows writes its pair of
 * block rules for a program the moment the program first listens, so a
 * read made earlier describes a firewall that is about to change. The
 * first read follows onListening(); a listen that never succeeded asks
 * for no verdict at all -- nobody could reach us anyway, and the verdict
 * stays Unknown. The one exception is asked for by name:
 * readBeforeListening(), for the welcome, whose whole question is whether
 * that change is about to happen.
 *
 * **When it reads again**: when the networks this machine is on change
 * (another network is another profile: a Public Wi-Fi after a Private
 * cable), when asked (recheck(), e.g. the person searching again), and,
 * only while the verdict is one the person is shown, every
 * c_recheckIntervalMsecs -- so a tick given in Windows' own window clears
 * the notice by itself. A verdict nobody is shown (Unknown, Open,
 * Allowed) is never polled.
 *
 * **One read at a time, on a pool thread** (tens of milliseconds over a
 * few hundred rules): a recheck asked while a read runs is remembered and
 * runs once after it, never twice in parallel.
 *
 * **Deliberately "PromptComes" while Windows is still asking**: Windows
 * writes its block pair the moment the question opens, so the first read
 * after the listen judges Blocked while the person has not answered yet --
 * and a person who then chooses Allow must never be told "refused". When
 * the verdict before the listen was PromptComes (no rule at all for this
 * path), a Blocked that follows is held back as PromptComes, the question
 * pending (isQuestionPending()), read again every
 * c_questionRecheckIntervalMsecs, until the rules turn to anything but a
 * block (Allow answered) or c_questionWaitMsecs pass (Cancel, or no
 * answer: the pair stays) -- then Blocked, as any read would say. The
 * prompt's own window is not read: it belongs to Windows, its title is
 * localized, and the rules say all that matters.
 *
 * **The why beside the verdict**: reason() and isCertain() come with every
 * verdict (SmartFirewallJudge::judgeWithReason()); a Blocked held back as
 * PromptComes has no reason. The facts are judged with lanProfiles set to
 * the profiles of the networks BeeBEEP looks for peers on
 * (setLanProfiles()), so a block on a VPN's or a virtual adapter's profile
 * alone is "may be blocking".
 *
 * **A verdict that keeps peers out is set aside by a peer that came in**
 * (isDisproved()): the rules read are what Windows says, and a real
 * BeeBEEP handshake on a link a peer of a joined network opened to us
 * proves that, on this network, something lets peers in after all -- a
 * rule read wrong, another program's, a profile we cannot tell. Blocked,
 * ThirdParty and Policy alike: a peer that got in disproves "may" as much
 * as "is". **Only with one joined network**: the verdict is per profile,
 * and with two networks which one let the peer in is not known, so the
 * link is only logged. **It lasts until the networks or their category
 * change (forgetDisproof()), or a read gives another verdict**; a recheck
 * that reads the same rules keeps it. Never kept across a start.
 */
class FirewallWatcher : public QObject
{
  Q_OBJECT
public:
  using Verdict = SmartFirewallJudge::Verdict;
  using Reason = SmartFirewallJudge::Reason;
  using Judgement = SmartFirewallJudge::Judgement;

  explicit FirewallWatcher( QObject* parent = nullptr );
  /** @brief Waits for a read still running: it uses the probe, which only lives as long as this watcher is told. */
  ~FirewallWatcher() override;

  FirewallWatcher( const FirewallWatcher& ) = delete;
  FirewallWatcher& operator=( const FirewallWatcher& ) = delete;
  FirewallWatcher( FirewallWatcher&& ) = delete;
  FirewallWatcher& operator=( FirewallWatcher&& ) = delete;

  /**
   * @brief Sets the probe and the program it asks about; not owned, must outlive this object (or be reset to nullptr first, which waits for a read still running).
   * @param probe Asked about the firewall; null waits for a read still running and then reads nothing.
   * @param program_path This program's full path, as the firewall's rules name it.
   */
  void setProbe( FirewallProbeInterface* probe, const QString& program_path );
  /** @brief Sets the UDP port discovery uses (the TCP port comes with onListening()). */
  void setDiscoveryPort( quint16 udp_port ) noexcept;

  /** @brief Sets the profile bits of the networks BeeBEEP looks for peers on (lanProfilesOf()); used from the next read on. */
  void setLanProfiles( int profiles ) noexcept;

  /** @brief The profile bits the firewall gives these networks: each one's system category mapped by FirewallFacts::profilesOfCategory(); 0 for none. */
  [[nodiscard]] static int lanProfilesOf( const QList<JoinedNetwork>& networks );

  [[nodiscard]] Verdict verdict() const noexcept;

  /** @brief Why the verdict is Blocked; None for every other verdict. */
  [[nodiscard]] Reason reason() const noexcept;

  /** @brief False when the verdict is Blocked but only "may be blocking" (SmartFirewallJudge's description). */
  [[nodiscard]] bool isCertain() const noexcept;

  /** @brief The program's full path the rules are compared with, as setProbe() gave it. */
  [[nodiscard]] const QString& programPath() const noexcept;

  /** @brief True while a peer that came in set aside a verdict that keeps peers out (Blocked, ThirdParty, Policy): until the networks change or a read gives another verdict. */
  [[nodiscard]] bool isDisproved() const noexcept { return m_isDisproved; }
  /** @brief The facts the current verdict was judged from; isRead false before the first read. */
  [[nodiscard]] const FirewallFacts& facts() const noexcept;
  /**
   * @brief The file name "Allowed apps" lists this program under; empty when it lists the installer's rule, or nothing was read.
   * @see FirewallFacts::hasInstallerRule()
   */
  [[nodiscard]] QString allowedAppsFileName() const;
  /** @brief True while the verdict is one the person is shown, so it is read again every c_recheckIntervalMsecs. */
  [[nodiscard]] bool isRecheckScheduled() const noexcept;
  /** @brief True while Windows' question is open as far as the rules tell: a Blocked held back as PromptComes. */
  [[nodiscard]] bool isQuestionPending() const noexcept;
  /** @brief How long a Blocked that follows PromptComes is held back; c_questionWaitMsecs unless a test shortens it. */
  void setQuestionWaitMsecs( int msecs );

  /** @brief How often a verdict the person is shown is read again, so that a fix made in the system's settings shows at once. */
  static constexpr int c_recheckIntervalMsecs = 10000;
  /** @brief How long Windows' question is given before its block pair is believed: Cancel and no answer both leave the pair. */
  static constexpr int c_questionWaitMsecs = 60000;
  /** @brief How often the rules are read while the question is pending, so that Allow shows within a second. */
  static constexpr int c_questionRecheckIntervalMsecs = 1000;

  /**
   * @brief The log's warning for a verdict that keeps peers from connecting in, phrased from the facts read; empty for any other.
   *
   * English, as every log line. Blocked names the profiles and its why;
   * an uncertain one says "may block".
   * @param judgement The verdict judged, with its why; only Blocked, Policy and ThirdParty have a warning.
   * @param facts The facts the verdict was judged from: their profiles.
   * @param program_file The executable's file name, as Windows' rules name it.
   */
  [[nodiscard]] static QString verdictWarning( const Judgement& judgement, const FirewallFacts& facts, const QString& program_file );

public slots:
  /** @brief Our listener is up on this TCP port: from now on a read tells the truth. Reads at once. */
  void onListening( quint16 tcp_port );
  /** @brief Reads again (the networks changed, or the person asked); nothing before onListening(). */
  void recheck();
  /**
   * @brief A peer of a joined network opened a link to us and its handshake completed: sets aside a verdict that keeps peers out, when this machine is on one network; with more, only logs it.
   * @param peer_host The peer's address on the link.
   * @param local_host Ours on the link.
   * @param joined_networks How many networks this machine is on now.
   */
  void noteInboundLink( const QString& peer_host, const QString& local_host, int joined_networks );
  /** @brief The networks or their category changed: another profile, so a verdict set aside holds again until a peer comes in on it. */
  void forgetDisproof();
  /**
   * @brief One read with no listener up, so that the verdict can be PromptComes while the person can still read about it.
   *
   * Windows' question dims the screen and takes every input, so whatever
   * explains it must come first. The verdict stands until onListening()'s
   * read replaces it; nothing once we listen, or while a read runs.
   */
  void readBeforeListening();

signals:
  /** @brief Emitted after a read whose verdict, reason, certainty, administrator or other copies differ from the one before (verdict() and facts() are the new ones), and when isDisproved() changes. */
  void verdictChanged();

private:
  void startRead();
  void onReadFinished();
  /** @brief The verdict to report for what was judged: a Blocked while Windows' question is pending stays PromptComes. */
  [[nodiscard]] Verdict heldBack( Verdict judged );
  void onQuestionWaitOver();
  [[nodiscard]] static bool isShownToThePerson( Verdict verdict ) noexcept;
  /** @brief Blocked, ThirdParty or Policy: what a peer that came in disproves. */
  [[nodiscard]] static bool keepsPeersOut( Verdict verdict ) noexcept;

  FirewallProbeInterface* mp_probe = nullptr;
  QString m_programPath;
  quint16 m_tcpPort = 0;
  quint16 m_udpPort = 0;
  int m_lanProfiles = 0;
  bool m_isListening = false;
  bool m_isReadAgainAsked = false; /**< A recheck came while a read was running: one more read after it. */
  bool m_isQuestionPending = false;
  bool m_isQuestionWaitOver = false; /**< The wait ran out for this listen: a Blocked is believed until the next listen. */

  HandedFutureWatcher<FirewallFacts> m_read;
  QTimer m_recheckTimer;
  QTimer m_questionTimer;

  FirewallFacts m_facts;
  Judgement m_judgement;
  bool m_isDisproved = false;
  bool m_isUndecidedInboundLogged = false; /**< A peer came in while on several networks: said once until the networks or the verdict change. */
};

#endif // MM_FIREWALLWATCHER_H
