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
#ifndef MM_IOSSYSTEMBANNER_H
#define MM_IOSSYSTEMBANNER_H

#include "SystemBanner.h"

/**
 * @class IosSystemBanner
 * @brief SystemBanner on iOS: a UIView in BeeBEEP's own UIWindow, over every view Qt put there.
 */
class IosSystemBanner : public SystemBanner
{
  Q_OBJECT

public:
  explicit IosSystemBanner( QObject* parent = nullptr );
  ~IosSystemBanner() override;

  [[nodiscard]] bool isAvailable() const noexcept override { return true; }

protected:
  void draw( const QString& text, const QString& action_text, const QString& close_name, const QColor& background, const QColor& ink ) override;
  void erase() override;

private:
  const void* mp_view = nullptr; ///< The banner's view while drawn, retained here.
};

#endif // MM_IOSSYSTEMBANNER_H
