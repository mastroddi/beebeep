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


#ifndef MM_PROCESSEXTERNALAPPLAUNCHER_H
#define MM_PROCESSEXTERNALAPPLAUNCHER_H

#include "ExternalAppLauncherInterface.h"

/**
 * @class ProcessExternalAppLauncher
 * @brief ExternalAppLauncherInterface on QProcess::startDetached(): the app outlives nothing of BeeBEEP's and is never killed by it.
 *
 * **Deliberately detached, never supervised**: BeeBEEP does not own the
 * app's life -- the app exits on the bridge's `ended`, `suspended` or
 * end of file; its standard streams go nowhere.
 *
 * **Deliberately one class where Qt has no QProcess** (iOS, tvOS, watchOS,
 * VxWorks: an app may not start another process there): launch() logs and
 * returns false, the "could not start" every caller already handles.
 */
class ProcessExternalAppLauncher : public ExternalAppLauncherInterface
{
public:
  bool launch( const QString& program, const QStringList& arguments, const QProcessEnvironment& environment, const QString& working_directory ) override;
};

#endif // MM_PROCESSEXTERNALAPPLAUNCHER_H
