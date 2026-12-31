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

#include "vm/plane.h"
#include "vm/polygon.h"
#include "vm/vec.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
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

/**
 * Hard cap on the number of rendered faces. Pathological maps can contain hundreds
 * of thousands of brushes; the preview is a thumbnail, so past this point more
 * geometry adds nothing but cost. Scanning also stops there, which bounds both
 * the parse time and the memory held by the face vector.
 */
constexpr auto MaxPreviewFaces = std::size_t{50'000};

struct PreviewFace
{
  std::vector<vm::vec3d> vertices;
  vm::vec3d normal;
};

/** A brush plane as written in the map file, plus the material it is textured with. */
struct ScannedPlane
{
  vm::plane3d plane;
  std::string material;
};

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

/**
 * Parses one brush face line.
 *
 * Every Quake-family map format writes a face as a run of whitespace-separated
 * "( x y z )" point groups followed by the material name (standard, valve and the
 * Quake 2/3 legacy variants all agree on this prefix; Quake 3 brush primitives
 * just add more point groups before the material). Lines that do not start with
 * at least three point groups - entity properties, patch control points,
 * "brushDef" markers - are rejected.
 */
bool parseFaceLine(
  const std::string& line,
  vm::vec3d& point0,
  vm::vec3d& point1,
  vm::vec3d& point2,
  std::string& material)
{
  auto points = std::array<vm::vec3d, 3>{};
  auto pointCount = std::size_t{0};
  auto position = std::size_t{0};

  while (pointCount < 3)
  {
    auto x = 0.0;
    auto y = 0.0;
    auto z = 0.0;
    auto consumed = 0;
    if (
      std::sscanf(line.c_str() + position, " ( %lf %lf %lf ) %n", &x, &y, &z, &consumed)
      != 3)
    {
      return false;
    }
    points[pointCount++] = vm::vec3d{x, y, z};
    position += std::size_t(consumed);
  }

  // The material name is the first token after the point groups.
  while (position < line.size()
         && std::isspace(static_cast<unsigned char>(line[position])))
  {
    ++position;
  }
  auto materialEnd = position;
  while (materialEnd < line.size()
         && !std::isspace(static_cast<unsigned char>(line[materialEnd])))
  {
    ++materialEnd;
  }
  if (materialEnd == position)
  {
    return false;
  }

  material = line.substr(position, materialEnd - position);
  point0 = points[0];
  point1 = points[1];
  point2 = points[2];
  return true;
}

/** Keeps the part of the polygon on the brush's inner (negative) side of the plane. */
std::vector<vm::vec3d> clipPolygonToInnerSide(
  const std::vector<vm::vec3d>& polygon, const vm::plane3d& plane)
{
  constexpr auto PlaneEpsilon = 1e-6;

  auto result = std::vector<vm::vec3d>{};
  result.reserve(polygon.size());

  const auto distance = [&](const vm::vec3d& point) {
    return plane.point_distance(point);
  };

  for (auto i = std::size_t{0}; i < polygon.size(); ++i)
  {
    const auto& current = polygon[i];
    const auto& next = polygon[(i + 1) % polygon.size()];
    const auto currentDistance = distance(current);
    const auto nextDistance = distance(next);
    const auto currentInside = currentDistance <= PlaneEpsilon;
    const auto nextInside = nextDistance <= PlaneEpsilon;

    if (currentInside)
    {
      result.push_back(current);
    }

    if (currentInside != nextInside)
    {
      const auto t = currentDistance / (currentDistance - nextDistance);
      result.push_back(current + (next - current) * t);
    }
  }

  return result;
}

/**
 * Builds the visible face polygons of one brush from its planes.
 *
 * A brush is the intersection of the inner half-spaces of its planes, so each face
 * polygon is a large quad on its plane clipped against every other plane of the
 * brush - the same construction the editor's own brush builder performs.
 */
void buildBrushFaces(
  const std::vector<ScannedPlane>& planes, std::vector<PreviewFace>& faces)
{
  if (planes.size() < 4)
  {
    return;
  }

  // Large enough to exceed any map extents, matching the world bounds the editor
  // parses with.
  constexpr auto FaceQuadExtent = 65536.0;

  for (auto i = std::size_t{0}; i < planes.size() && faces.size() < MaxPreviewFaces; ++i)
  {
    const auto& facePlane = planes[i].plane;

    // Build a basis on the face plane.
    const auto helper = vm::abs(facePlane.normal.x()) < vm::abs(facePlane.normal.y())
                          ? vm::vec3d{1, 0, 0}
                          : vm::vec3d{0, 1, 0};
    const auto axisU = vm::normalize(vm::cross(facePlane.normal, helper));
    const auto axisV = vm::cross(facePlane.normal, axisU);
    const auto anchor = facePlane.normal * facePlane.distance;

    auto polygon = std::vector<vm::vec3d>{
      anchor + axisU * FaceQuadExtent + axisV * FaceQuadExtent,
      anchor - axisU * FaceQuadExtent + axisV * FaceQuadExtent,
      anchor - axisU * FaceQuadExtent - axisV * FaceQuadExtent,
      anchor + axisU * FaceQuadExtent - axisV * FaceQuadExtent,
    };

    for (auto j = std::size_t{0}; j < planes.size() && polygon.size() >= 3; ++j)
    {
      if (j == i)
      {
        continue;
      }
      polygon = clipPolygonToInnerSide(polygon, planes[j].plane);
    }

    if (polygon.size() < 3)
    {
      continue;
    }

    faces.push_back(PreviewFace{std::move(polygon), facePlane.normal});
  }
}

/**
 * Streams the map file and extracts brush face polygons without building a world
 * node tree.
 *
 * The scanner tracks brace depth to find brushes, reads each face line as three
 * points plus a material, and reconstructs the face polygons by intersecting the
 * brush's planes. Only the face vector is held in memory, bounded by
 * MaxPreviewFaces, which makes a thumbnail of a huge map cheap to produce.
 */
void scanBrushFaces(const std::filesystem::path& path, std::vector<PreviewFace>& faces)
{
  auto stream = std::ifstream{path};
  if (!stream.good())
  {
    return;
  }

  auto line = std::string{};
  auto brushPlanes = std::vector<ScannedPlane>{};
  auto depth = std::size_t{0};

  while (faces.size() < MaxPreviewFaces && std::getline(stream, line))
  {
    const auto firstNonSpace = line.find_first_not_of(" \t\r\n");
    if (firstNonSpace == std::string::npos)
    {
      continue;
    }

    if (line[firstNonSpace] == '{')
    {
      ++depth;
      if (depth == 2)
      {
        brushPlanes.clear();
      }
      continue;
    }
    if (line[firstNonSpace] == '}')
    {
      if (depth == 2)
      {
        buildBrushFaces(brushPlanes, faces);
      }
      if (depth > 0)
      {
        --depth;
      }
      continue;
    }

    if (depth != 2)
    {
      continue;
    }

    auto point0 = vm::vec3d{};
    auto point1 = vm::vec3d{};
    auto point2 = vm::vec3d{};
    auto material = std::string{};
    if (!parseFaceLine(line, point0, point1, point2, material))
    {
      continue;
    }
    if (isInvisibleMaterial(material))
    {
      continue;
    }
    if (const auto plane = vm::from_points(point0, point1, point2))
    {
      brushPlanes.push_back(ScannedPlane{*plane, std::move(material)});
    }
  }
}

void collectPreviewFaces(const mdl::Node& node, std::vector<PreviewFace>& faces)
{
  if (const auto* brushNode = dynamic_cast<const mdl::BrushNode*>(&node))
  {
    for (const auto& face : brushNode->brush().faces())
    {
      if (faces.size() >= MaxPreviewFaces)
      {
        return;
      }
      if (isInvisibleMaterial(face.materialName()))
      {
        continue;
      }

      const auto& polygon = face.polygon();
      if (polygon.vertices().size() < 3)
      {
        continue;
      }

      const auto& vertices = polygon.vertices();
      const auto facePlane = vm::from_points(vertices[0], vertices[1], vertices[2]);
      const auto normal = facePlane ? facePlane->normal : vm::vec3d{0, 0, 1};
      faces.push_back(
        PreviewFace{
          std::vector<vm::vec3d>{vertices.begin(), vertices.end()},
          vm::normalize(normal)});
    }
  }

  for (const auto* child : node.children())
  {
    collectPreviewFaces(*child, faces);
  }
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
 * Fallback for maps the streaming scanner cannot handle (for example Quake 3
 * brush primitives): parse the whole map with the regular world reader. This is
 * the expensive path, so it only runs when the scanner produced nothing.
 */
bool collectFacesWithWorldReader(
  const std::filesystem::path& path,
  kdl::task_manager& taskManager,
  std::vector<PreviewFace>& faces)
{
  const auto fileContents = readFileContents(path);
  if (fileContents.empty())
  {
    return false;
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
    return false;
  }

  auto world = std::move(worldResult).value();
  collectPreviewFaces(*world, faces);
  return !faces.empty();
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
  auto faces = std::vector<PreviewFace>{};
  scanBrushFaces(path, faces);
  if (faces.empty())
  {
    // The scanner understands plane-style brushes only; fall back to a full parse
    // for formats it cannot read.
    if (!collectFacesWithWorldReader(path, taskManager, faces))
    {
      return {};
    }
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
