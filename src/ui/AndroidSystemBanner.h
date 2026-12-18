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
#ifndef MM_ANDROIDSYSTEMBANNER_H
#define MM_ANDROIDSYSTEMBANNER_H

#include "SystemBanner.h"

/**
 * @class AndroidSystemBanner
 * @brief SystemBanner on Android: the Java class BeeSystemBanner, a view over the activity's own, through JNI.
 *
 * A tap comes back through a native method, on Android's own thread, and is
 * queued to this object's. One instance in the application (Main.cpp), since
 * a native method has no object to call but a static one.
 */
class AndroidSystemBanner : public SystemBanner
{
  Q_OBJECT

public:
  explicit AndroidSystemBanner( QObject* parent = nullptr );
  ~AndroidSystemBanner() override;

  [[nodiscard]] bool isAvailable() const noexcept override { return true; }

protected:
  void draw( const QString& text, const QString& action_text, const QString& close_name, const QColor& background, const QColor& ink ) override;
  void erase() override;
};

#endif // MM_ANDROIDSYSTEMBANNER_H
