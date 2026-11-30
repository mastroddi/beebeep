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

#ifndef MM_SYSTEMPROXYFACTORY_H
#define MM_SYSTEMPROXYFACTORY_H

#include <QNetworkProxyFactory>

/**
 * @class SystemProxyFactory
 * @brief The system's proxy for one QNetworkAccessManager alone.
 *
 * **Deliberately not QNetworkProxyFactory::setUseSystemConfiguration()**,
 * which is process-wide: BeeBEEP's own network never goes through a proxy,
 * while the check for a newer version must, since an office's internet
 * often does.
 */
class SystemProxyFactory : public QNetworkProxyFactory
{
public:
  /** @brief QNetworkProxyFactory::systemProxyForQuery() for \p query. */
  [[nodiscard]] QList<QNetworkProxy> queryProxy( const QNetworkProxyQuery& query = QNetworkProxyQuery() ) override;
};

#endif // MM_SYSTEMPROXYFACTORY_H
