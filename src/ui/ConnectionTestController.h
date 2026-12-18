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

#ifndef MM_CONNECTIONTESTCONTROLLER_H
#define MM_CONNECTIONTESTCONTROLLER_H

#include "NetworkDefaults.h"

#include <QObject>
#include <QString>
#include <QUuid>
#include <QVariantList>

class CoreClient;
class CoreStateNetwork;

/**
 * @class ConnectionTestController
 * @brief The "+" screen's **Test connection**: starts Core's connection test on the address written there and shows its steps as they complete.
 *
 * steps() is the running (or last) test's list, one map per step --
 * `step`, `verdict`, `code`, `details` -- as Core::connectionTestRunner()
 * reads it; the screen turns each into a mark and a sentence, and cause()
 * into the way out.
 *
 * **Only the test this visit started**: the runner keeps the last test
 * for the console; a screen opened again starts empty (reset()), and a
 * test the console started is not shown here.
 *
 * **Codes, not texts**: the screen owns its strings, as
 * ManualConnectController's states.
 */
class ConnectionTestController : public QObject
{
  Q_OBJECT
  /** @brief A test this visit started is running. */
  Q_PROPERTY( bool running READ isRunning NOTIFY changed )
  /** @brief This visit started a test: steps() and cause() are its. */
  Q_PROPERTY( bool hasResult READ hasResult NOTIFY changed )
  /** @brief The host the test was asked for, as written. */
  Q_PROPERTY( QString host READ host NOTIFY changed )
  /** @brief The port the test dials. */
  Q_PROPERTY( int port READ port NOTIFY changed )
  /** @brief One map per step: `step` ("name", "place", "tcp", "answerer", "theirView", "wayBack", "ourSide"), `verdict`, `code`, `details`. */
  Q_PROPERTY( QVariantList steps READ steps NOTIFY changed )
  /** @brief The most likely cause once the test is over ("none" when it passed); empty while it runs. */
  Q_PROPERTY( QString cause READ cause NOTIFY changed )

public:
  /**
   * @brief Follows the published connection test.
   * @param core_client Must outlive this controller.
   * @param parent Optional QObject parent.
   */
  explicit ConnectionTestController( CoreClient& core_client, QObject* parent = nullptr );

  [[nodiscard]] bool isRunning() const;
  [[nodiscard]] bool hasResult() const;
  [[nodiscard]] QString host() const;
  [[nodiscard]] int port() const;
  [[nodiscard]] QVariantList steps() const;
  [[nodiscard]] QString cause() const;

  /**
   * @brief Starts a test of host (an address or a host name) and port -- see Core::startConnectionTest().
   * @param host As typed; a port written after it wins over port.
   * @param port A TCP port in [1, 65535].
   * @return "invalidAddress" when host and port do not make an address (nothing asked); empty when the test is asked of Core, whose refusal comes as startRefused().
   */
  Q_INVOKABLE QString start( const QString& host, int port = NetworkDefaults::c_listenerPort );

  /** @brief Forgets the test followed so far: the screen opened again. A running test goes on, unseen. */
  Q_INVOKABLE void reset();

signals:
  void changed();
  /**
   * @brief One step of the followed test has its verdict now -- for the screen reader, which announces it.
   * @param index The step's index in steps().
   */
  void stepCompleted( int index );
  /** @brief The followed test is over. */
  void finished();
  /** @brief Core started nothing for start(): "networkNotStarted" or "connectionTestRunning". */
  void startRefused( const QString& refusal );

private:
  void onStepsChanged( const QUuid& test_id );
  void onFinished( const QUuid& test_id );
  [[nodiscard]] bool isFollowed() const;
  /** @brief The published networks domain, where the test's steps are. */
  [[nodiscard]] const CoreStateNetwork& network() const noexcept;

  CoreClient& m_coreClient;
  QUuid m_testId;        /**< The test this visit started; null after reset(). */
  QList<QString> m_said; /**< Each step's verdict as stepCompleted() last said it, by index. */
};

#endif // MM_CONNECTIONTESTCONTROLLER_H
