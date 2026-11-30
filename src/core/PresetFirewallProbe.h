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

#ifndef MM_PRESETFIREWALLPROBE_H
#define MM_PRESETFIREWALLPROBE_H

#include "FirewallProbeInterface.h"

#include <QStringList>

/**
 * @class PresetFirewallProbe
 * @brief Answers every read with the facts of one named case instead of the system's: `--firewall-facts`, development builds only.
 *
 * **For the screenshots of what BeeBEEP says about a firewall**: a blocked
 * or a third-party firewall cannot be made on a development machine
 * without an administrator, and the words shown for each case must be
 * seen on a real window before they ship. The facts are the ones the real
 * probe reads in that case (a Public network, the prompt's pair, ...), so
 * SmartFirewallJudge decides as it would for real; nothing else of the
 * program knows the facts are made up.
 */
class PresetFirewallProbe : public FirewallProbeInterface
{
public:
  PresetFirewallProbe() = default;

  PresetFirewallProbe( const PresetFirewallProbe& ) = delete;
  PresetFirewallProbe& operator=( const PresetFirewallProbe& ) = delete;
  PresetFirewallProbe( PresetFirewallProbe&& ) = delete;
  PresetFirewallProbe& operator=( PresetFirewallProbe&& ) = delete;

  /** @brief The cases a preset can name, each the verdict's own word: blocked, thirdParty, policy, promptComes, allowed. */
  [[nodiscard]] static const QStringList& presetNames();
  /** @brief The facts of one named case on a Public network; isRead false for a name not in presetNames(). */
  [[nodiscard]] static FirewallFacts factsFor( const QString& preset_name );

  /** @brief Names the case every read answers with; empty: none (not used). */
  void setPreset( const QString& preset_name );
  [[nodiscard]] bool hasPreset() const noexcept;

  [[nodiscard]] FirewallFacts read( const QString& program_path, quint16 tcp_port, quint16 udp_port ) override;

private:
  QString m_presetName;
};

#endif // MM_PRESETFIREWALLPROBE_H
