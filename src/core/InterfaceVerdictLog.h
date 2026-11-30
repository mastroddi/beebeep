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

#ifndef MM_INTERFACEVERDICTLOG_H
#define MM_INTERFACEVERDICTLOG_H

#include <QHash>
#include <QList>
#include <QNetworkInterface>
#include <QString>
#include <QStringList>

/**
 * @class InterfaceVerdictLog
 * @brief What NetworkInterfaceFilter decided about each of this machine's interfaces, told only when it changes.
 *
 * note() takes the interfaces as read now and returns one line per
 * interface that appeared, disappeared or changed its verdict since the
 * last call: its name (and its human-readable one where it differs, as on
 * Windows), Qt's type, its flags, whether it has a broadcast
 * address, and accepted or why not (NetworkInterfaceFilter::refusal()).
 * The first call tells every interface.
 *
 * **Deliberately the changes, not every read**: the interfaces are read
 * at every network change and more, and the facts that matter -- what a
 * platform calls its mobile data, what Qt types it, whether it can
 * broadcast -- are the same between two changes.
 */
class InterfaceVerdictLog
{
public:
  /** @brief The interfaces read now (QNetworkInterface::allInterfaces()); the lines to log, none if nothing changed. */
  [[nodiscard]] QStringList note( const QList<QNetworkInterface>& network_interfaces );

private:
  QHash<QString, QString> m_lastLines; /**< By interface name: the line told for it last. */
};

#endif // MM_INTERFACEVERDICTLOG_H
