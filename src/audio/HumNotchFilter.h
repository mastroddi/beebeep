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

#ifndef MM_HUMNOTCHFILTER_H
#define MM_HUMNOTCHFILTER_H

#include <QtGlobal>

#include <array>
#include <complex>
#include <optional>
#include <span>
#include <vector>

/**
 * @class HumNotchFilter
 * @brief Finds a microphone's mains hum (50 or 60 Hz and its harmonics) and takes it out with a comb of narrow notches.
 *
 * Works on the 48 kHz stream in place, chunk by chunk. Until it has decided
 * it only listens and changes nothing: half-second windows of the input,
 * decimated to 3 kHz, one every quarter of a second, each asked whether 50
 * or 60 Hz stands c_tonalRatioDb above its neighbours at +/- 6 Hz and above
 * c_floorDbfs -- the fundamental only: a voice holds 100 or 120 Hz, never 50
 * or 60, so a hum with no fundamental (a rectifier's 100 Hz buzz) is left to
 * the noise suppressor. Three windows in a row for the same tone, whose
 * phase advances agree within c_agreeHz, decide: the hum's exact frequency
 * comes from that phase advance (49.97, or a generator's 50.7). From then on
 * a second-order notch sits on every harmonic up to c_maxHarmonicHz, each
 * k * c_widthPerHarmonicHz wide (a constant Q, as a drift of the mains moves
 * each harmonic by k times as much): 6 notches for 50 Hz, 5 for 60.
 *
 * **Deliberately nothing filtered without a hum**: a voice pays for the notches
 * (0.4-0.6 dB of a speech band, up to 3 dB of a low voice whose pitch sits on a
 * harmonic), so they run only where a hum was found. **The listening goes on
 * all call while no hum is found** (a few hundred multiplications a chunk): a
 * hum can start late, a charger plugged in. **Once decided, it stays** until
 * rearm(): the mains do not change within a call; a new microphone does, and
 * its owner rearms the filter then.
 *
 * **Deliberately in double precision**: at 48 kHz a 50 Hz notch's coefficients
 * in float would move its centre by about a tenth of a hertz, as much as
 * its whole depth allows.
 */
class HumNotchFilter
{
public:
  /** @brief The highest harmonic notched: above it a voice has its energy and a hum has little. */
  static constexpr double c_maxHarmonicHz = 300.0;
  /** @brief Each notch's width at -3 dB, times its harmonic's number. */
  static constexpr double c_widthPerHarmonicHz = 4.0;
  /** @brief How far a tone stands above its neighbours to be a hum. */
  static constexpr double c_tonalRatioDb = 15.0;
  /** @brief How loud a tone is at least to be a hum worth taking out (a sine's peak against full scale). */
  static constexpr double c_floorDbfs = -65.0;
  /** @brief How close the two frequency estimates of three windows are, at the fundamental, to decide. */
  static constexpr double c_agreeHz = 0.05;
  /** @brief How far from 50 or 60 Hz a hum is still taken as the mains. */
  static constexpr double c_maxOffsetHz = 1.5;

  HumNotchFilter();

  /** @brief Listens to one piece of the microphone and, once a hum is found, takes it out in place. */
  void process( std::span<float> samples ) noexcept;

  /** @brief Forgets the hum found, takes the notches off and listens again: another microphone, another hum or none. */
  void rearm() noexcept;

  /** @brief The mains frequency found, in hertz; 0 while none. */
  [[nodiscard]] double mainsHz() const noexcept { return m_mainsHz; }

  /** @brief How many notches run: 0 while no hum is found. */
  [[nodiscard]] int notchCount() const noexcept { return static_cast<int>( m_notches.size() ); }

  /** @brief How much of the microphone was heard, since the start or rearm(), before the hum was found; -1 while none. */
  [[nodiscard]] double decidedAfterMsecs() const noexcept { return m_decidedAfterMsecs; }

private:
  struct Notch
  {
    double b0 = 1.0, b1 = 0.0, b2 = 1.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;
  };

  struct Tone
  {
    int family = 0; ///< 50 or 60
    std::complex<double> value;
  };

  void listen( std::span<const float> samples ) noexcept;
  void judgeWindow() noexcept;
  [[nodiscard]] std::complex<double> probe( double frequency_hz ) const noexcept;
  void decide( double mains_hz ) noexcept;

  std::vector<double> m_hann;
  double m_hannSum = 0.0;
  std::vector<float> m_window;     ///< the decimated samples of the window being filled, oldest first
  qint64 m_windowStart = 0;        ///< the decimated index of m_window's first sample: the probes' phase is the absolute time's
  double m_decimationSum = 0.0;
  int m_decimationCount = 0;
  qint64 m_heardFrames = 0;
  std::array<std::optional<Tone>, 3> m_lastTones;
  std::vector<Notch> m_notches;
  double m_mainsHz = 0.0;
  double m_decidedAfterMsecs = -1.0;
};

#endif // MM_HUMNOTCHFILTER_H
