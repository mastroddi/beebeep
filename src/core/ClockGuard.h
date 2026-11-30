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


#ifndef MM_CLOCKGUARD_H
#define MM_CLOCKGUARD_H

#include <QDateTime>
#include <QString>

class QSettings;

/**
 * @class ClockGuard
 * @brief The one thing that answers "what time is it" for Core, and knows when the system clock cannot be believed.
 *
 * **Why Core does not ask the system clock directly**. A PC with a dead
 * RTC battery and no internet starts with the BIOS default date -- years
 * behind on Windows, hours or days behind on Linux, where systemd at
 * least restores the last shutdown time -- or with a clock somebody set
 * to 2099 by mistake. Every date that machine then stamps is wrong:
 * sweeps, TTLs, the times shown next to a message. Elsewhere such a clock
 * is already kept from deciding anything *for another node*; this class
 * keeps the stamps it writes for **itself** plausible.
 *
 * **The floors, and what each is worth**:
 * * **the build date, the one certain floor**: no binary runs before its
 *   own code was committed. It is HEAD's commit date, handed in from
 *   `main()` (`setBuildEpochSecs()`, 0 = none): the library never
 *   includes `Version.h`. As wide as the installed release is old, and
 *   never wrong.
 * * **the stored floor**: the newest timestamp this installation already
 *   holds and a "last time seen" persisted as it runs. Much tighter, no
 *   peer needed, but **not certain** -- both were stamped by the same
 *   clock, so one past session under a clock that was *ahead* leaves them
 *   in the future. "Now is below the stored floor" therefore means either
 *   "behind now" or "was ahead then", which is why violatedFloor() says
 *   *which* floor was broken: only the banner can put the question to the
 *   one person who knows.
 *
 * **Below a floor, now() is not the system clock but the floor plus the
 * time elapsed since start on BootClock** -- what systemd does at boot.
 * Every stamp then stays plausible and ordered after everything already
 * stored, and the error is at most the time the machine was off, never
 * decades. **Nothing of the clamp is persisted**: the next start may find
 * the clock right, and a correction that outlived its session would be a
 * second wrong clock.
 *
 * **A jump mid-session** (NTP arriving, the user typing the date) shows up
 * as the wall clock advancing differently from BootClock -- checkForJump(),
 * asked on the tick. Everything is then re-evaluated from
 * the new reading, which is how a clamp is dropped the moment it is no
 * longer needed.
 *
 * **Tolerance** (`Cleanup/ClockToleranceHours`, 24 h) is about *saying*
 * something, never about clamping: below it looksWrong() stays false and
 * nothing is reported, while the clamp still applies. A plain magnitude,
 * not "the day is wrong": the largest legitimate jump is a dual-boot's
 * RTC read as local time by one system and UTC by the other, worth the
 * zone's offset, at most 14 h anywhere.
 *
 * **Deliberately BootClock, not QElapsedTimer**: the reference must run
 * while the machine sleeps, as the wall clock does. QElapsedTimer stops,
 * so every wake of a phone looked like somebody changing the time, and a
 * clamped now() fell behind by every sleep.
 *
 * **The test seam** is the pair of protected virtuals at the bottom, the
 * usual one in this codebase: a test subclass answers with the clock it
 * wants. No singleton, no clock of its own beyond those two.
 */
class ClockGuard
{
public:
  /**
   * @enum Floor
   * @brief Which floor the system clock is currently below.
   *
   * Explicit, append-only numeric values with a trailing sentinel: it
   * crosses a process boundary as a `ConsoleServer` event and, later, as
   * the banner's own reason.
   */
  enum class Floor : quint8 {
    None     = 0, /**< The clock is above every floor it has -- nothing to report, nothing clamped. */
    Build    = 1, /**< Below the build date: **certain**, no binary runs before its own code was committed. */
    Stored   = 2, /**< Below what this installation last stored: either the clock is behind now, or it was ahead then. */
    NumFloors = 3 /**< Range check for an untrusted value; never a floor itself. */
  };

  /** How many hours below a floor are ignored by looksWrong(); see the class comment. */
  static constexpr int c_defaultToleranceHours = 24;

  ClockGuard();
  virtual ~ClockGuard() = default;

  ClockGuard( const ClockGuard& ) = delete;
  ClockGuard& operator=( const ClockGuard& ) = delete;

  /** @brief Reads `Cleanup/ClockToleranceHours`, the persisted `Cleanup/LastClockSeen` and `Cleanup/ClockConfirmedUpTo`; anything missing leaves the defaults. Call before start(). */
  void load( const QSettings& settings );

  /** @brief Persists the "last time seen" half of the stored floor -- at every hourly tick and at exit -- and what the person confirmed, if anything. */
  void save( QSettings& settings ) const;

  /** @brief HEAD's commit date as whole seconds since the epoch, handed in from main(); 0 means this build has no certain floor. Call before start(). */
  void setBuildEpochSecs( qint64 build_epoch_secs );

  /** @brief Raises the stored floor to dt if dt is later -- a "last time seen" just read back. */
  void raiseStoredFloor( const QDateTime& dt );

  /**
   * @brief Raises the stored floor to a message's stamp, unless the person already said the clock was right above it.
   *
   * **Deliberately not raiseStoredFloor()**: messages stamped while the
   * clock was ahead stay in the database after confirmSystemClock(), and
   * without this rule the newest of them would raise the floor again at
   * every start, the same question asked until the real time caught up.
   * Only a stamp the person confirmed past is ignored; a later one is a
   * floor as before.
   */
  void raiseStoredFloorFromMessage( const QDateTime& stamp );

