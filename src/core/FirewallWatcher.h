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
 */
class FirewallWatcher : public QObject
{
  Q_OBJECT
public:
  using Verdict = SmartFirewallJudge::Verdict;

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

  [[nodiscard]] Verdict verdict() const noexcept;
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
   * English, as every log line. Blocked names the profiles and whether a
   * block rule was read (the prompt refused or cancelled) or none at all
   * (the portable zip, the prompt never answered).
   * @param verdict The verdict judged; only Blocked, Policy and ThirdParty have a warning.
   * @param facts The facts the verdict was judged from: their profiles, and for Blocked whether a block rule was read.
   * @param program_file The executable's file name, as Windows' rules name it.
   */
  [[nodiscard]] static QString verdictWarning( Verdict verdict, const FirewallFacts& facts, const QString& program_file );

public slots:
  /** @brief Our listener is up on this TCP port: from now on a read tells the truth. Reads at once. */
  void onListening( quint16 tcp_port );
  /** @brief Reads again (the networks changed, or the person asked); nothing before onListening(). */
  void recheck();
  /**
   * @brief One read with no listener up, so that the verdict can be PromptComes while the person can still read about it.
   *
   * Windows' question dims the screen and takes every input, so whatever
   * explains it must come first. The verdict stands until onListening()'s
   * read replaces it; nothing once we listen, or while a read runs.
   */
  void readBeforeListening();

signals:
  /** @brief Emitted after a read whose verdict differs from the one before; verdict() and facts() are the new ones. */
  void verdictChanged();

private:
  void startRead();
  void onReadFinished();
  /** @brief The verdict to report for what was judged: a Blocked while Windows' question is pending stays PromptComes. */
  [[nodiscard]] Verdict heldBack( Verdict judged );
  void onQuestionWaitOver();
  [[nodiscard]] static bool isShownToThePerson( Verdict verdict ) noexcept;

  FirewallProbeInterface* mp_probe = nullptr;
  QString m_programPath;
  quint16 m_tcpPort = 0;
  quint16 m_udpPort = 0;
  bool m_isListening = false;
  bool m_isReadAgainAsked = false; /**< A recheck came while a read was running: one more read after it. */
  bool m_isQuestionPending = false;
  bool m_isQuestionWaitOver = false; /**< The wait ran out for this listen: a Blocked is believed until the next listen. */

  HandedFutureWatcher<FirewallFacts> m_read;
  QTimer m_recheckTimer;
  QTimer m_questionTimer;

  FirewallFacts m_facts;
  Verdict m_verdict = Verdict::Unknown;
};

#endif // MM_FIREWALLWATCHER_H
