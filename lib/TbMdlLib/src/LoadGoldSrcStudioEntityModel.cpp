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

#include "mdl/LoadGoldSrcStudioEntityModel.h"

#include "base/Logger.h"
#include "fs/FileSystem.h"
#include "fs/ReaderException.h"
#include "gl/IndexRangeMap.h"
#include "gl/IndexRangeMapBuilder.h"
#include "gl/Material.h"
#include "mdl/GoldSrcStudioModel.h"

#include "kd/path_utils.h"
#include "kd/result.h"

#include <fmt/format.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace tb::mdl
{
namespace
{

constexpr auto GoldSrcStudioIdent = 0x54534449; // "IDST"
constexpr auto GoldSrcStudioVersion = 10;
// STUDIO_NF_MASKED: palette entry 255 renders fully transparent.
constexpr auto SkinFlagMasked = std::uint32_t{0x40};

/**
 * Upper bound on the generated body frames. The engine picks each body part's variant
 * from the body value with modular arithmetic, so every reachable variant combination
 * appears within the product of the part counts; models beyond this bound keep only
 * their first combinations.
 */
constexpr auto MaxBodyFrames = std::size_t{128};

std::vector<std::uint8_t> readAllBytes(const fs::Reader& reader)
{
  const auto view = reader.buffer().stringView();
  return {view.begin(), view.end()};
}

/**
 * GoldSrc moves a model's texture and skin tables into a sibling <stem>T.mdl file when
 * they do not fit next to the mesh data; the parser expects those bytes when present.
 */
std::vector<std::uint8_t> readExternalTextureHeader(
  const fs::FileSystem& fs, const std::filesystem::path& path)
{
  const auto textureHeaderPath = path.parent_path() / (path.stem().string() + "T.mdl");
  return fs.openFile(textureHeaderPath)
         | kdl::transform([](std::shared_ptr<fs::File> file) {
             const auto view = file->reader().buffer().stringView();
             return std::vector<std::uint8_t>{view.begin(), view.end()};
           })
         | kdl::value_or(std::vector<std::uint8_t>{});
}

/**
 * Returns the variant each body part uses for the given body value.
 *
 * The engine's studio renderer divides the body value by each part's base - the product
 * of the variant counts of the parts after it - and takes the remainder modulo the
 * part's variant count. Reproducing that arithmetic here makes each generated frame
 * match the combination the game renders for that body value.
 */
std::vector<std::size_t> bodyVariants(
  const std::vector<GoldSrcStudioBodyPart>& bodyParts, const std::size_t body)
{
  auto variants = std::vector<std::size_t>{};
  variants.reserve(bodyParts.size());

  auto base = std::size_t{1};
  for (auto it = bodyParts.rbegin(); it != bodyParts.rend(); ++it)
  {
    const auto count = std::max<std::size_t>(it->variants.size(), 1);
    variants.push_back((body / base) % count);
    base *= count;
  }

  std::ranges::reverse(variants);
  return variants;
}

gl::Material makeMaterial(const std::string& name, const GoldSrcStudioTexture& texture)
{
  auto buffer = gl::TextureBuffer{texture.width * texture.height * 4};
  auto redSum = std::uint64_t{0};
  auto greenSum = std::uint64_t{0};
  auto blueSum = std::uint64_t{0};
  auto opaquePixels = std::size_t{0};

  const auto pixelCount = std::min(texture.pixels.size(), buffer.size() / 4);
  const auto bufferData = buffer.data();
  for (std::size_t i = 0; i < pixelCount; ++i)
  {
    const auto pixel = texture.pixels[i];
    const auto red = (pixel >> 16) & 0xFF;
    const auto green = (pixel >> 8) & 0xFF;
    const auto blue = pixel & 0xFF;
    const auto alpha = (pixel >> 24) & 0xFF;

    bufferData[4 * i + 0] = std::uint8_t(red);
    bufferData[4 * i + 1] = std::uint8_t(green);
    bufferData[4 * i + 2] = std::uint8_t(blue);
    bufferData[4 * i + 3] = std::uint8_t(alpha);

    if (alpha > 0)
    {
      redSum += red;
      greenSum += green;
      blueSum += blue;
      ++opaquePixels;
    }
  }

  const auto avgColor = Color{RgbaF{
    float(redSum) / float(std::max(opaquePixels, std::size_t{1}) * 255),
    float(greenSum) / float(std::max(opaquePixels, std::size_t{1}) * 255),
    float(blueSum) / float(std::max(opaquePixels, std::size_t{1}) * 255),
    1.0f}};

  auto modelTexture = gl::Texture{
    texture.width,
    texture.height,
    avgColor,
    GL_RGBA,
    gl::NoEmbeddedDefaults{},
    std::move(buffer)};
  // Masked textures are binary transparent, like palette index 255 in Quake skins.
  modelTexture.setAlphaDomain(
    (texture.flags & SkinFlagMasked) != 0 ? img::ImageAlphaDomain::Binary
                                          : img::ImageAlphaDomain::Opaque);

  return gl::Material{name, gl::createTextureResource(std::move(modelTexture))};
}

gl::Material makeFallbackMaterial(const std::string& name)
{
  auto buffer = gl::TextureBuffer{4};
  std::fill(buffer.data(), buffer.data() + buffer.size(), std::uint8_t{0xFF});
  auto modelTexture = gl::Texture{
    1,
    1,
    Color{RgbaF{1.0f, 1.0f, 1.0f, 1.0f}},
    GL_RGBA,
    gl::NoEmbeddedDefaults{},
    std::move(buffer)};
  return gl::Material{name, gl::createTextureResource(std::move(modelTexture))};
}

std::string textureName(
  const std::vector<std::string>& modelTextures, const std::size_t index)
{
  return index < modelTextures.size() ? modelTextures[index]
                                      : fmt::format("texture {}", index);
}

} // namespace

bool canLoadGoldSrcStudioEntityModel(const std::filesystem::path& path, fs::Reader reader)
{
  if (!kdl::path_has_extension(kdl::path_to_lower(path), ".mdl"))
  {
    return false;
  }

  try
  {
    const auto ident = reader.readInt<int32_t>();
    const auto version = reader.readInt<int32_t>();
    return ident == GoldSrcStudioIdent && version == GoldSrcStudioVersion;
  }
  catch (const fs::ReaderException&)
  {
    return false;
  }
}

Result<EntityModelData> loadGoldSrcStudioEntityModel(
  const std::string& name,
  const std::filesystem::path& path,
  fs::Reader reader,
  const fs::FileSystem& fs,
  Logger& logger)
{
  const auto bytes = readAllBytes(reader);
  auto textureHeader = readExternalTextureHeader(fs, path);
  auto external = GoldSrcStudioExternalData{};
  if (!textureHeader.empty())
  {
    external.textureHeader = &textureHeader;
  }

  auto info = readGoldSrcStudioModelInfo(bytes, external);
  if (info.is_error())
  {
    return Error{fmt::format(
      "Failed to read GoldSrc studio model: {}", std::get<Error>(info.error()).msg)};
  }
  auto modelInfo = std::move(info).value();

  // One frame per body value: the model specification's frame index carries the
  // entity's body value.
  auto bodyCount = std::size_t{1};
  for (const auto& bodyPart : modelInfo.bodyParts)
  {
    const auto variantCount = std::max<std::size_t>(bodyPart.variants.size(), 1);
    if (variantCount > MaxBodyFrames || bodyCount > MaxBodyFrames / variantCount)
    {
      bodyCount = MaxBodyFrames;
      logger.warn() << fmt::format(
        "GoldSrc studio model '{}' has more than {} body combinations, only the "
        "first {} are previewed",
        name,
        MaxBodyFrames,
        MaxBodyFrames);
      break;
    }
    bodyCount *= variantCount;
  }

  // The bind pose of every body value; only the first decodes texture pixels, the
  // remaining combinations reuse them through the family textures below.
  auto bindPoses = std::vector<GoldSrcStudioMesh>{};
  bindPoses.reserve(bodyCount);
  for (std::size_t body = 0; body < bodyCount; ++body)
  {
    auto mesh = buildGoldSrcStudioMesh(
      bytes, bodyVariants(modelInfo.bodyParts, body), 0, 0, body == 0, external, 0, 0);
    if (mesh.is_error())
    {
      return Error{fmt::format(
        "Failed to build GoldSrc studio model geometry for body {}: {}",
        body,
        std::get<Error>(mesh.error()).msg)};
    }
    bindPoses.push_back(std::move(mesh).value());
  }

  // The mesh builder resolves a model's textures through the skin table for one
  // family, so one extra pass per remaining family collects that family's pixels.
  const auto skinFamilyCount = std::max<std::size_t>(modelInfo.skinFamilies, 1);
  auto familyTextures = std::vector<std::vector<GoldSrcStudioTexture>>{};
  familyTextures.reserve(skinFamilyCount);
  for (std::size_t family = 0; family < skinFamilyCount; ++family)
  {
    if (family == 0)
    {
      familyTextures.push_back(std::move(bindPoses.front().textures));
      continue;
    }

    auto mesh = buildGoldSrcStudioMesh(
      bytes, bodyVariants(modelInfo.bodyParts, 0), 0, 0, true, external, family, 0);
    if (mesh.is_error())
    {
      return Error{fmt::format(
        "Failed to build GoldSrc studio model skin family {}: {}",
        family,
        std::get<Error>(mesh.error()).msg)};
    }
    familyTextures.push_back(std::move(std::move(mesh).value().textures));
  }

  // The triangles reference the bind pose's texture list, so it decides the number of
  // surfaces even when the model reports different texture metadata. A model whose
  // texture data is unavailable - a missing texture header, for example - falls back to
  // a single surface so its geometry still renders.
  const auto noTextures = familyTextures.empty()
                          || familyTextures.front().empty() && modelInfo.textures.empty();
  const auto surfaceCount = noTextures ? std::size_t{1} : familyTextures.front().size();
  const auto surfaceNameFor = [&](const std::size_t textureIndex) {
    return noTextures ? name : textureName(modelInfo.textures, textureIndex);
  };

  auto model = EntityModelData{PitchType::MdlInverted, Orientation::Oriented};

  // One surface per texture; its skins are the texture's pixels for every skin family,
  // so the specification's skin index selects the family.
  for (std::size_t textureIndex = 0; textureIndex < surfaceCount; ++textureIndex)
  {
    auto& surface = model.addSurface(surfaceNameFor(textureIndex), bodyCount);

    auto skins = std::vector<gl::Material>{};
    skins.reserve(skinFamilyCount);
    for (std::size_t family = 0; family < skinFamilyCount; ++family)
    {
      if (textureIndex < familyTextures[family].size())
      {
        skins.push_back(makeMaterial(
          textureName(modelInfo.textures, textureIndex),
          familyTextures[family][textureIndex]));
      }
    }
    if (skins.empty())
    {
      // No family resolved this texture; a neutral material keeps the surface
      // rendering its geometry.
      skins.push_back(makeFallbackMaterial(surfaceNameFor(textureIndex)));
    }
    surface.setSkins(std::move(skins));
  }

  // Every surface needs exactly one mesh per frame: surfaces index their meshes by
  // frame, so a missing mesh would shift the remaining ones onto the wrong frames.
  // Surfaces without triangles for a frame get an empty mesh to keep the alignment.
  for (std::size_t body = 0; body < bindPoses.size(); ++body)
  {
    const auto& mesh = bindPoses[body];
    const auto bounds = vm::bbox3f::build(mesh.positions).value_or(modelInfo.bounds);
    auto& frame = model.addFrame(fmt::format("body {}", body), bounds);

    for (std::size_t textureIndex = 0; textureIndex < surfaceCount; ++textureIndex)
    {
      // Triangles without texture data, such as when the model's texture header is
      // unavailable, all render on the single fallback surface.
      const auto trianglesWithoutTextures = mesh.triangleTextures.empty() && noTextures;

      auto frameTriangles = std::vector<EntityModelVertex>{};
      for (std::size_t triangle = 0; triangle < mesh.triangles.size(); ++triangle)
      {
        const auto belongsToSurface = triangle < mesh.triangleTextures.size()
                                        ? mesh.triangleTextures[triangle] == textureIndex
                                        : trianglesWithoutTextures;
        if (!belongsToSurface)
        {
          continue;
        }

        for (const auto vertexIndex : mesh.triangles[triangle])
        {
          if (vertexIndex < mesh.positions.size() && vertexIndex < mesh.texCoords.size())
          {
            frameTriangles.emplace_back(
              mesh.positions[vertexIndex],
              vm::vec2f{mesh.texCoords[vertexIndex][0], mesh.texCoords[vertexIndex][1]});
          }
        }
      }

      // Surfaces without triangles for this body value keep an empty mesh so every
      // surface still has one mesh per frame.
      if (frameTriangles.empty())
      {
        model.surface(textureIndex).addMesh(frame, {}, gl::IndexRangeMap{});
        continue;
      }

      auto size = gl::IndexRangeMap::Size{};
      size.inc(gl::PrimType::Triangles, frameTriangles.size());

      auto builder = gl::IndexRangeMapBuilder<EntityModelVertex::Type>{
        frameTriangles.size() * 3, size};
      builder.addTriangles(frameTriangles);

      model.surface(textureIndex).addMesh(frame, builder.vertices(), builder.indices());
    }
  }

  return model;
}

} // namespace tb::mdl
