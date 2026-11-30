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


#ifndef MM_EXTERNALAPPLAUNCHERINTERFACE_H
#define MM_EXTERNALAPPLAUNCHERINTERFACE_H

#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

/**
 * @class ExternalAppLauncherInterface
 * @brief Starts an external plugin's app, detached, for one session.
 *
 * The seam ExternalPluginEndpoint launches through: ProcessExternalAppLauncher
 * in production (QProcess::startDetached()), a recording fake in the tests,
 * which then connect to the bridge themselves in the app's place.
 */
class ExternalAppLauncherInterface
{
public:
  virtual ~ExternalAppLauncherInterface() = default;

  /**
   * @brief Starts program with arguments, detached, in working_directory with environment.
   * @param program An absolute path (the endpoint resolves a bare name against PATH and a relative one against the plugin's folder).
   * @param arguments Passed as they are, one per entry; no shell is involved.
   * @param environment The whole environment of the new process, not a delta over this one's.
   * @param working_directory The new process's current folder; empty keeps this process's.
   * @return False when the process could not be started.
   */
  virtual bool launch( const QString& program, const QStringList& arguments, const QProcessEnvironment& environment, const QString& working_directory ) = 0;
};

#endif // MM_EXTERNALAPPLAUNCHERINTERFACE_H
