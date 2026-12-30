/*
 Copyright (C) 2026 FaLcheck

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
#include <QSize>

#include <filesystem>

namespace kdl
{
class task_manager;
}

namespace tb::ui
{

/**
 * Renders a small isometric preview of a map file's brush geometry.
 *
 * The map is parsed without loading a document or a game configuration, and its brush
 * faces are drawn as flat-shaded polygons in a classic 2:1 isometric projection. This
 * is intended for lightweight previews such as the welcome window's recent document
 * list, so the result favors speed and legibility over texturing and lighting fidelity.
 */
class MapIsometricPreview
{
public:
  /**
   * Parses the given map file and renders an isometric preview of its brush geometry.
   *
   * @param path the map file to render
   * @param size the size of the rendered image
   * @param taskManager the task manager used for parallel parsing
   * @return the preview image, or a null image if the file could not be read or parsed
   */
  static QImage render(
    const std::filesystem::path& path, const QSize& size, kdl::task_manager& taskManager);
};

} // namespace tb::ui
