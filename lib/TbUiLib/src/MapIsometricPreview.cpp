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

#include "ui/MapIsometricPreview.h"

#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QString>

#include "base/Logger.h"
#include "base/SimpleParserStatus.h"
#include "mdl/Brush.h"
#include "mdl/BrushFace.h"
#include "mdl/BrushNode.h"
#include "mdl/EntityProperties.h"
#include "mdl/MapFormat.h"
#include "mdl/Node.h"
#include "mdl/WorldNode.h"
#include "mdl/WorldReader.h"

#include "vm/polygon.h"
#include "vm/vec.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

namespace tb::ui
{
namespace
{

constexpr auto PreviewMargin = 8.0;
constexpr auto EdgeAlpha = 160;
constexpr auto MinLight = 0.38;
constexpr auto FaceBrightness = 0.62;

struct PreviewFace
{
  std::vector<vm::vec3d> vertices;
  vm::vec3d normal;
};

vm::vec3d faceNormal(const std::vector<vm::vec3d>& vertices)
{
  if (vertices.size() < 3)
  {
    return vm::vec3d{0, 0, 1};
  }

  const auto& v0 = vertices[0];
  const auto& v1 = vertices[1];
  const auto& v2 = vertices[2];
  const auto normal = vm::cross(v1 - v0, v2 - v0);
  const auto length = vm::length(normal);
  return length > 0.0 ? normal / length : vm::vec3d{0, 0, 1};
}

std::string readFileContents(const std::filesystem::path& path)
{
  auto stream = std::ifstream{path, std::ios::binary};
  if (!stream.good())
  {
    return {};
  }

  try
  {
    return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
  }
  catch (const std::exception&)
  {
    return {};
  }
}

/**
 * Returns whether the given material name marks geometry the player never sees.
 *
 * Sky brushes form the map's backdrop shell and would enclose the preview like a
 * closed box; tool textures such as clip, aaatrigger, hint and skip mark collision
 * and compiler volumes rather than visible surfaces. Null is deliberately kept:
 * faces the mapper nulled out still read as structure, and removing them makes
 * the preview look riddled with holes.
 */
bool isInvisibleMaterial(const std::string& materialName)
{
  static const auto skyPattern = std::regex{"sky", std::regex::icase};

  if (std::regex_search(materialName, skyPattern))
  {
    return true;
  }

  // Compare the texture name itself, ignoring any path prefix the material carries.
  auto nameStart = materialName.find_last_of('/');
  const auto textureName =
    nameStart == std::string::npos ? materialName : materialName.substr(nameStart + 1);
  auto lowerName = std::string{};
  lowerName.reserve(textureName.size());
  std::ranges::transform(
    textureName, std::back_inserter(lowerName), [](const unsigned char c) {
      return char(std::tolower(c));
    });

  static const auto toolTextures = std::array{
    std::string_view{"clip"},
    std::string_view{"aaatrigger"},
    std::string_view{"hint"},
    std::string_view{"skip"},
    std::string_view{"origin"},
    std::string_view{"bevel"},
    std::string_view{"orca"},
  };

  return std::ranges::find(toolTextures, std::string_view{lowerName})
         != std::end(toolTextures);
}

void collectPreviewFaces(const mdl::Node& node, std::vector<PreviewFace>& faces)
{
  if (const auto* brushNode = dynamic_cast<const mdl::BrushNode*>(&node))
  {
    for (const auto& face : brushNode->brush().faces())
    {
      if (isInvisibleMaterial(face.materialName()))
      {
        continue;
      }

      const auto& polygon = face.polygon();
      if (polygon.vertices().size() < 3)
      {
        continue;
      }

      auto previewFace = PreviewFace{
        std::vector<vm::vec3d>{polygon.vertices().begin(), polygon.vertices().end()},
        vm::vec3d{0, 0, 1}};
      previewFace.normal = faceNormal(previewFace.vertices);
      faces.push_back(std::move(previewFace));
    }
  }

  for (const auto* child : node.children())
  {
    collectPreviewFaces(*child, faces);
  }
}

/** Classic 2:1 isometric projection of a point. */
vm::vec2d projectIsometric(const vm::vec3d& point)
{
  return vm::vec2d{point.x() - point.y(), (point.x() + point.y()) * 0.5 - point.z()};
}

/** Larger depth means closer to the viewer in the (+x, +y, +z) octant. */
double isometricDepth(const vm::vec3d& point)
{
  return point.x() + point.y() + point.z();
}

QColor shadeFace(
  const vm::vec3d& normal, const QColor& baseColor, const vm::vec3d& lightDirection)
{
  const auto lambert = std::clamp(vm::dot(normal, lightDirection), 0.0, 1.0);
  const auto brightness = MinLight + FaceBrightness * lambert;

  return QColor{
    int(std::lround(double(baseColor.red()) * brightness)),
    int(std::lround(double(baseColor.green()) * brightness)),
    int(std::lround(double(baseColor.blue()) * brightness)),
  };
}

} // namespace

QImage MapIsometricPreview::render(
  const std::filesystem::path& path, const QSize& size, kdl::task_manager& taskManager)
{
  const auto fileContents = readFileContents(path);
  if (fileContents.empty())
  {
    return {};
  }

  const auto mapFormats = std::vector<mdl::MapFormat>{
    mdl::MapFormat::Standard,
    mdl::MapFormat::Valve,
    mdl::MapFormat::Hexen2,
    mdl::MapFormat::Daikatana,
    mdl::MapFormat::Quake2,
    mdl::MapFormat::Quake2_Valve,
    mdl::MapFormat::Quake3_Legacy,
    mdl::MapFormat::Quake3_Valve,
    mdl::MapFormat::Quake3,
  };

  auto nullLogger = NullLogger{};
  auto parserStatus = SimpleParserStatus{nullLogger};
  auto entityPropertyConfig = mdl::EntityPropertyConfig{};
  const auto worldBounds = vm::bbox3d{32768.0};

  auto worldResult = mdl::WorldReader::tryRead(
    fileContents,
    mapFormats,
    worldBounds,
    entityPropertyConfig,
    parserStatus,
    taskManager);
  if (!worldResult)
  {
    return {};
  }

  auto world = std::move(worldResult).value();
  auto faces = std::vector<PreviewFace>{};
  collectPreviewFaces(*world, faces);
  if (faces.empty())
  {
    return {};
  }

  // Gather the projected bounds to fit the geometry into the target image.
  auto boundsMin = vm::vec2d{0, 0};
  auto boundsMax = vm::vec2d{0, 0};
  auto boundsInitialized = false;
  for (const auto& face : faces)
  {
    for (const auto& vertex : face.vertices)
    {
      const auto projected = projectIsometric(vertex);
      if (!boundsInitialized)
      {
        boundsMin = boundsMax = projected;
        boundsInitialized = true;
      }
      else
      {
        boundsMin = vm::vec2d{
          std::min(boundsMin.x(), projected.x()), std::min(boundsMin.y(), projected.y())};
        boundsMax = vm::vec2d{
          std::max(boundsMax.x(), projected.x()), std::max(boundsMax.y(), projected.y())};
      }
    }
  }

  const auto boundsSize = boundsMax - boundsMin;
  const auto availableWidth = double(size.width()) - 2.0 * PreviewMargin;
  const auto availableHeight = double(size.height()) - 2.0 * PreviewMargin;
  if (
    boundsSize.x() <= 0.0 || boundsSize.y() <= 0.0 || availableWidth <= 0.0
    || availableHeight <= 0.0)
  {
    return {};
  }

  const auto scale =
    std::min(availableWidth / boundsSize.x(), availableHeight / boundsSize.y());

  auto image = QImage{size, QImage::Format_ARGB32_Premultiplied};
  image.fill(Qt::transparent);

  auto painter = QPainter{&image};
  painter.setRenderHint(QPainter::Antialiasing, true);

  const auto lightDirection = vm::normalize(vm::vec3d{0.4, 0.8, 0.6});

  // Sort the faces back to front so nearer faces overlap farther ones.
  std::ranges::sort(faces, [](const PreviewFace& lhs, const PreviewFace& rhs) {
    auto lhsDepth = 0.0;
    auto rhsDepth = 0.0;
    for (const auto& vertex : lhs.vertices)
    {
      lhsDepth += isometricDepth(vertex);
    }
    for (const auto& vertex : rhs.vertices)
    {
      rhsDepth += isometricDepth(vertex);
    }
    return lhsDepth / double(lhs.vertices.size())
           < rhsDepth / double(rhs.vertices.size());
  });

  // Face fill color: a neutral tone that stays readable on light and dark themes.
  const auto faceBaseColor = QColor{110, 120, 136};
  const auto edgeColor = QColor{45, 50, 60, EdgeAlpha};

  auto polygon = QPolygonF{};
  for (const auto& face : faces)
  {
    polygon.clear();
    for (const auto& vertex : face.vertices)
    {
      const auto projected = projectIsometric(vertex);
      const auto mappedX = PreviewMargin + (projected.x() - boundsMin.x()) * scale;
      const auto mappedY = PreviewMargin + (projected.y() - boundsMin.y()) * scale;
      polygon << QPointF{mappedX, mappedY};
    }

    painter.setPen(QPen{edgeColor, 1.0});
    painter.setBrush(shadeFace(face.normal, faceBaseColor, lightDirection));
    painter.drawPolygon(polygon);
  }

  painter.end();
  return image;
}

} // namespace tb::ui
