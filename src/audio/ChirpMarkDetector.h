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

#ifndef MM_CHIRPMARKDETECTOR_H
#define MM_CHIRPMARKDETECTOR_H

#include <QList>
#include <QtGlobal>

#include <span>
#include <vector>

/**
 * @class ChirpMarkDetector
 * @brief Finds every ChirpMark in a stream of samples by normalized cross-correlation with the mark, to the sample.
 *
 * A position is a mark when the correlation of the window starting there
 * with the mark, divided by both energies, reaches the threshold (0.6 by
 * default: what is left of the mark after a codec and a processor still
 * correlates far above noise); the detection is the best position of the
 * peak around it.
 *
 * **Only loud windows are correlated**: a window whose level stays below
 * the gate (the background noise) is skipped at the cost of one addition,
 * so listening costs next to nothing between marks -- the correlation, a
 * multiply-add per mark sample, runs only around the marks.
 */
class ChirpMarkDetector
{
public:
  static constexpr double c_defaultThreshold = 0.6;
  static constexpr float c_defaultGateDbfs = -40.0f;

  explicit ChirpMarkDetector( double threshold = c_defaultThreshold, float gate_dbfs = c_defaultGateDbfs );

  /** @brief Listens to the stream's next samples; returns the start index of every mark completed by them, from the stream's start. */
  [[nodiscard]] QList<qint64> feed( std::span<const float> samples );

  /** @brief Every mark found so far, with its correlation. */
  [[nodiscard]] const QList<qint64>& detections() const noexcept { return m_detections; }
  [[nodiscard]] const QList<double>& correlations() const noexcept { return m_correlations; }

  /** @brief Samples listened to so far. */
  [[nodiscard]] qint64 consumedFrames() const noexcept { return m_historyStart + static_cast<qint64>( m_history.size() ); }

private:
  [[nodiscard]] double correlationAt( size_t offset ) const;

  double m_threshold;
  double m_gateEnergy;
  std::vector<float> m_template;
  double m_templateNorm = 0.0;
  std::vector<float> m_history;
  qint64 m_historyStart = 0;
  qint64 m_nextPosition = 0;
  qint64 m_quietUntil = 0;
  bool m_inPeak = false;
  qint64 m_peakPosition = 0;
  double m_peakValue = 0.0;
  QList<qint64> m_detections;
  QList<double> m_correlations;
};

#endif // MM_CHIRPMARKDETECTOR_H
