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

#ifndef MM_SITEREQUEST_H
#define MM_SITEREQUEST_H

#include <QNetworkRequest>
#include <QUrl>

class QNetworkAccessManager;

/**
 * @class SiteRequest
 * @brief The one request BeeBEEP makes to its site, the same bytes from every machine: the update check's and the catalogue's.
 *
 * Every header Qt would fill from the system is set (`User-Agent: BeeBEEP`,
 * `Accept-Language: *`, `Accept-Encoding: identity`); no query, no id, no
 * version, no cookie, no cache; redirects on the same host and scheme only;
 * a transfer timeout. **Deliberately one place**, so the two readers can
 * never come to differ in what they say about the machine.
 */
class SiteRequest
{
public:
  /** @brief How long one transfer may stall. */
  static constexpr int c_transferTimeoutMsecs = 30000;

  /** @brief The request for \p url. */
  [[nodiscard]] static QNetworkRequest make( const QUrl& url, int transfer_timeout_msecs = c_transferTimeoutMsecs );

  /** @brief Sets \p manager's proxy: the system's, for this manager alone; none at all for a loopback test. */
  static void prepareManager( QNetworkAccessManager& manager, bool loopback_for_testing );
};

#endif // MM_SITEREQUEST_H
