/*
 Copyright (C) 2010 Kristian Duske

 This file is part of TrenchBroom.

 TrenchBroom is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 TrenchBroom is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with TrenchBroom. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <QImage>
#include <QString>
#include <QWidget>

class QLabel;

namespace tb::ui
{
class AppController;

class AppInfoPanel : public QWidget
{
  Q_OBJECT

public:
  explicit AppInfoPanel(AppController& appController, QWidget* parent = nullptr);

  /**
   * Shows the given map preview in place of the header area, with the file name
   * caption and the last save time and file size below the preview.
   */
  void setMapPreview(
    const QImage& image,
    const QString& fileName,
    const QString& lastSaved,
    const QString& fileSize);

  /** Hides the map preview and restores the plain header layout. */
  void clearMapPreview();

private:
  void versionInfoClicked();

  QWidget* m_previewWidget = nullptr;
  QLabel* m_previewLabel = nullptr;
  QLabel* m_previewNameLabel = nullptr;
  QLabel* m_lastSavedLabel = nullptr;
  QLabel* m_fileSizeLabel = nullptr;
};

} // namespace tb::ui
