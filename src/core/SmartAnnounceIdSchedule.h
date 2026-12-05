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


#ifndef MM_SMARTANNOUNCEIDSCHEDULE_H
#define MM_SMARTANNOUNCEIDSCHEDULE_H

#include "AnnounceId.h"

#include <QString>
#include <QStringList>

#include <functional>
#include <map>

/**
 * @class SmartAnnounceIdSchedule
 * @brief Which anonymous Announce id each scope uses now, which one follows it, and when it takes over.
 *
 * A scope is a network we have joined (its key, as the classifier names
 * it) or unicastScope(), the runs to listed hosts, saved addresses and
 * subnet lines: **one id per scope**, so two networks at once never share
 * one and a routed recipient cannot tie the unicast id to a LAN's.
 *
 * **A new id, and a new next one, for every scope**: at renewAll() (a
 * start of the network) and whenever the set of scopes changes (we joined
 * or left a network: a device that moves takes nothing along). Otherwise
 * each scope rotates on its own after its period, jittered as the
 * renewals are: the next id takes over and a new next is made.
 *
 * **The next id exists a whole period ahead**: the binding a linked
 * contact gets carries it, so a contact recognises our first Announce
 * under it without a dial.
 *
 * Pure: the clock, the random draw and the id factory are given.
 */
class SmartAnnounceIdSchedule
{
public:
  using MonotonicClock = std::function<qint64()>;
  using RandomBelow = std::function<quint32( quint32 bound )>;
  using IdFactory = std::function<AnnounceId()>;

  /** @brief The scope of the unicast runs. */
  [[nodiscard]] static QString unicastScope();

  SmartAnnounceIdSchedule( MonotonicClock clock, RandomBelow random, IdFactory factory = &AnnounceId::fresh );

  /**
   * @brief The period of an id and its jitter, read at the next draw.
   * @param period_secs The longest an id lives (`[Scaling] announceIdPeriodSecs`).
   * @param jitter_min_percent Each period is period_secs x random [this %, 100 %].
   */
  void setPeriod( int period_secs, int jitter_min_percent ) noexcept;

  /**
   * @brief The scopes to keep ids for.
   * @return True when the set changed: every scope then has new ids, the current and the next.
   */
  bool setScopes( const QStringList& scopes );

  /** @brief New ids for every scope: a start. */
  void renewAll();

  /** @brief Rotates each scope whose period ended; true when one did. */
  bool rotateDue();

  [[nodiscard]] QStringList scopes() const;

  /** @brief The id scope uses now; nullptr for a scope not kept. */
  [[nodiscard]] AnnounceId* current( const QString& scope );

  /** @brief The id scope uses now, to read; nullptr for a scope not kept. */
  [[nodiscard]] const AnnounceId* current( const QString& scope ) const;

  /** @brief The id that takes over from it; nullptr for a scope not kept. */
  [[nodiscard]] const AnnounceId* next( const QString& scope ) const;

  /** @brief Milliseconds before scope's next id takes over, at least 0; -1 for a scope not kept. */
  [[nodiscard]] qint64 msecsUntilRotation( const QString& scope ) const;

  /** @brief Milliseconds before the first rotation of any scope, at least 0; -1 with no scope. */
  [[nodiscard]] qint64 msecsUntilNextRotation() const;

private:
  struct Scope
  {
    AnnounceId current;
    AnnounceId next;
    qint64 rotatesAtMsecs{ 0 };
  };

  [[nodiscard]] Scope freshScope( qint64 now_msecs );
  [[nodiscard]] qint64 drawPeriodMsecs();

  MonotonicClock m_clock;
  RandomBelow m_random;
  IdFactory m_factory;
  int m_periodSecs{ 3600 };
  int m_jitterMinPercent{ 80 };
  std::map<QString, Scope> m_scopes;
};

#endif // MM_SMARTANNOUNCEIDSCHEDULE_H