  /** @brief Overrides the tolerance (hours); 0 or less means every violation is reported. */
  void setToleranceHours( int hours );

  /** @brief Evaluates the floors against the system clock and starts the clamp if one is broken. Safe to call again. */
  void start();

  /** @brief The current instant in local time -- what replaces QDateTime::currentDateTime(). */
  [[nodiscard]] QDateTime now() const;

  /** @brief The same instant in UTC -- what replaces QDateTime::currentDateTimeUtc(). */
  [[nodiscard]] QDateTime nowUtc() const;

  /** @brief True while now() is the floor plus the time elapsed on bootClockMSecs() instead of the system clock. */
  [[nodiscard]] bool isClamped() const noexcept;

  /** @brief Which floor the system clock is below; Floor::Build whenever the certain one is broken, whatever the stored one says. */
  [[nodiscard]] Floor violatedFloor() const noexcept;

  /** @brief True when the violation is worth telling the user about -- a floor is broken by more than the tolerance. */
  [[nodiscard]] bool looksWrong() const noexcept;

  /** @brief What the system clock itself says right now, clamp or no clamp -- for the banner's "your device's clock says ...". */
  [[nodiscard]] QDateTime systemClockNow() const;

  /** @brief The floor now() is standing on, invalid when nothing is violated -- for the banner's "the last time BeeBEEP ran it was ...". */
  [[nodiscard]] QDateTime violatedFloorValue() const;

  /** @brief The build floor as a date, invalid when this build has none. */
  [[nodiscard]] QDateTime buildFloor() const;

  /** @brief The stored floor as a date, invalid when nothing has been stored yet. */
  [[nodiscard]] QDateTime storedFloor() const;

  /**
   * @brief Compares the wall clock's advance with bootClockMSecs()'s; re-evaluates everything when they disagree.
   * @return true if a jump was detected (the caller may then want to report the new state).
   */
  bool checkForJump();

  /**
   * @brief Takes the time from the one person who can settle the ambiguous floor.
   *
   * **Refused below the build floor**, the only thing here that is
   * certain: a typo of 1019 must not become this machine's idea of now.
   * Accepted, it becomes the base now() counts up from, and the stored
   * floor with it, so nothing reported afterwards contradicts what the
   * user just said. The *system* clock is deliberately left alone -- that
   * is the operating system's to own, and BeeBEEP has no business setting
   * it -- so the correction lives only in this object, for this session:
   * the next start may find the clock right anyway, and the hourly "last
   * time seen" carries the corrected instant forward either way. A later
   * jump (checkForJump()) drops it, exactly as it drops a clamp.
   * @param stated_now What the user says the time is.
   * @return false if it is invalid or below the build floor, in which case nothing changed.
   */
  bool acceptUserTime( const QDateTime& stated_now );

  /**
   * @brief The other answer to the ambiguous floor: the system clock is right, the stored floor was stamped ahead.
   *
   * acceptUserTime() with what the system clock reads, and the floor the
   * person dismissed remembered (`Cleanup/ClockConfirmedUpTo`, persisted
   * by save()) so that raiseStoredFloorFromMessage() does not bring the
   * question back at the next start.
   * @return false if the system clock is below the build floor, in which case nothing changed.
   */
  bool confirmSystemClock();

  /** @brief The newest stored floor the person said was stamped ahead; invalid when nothing was confirmed. */
  [[nodiscard]] QDateTime confirmedUpTo() const;

  /** @brief The name Floor carries over a process boundary (a ConsoleServer event, the banner's own reason). */
  [[nodiscard]] static QString floorToString( Floor floor );

protected:
  /** @brief What the system clock reads, in UTC -- the test seam. */
  [[nodiscard]] virtual QDateTime systemNow() const;

  /** @brief Milliseconds on a clock no date change can move and that runs while the machine sleeps (BootClock) -- the test seam. */
  [[nodiscard]] virtual qint64 bootClockMSecs() const;

private:
  /** @brief The whole decision, from one reading of both clocks: which floor is broken, by how much, and where the clamp stands. */
  void evaluate();

  qint64 m_buildEpochSecs{ 0 };      /**< HEAD's commit date; 0 = no certain floor. */
  QDateTime m_storedFloor;           /**< The newest instant this installation already holds. */
  QDateTime m_confirmedUpTo;         /**< The stored floor the person dismissed as stamped ahead (confirmSystemClock()). */
  qint64 m_toleranceMs{ static_cast<qint64>( c_defaultToleranceHours ) * 3600 * 1000 };

  Floor m_violatedFloor{ Floor::None };
  qint64 m_shortfallMs{ 0 };         /**< How far below the broken floor the system clock read at the last evaluation. */
  QDateTime m_clampBase;             /**< now() is this plus the time on bootClockMSecs() since m_clampBaseBootMs. */
  qint64 m_clampBaseBootMs{ 0 };

  qint64 m_lastWallMs{ 0 };          /**< Both taken at the same instant, for checkForJump(). */
  qint64 m_lastBootMs{ 0 };
};

inline bool ClockGuard::isClamped() const noexcept { return m_clampBase.isValid(); }
inline ClockGuard::Floor ClockGuard::violatedFloor() const noexcept { return m_violatedFloor; }
inline bool ClockGuard::looksWrong() const noexcept { return m_violatedFloor != Floor::None && m_shortfallMs > m_toleranceMs; }

#endif // MM_CLOCKGUARD_H
