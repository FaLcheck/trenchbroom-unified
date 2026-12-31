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

#include "TestParserStatus.h"
#include "base/Logger.h"
#include "fs/DiskFileSystem.h"
#include "fs/Reader.h"
#include "fs/VirtualFileSystem.h"
#include "mdl/CatchConfig.h"
#include "mdl/Entity.h"
#include "mdl/EntityPropertiesVariableStore.h"
#include "mdl/FgdParser.h"
#include "mdl/GoldSrcStudioModel.h"
#include "mdl/LoadGoldSrcStudioEntityModel.h"
#include "mdl/ModelDefinition.h"

#include "kd/result.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

namespace tb::mdl
{
namespace
{

struct StudioHeader
{
  int32_t id{};
  int32_t version{};
  char name[64]{};
  int32_t length{};
  float eyeposition[3]{};
  float min[3]{};
  float max[3]{};
  float bbmin[3]{};
  float bbmax[3]{};
  int32_t flags{};
  int32_t numbones{};
  int32_t boneindex{};
  int32_t numbonecontrollers{};
  int32_t bonecontrollerindex{};
  int32_t numhitboxes{};
  int32_t hitboxindex{};
  int32_t numseq{};
  int32_t seqindex{};
  int32_t numseqgroups{};
  int32_t seqgroupindex{};
  int32_t numtextures{};
  int32_t textureindex{};
  int32_t texturedataindex{};
  int32_t numskinref{};
  int32_t numskinfamilies{};
  int32_t skinindex{};
  int32_t numbodyparts{};
  int32_t bodypartindex{};
  int32_t numattachments{};
  int32_t attachmentindex{};
  int32_t soundtable{};
  int32_t soundindex{};
  int32_t soundgroups{};
  int32_t soundgroupindex{};
  int32_t numtransitions{};
  int32_t transitionindex{};
};

struct StudioBone
{
  char name[32]{};
  int32_t parent{};
  int32_t flags{};
  int32_t bonecontroller[6]{};
  float value[6]{};
  float scale[6]{};
};

struct StudioTexture
{
  char name[64]{};
  int32_t flags{};
  int32_t width{};
  int32_t height{};
  int32_t index{};
};

struct StudioBodyPart
{
  char name[64]{};
  int32_t nummodels{};
  int32_t base{};
  int32_t modelindex{};
};

struct StudioModel
{
  char name[64]{};
  int32_t type{};
  float boundingradius{};
  int32_t nummesh{};
  int32_t meshindex{};
  int32_t numverts{};
  int32_t vertinfoindex{};
  int32_t vertindex{};
  int32_t numnorms{};
  int32_t norminfoindex{};
  int32_t normindex{};
  int32_t numgroups{};
  int32_t groupindex{};
};

struct StudioMesh
{
  int32_t numtris{};
  int32_t triindex{};
  int32_t skinref{};
  int32_t numnorms{};
  int32_t normindex{};
};

struct StudioTriVertex
{
  int16_t vertex[3]{};
  int16_t normal{};
};

void writeAt(
  std::vector<std::uint8_t>& data,
  const std::size_t offset,
  const void* value,
  const std::size_t size)
{
  if (data.size() < offset + size)
  {
    data.resize(offset + size);
  }
  std::memcpy(data.data() + offset, value, size);
}

template <typename T>
void writeAt(std::vector<std::uint8_t>& data, const std::size_t offset, const T& value)
{
  writeAt(data, offset, &value, sizeof(T));
}

/**
 * One body part with two variants and two skin families, so the loader's frame and skin
 * tables are both observable. Variant 0 places its single vertex on the second bone,
 * which is offset by ten units; variant 1 keeps the vertex on the root bone.
 */
std::vector<std::uint8_t> makeStudioModel()
{
  const auto headerSize = sizeof(StudioHeader);
  const auto boneOffset = headerSize;
  const auto textureOffset = boneOffset + 2 * sizeof(StudioBone);
  const auto bodyPartOffset = textureOffset + sizeof(StudioTexture);
  const auto modelOffset = bodyPartOffset + sizeof(StudioBodyPart);
  const auto meshOffset = modelOffset + 2 * sizeof(StudioModel);
  // Each variant stores one triangle strip: a count, three 4-short vertices, a zero.
  const auto stripSize = 2 + 3 * sizeof(StudioTriVertex) + 2;
  const auto triangleOffset = meshOffset + 2 * sizeof(StudioMesh);
  const auto vertexInfoOffset = triangleOffset + 2 * stripSize;
  const auto vertexOffset = vertexInfoOffset + 2 * 3;
  // Two skin families with one reference each; both point at the only texture.
  const auto skinTableOffset = vertexOffset + 2 * 36;
  const auto totalSize = skinTableOffset + 2 * 2;

  auto data = std::vector<std::uint8_t>{};
  auto header = StudioHeader{};
  header.id = 0x54534449; // "IDST"
  header.version = 10;
  std::strncpy(header.name, "testmodel", sizeof(header.name) - 1);
  header.min[0] = -8.0f;
  header.min[1] = -8.0f;
  header.min[2] = -8.0f;
  header.max[0] = 16.0f;
  header.max[1] = 8.0f;
  header.max[2] = 8.0f;
  header.numbones = 2;
  header.boneindex = int32_t(boneOffset);
  header.numseq = 0;
  header.numseqgroups = 2;
  header.numtextures = 1;
  header.textureindex = int32_t(textureOffset);
  header.numskinref = 1;
  header.numskinfamilies = 2;
  header.skinindex = int32_t(skinTableOffset);
  header.numbodyparts = 1;
  header.bodypartindex = int32_t(bodyPartOffset);
  writeAt(data, 0, header);
  data.resize(totalSize);

  auto rootBone = StudioBone{};
  std::strncpy(rootBone.name, "root", sizeof(rootBone.name) - 1);
  rootBone.parent = -1;
  writeAt(data, boneOffset, rootBone);

  auto childBone = StudioBone{};
  std::strncpy(childBone.name, "child", sizeof(childBone.name) - 1);
  childBone.parent = 0;
  childBone.value[0] = 10.0f;
  writeAt(data, boneOffset + sizeof(StudioBone), childBone);

  auto texture = StudioTexture{};
  std::strncpy(texture.name, "brick", sizeof(texture.name) - 1);
  texture.width = 64;
  texture.height = 64;
  writeAt(data, textureOffset, texture);

  auto bodyPart = StudioBodyPart{};
  std::strncpy(bodyPart.name, "body", sizeof(bodyPart.name) - 1);
  bodyPart.nummodels = 2;
  bodyPart.base = 0;
  bodyPart.modelindex = int32_t(modelOffset);
  writeAt(data, bodyPartOffset, bodyPart);

  for (auto variant = std::size_t{0}; variant < 2; ++variant)
  {
    auto model = StudioModel{};
    std::strncpy(model.name, variant == 0 ? "body_a" : "body_b", sizeof(model.name) - 1);
    model.nummesh = 1;
    model.meshindex = int32_t(meshOffset + variant * sizeof(StudioMesh));
    model.numverts = 3;
    model.vertinfoindex = int32_t(vertexInfoOffset + variant * 3);
    model.vertindex = int32_t(vertexOffset + variant * 36);
    writeAt(data, modelOffset + variant * sizeof(StudioModel), model);

    auto mesh = StudioMesh{};
    mesh.numtris = 1;
    mesh.triindex = int32_t(triangleOffset + variant * stripSize);
    writeAt(data, meshOffset + variant * sizeof(StudioMesh), mesh);

    const auto stripStart = triangleOffset + variant * stripSize;
    writeAt(data, stripStart, int16_t{3});
    for (auto corner = std::size_t{0}; corner < 3; ++corner)
    {
      auto triangle = StudioTriVertex{};
      triangle.vertex[0] = int16_t(corner);
      writeAt(data, stripStart + 2 + corner * sizeof(StudioTriVertex), triangle);
    }
    writeAt(data, stripStart + 2 + 3 * sizeof(StudioTriVertex), int16_t{0});

    const auto points = std::array<std::array<float, 3>, 3>{
      std::array<float, 3>{variant == 0 ? 1.0f : 2.0f, 0.0f, 0.0f},
      std::array<float, 3>{12.0f, 12.0f, 0.0f},
      std::array<float, 3>{-12.0f, 12.0f, 0.0f}};
    for (auto vertex = 0; vertex < 3; ++vertex)
    {
      writeAt(
        data,
        vertexInfoOffset + variant * 3 + std::size_t(vertex),
        static_cast<std::uint8_t>(variant == 0 ? 1 : 0));
      writeAt(
        data,
        vertexOffset + variant * 36 + std::size_t(vertex) * 12,
        points[std::size_t(vertex)].data(),
        12);
    }
  }

  writeAt(data, skinTableOffset, uint16_t{0});
  writeAt(data, skinTableOffset + 2, uint16_t{0});

  return data;
}

fs::Reader makeReader(const std::vector<std::uint8_t>& bytes)
{
  return fs::Reader::from(
    reinterpret_cast<const char*>(bytes.data()),
    reinterpret_cast<const char*>(bytes.data() + bytes.size()));
}

} // namespace

TEST_CASE("LoadGoldSrcStudioEntityModel")
{
  auto logger = NullLogger{};
  auto virtualFs = fs::VirtualFileSystem{};

  SECTION("canLoadGoldSrcStudioEntityModel")
  {
    const auto bytes = makeStudioModel();

    CHECK(canLoadGoldSrcStudioEntityModel("models/test.mdl", makeReader(bytes)));
    // The GoldSrc studio format shares its extension with Quake MDL models, so files
    // of other formats must not claim it.
    CHECK_FALSE(canLoadGoldSrcStudioEntityModel("models/test.spr", makeReader(bytes)));
    CHECK_FALSE(canLoadGoldSrcStudioEntityModel(
      "models/test.mdl", makeReader(std::vector<std::uint8_t>{})));
    CHECK_FALSE(canLoadGoldSrcStudioEntityModel(
      "models/test.mdl", makeReader(std::vector<std::uint8_t>(64, 0))));
  }

  SECTION("loads skins as surface skins and body variants as frames")
  {
    const auto bytes = makeStudioModel();

    auto model = loadGoldSrcStudioEntityModel(
      "test", "models/test.mdl", makeReader(bytes), virtualFs, logger);
    REQUIRE(model.is_success());
    auto modelData = std::move(model).value();

    CHECK(modelData.pitchType() == PitchType::MdlInverted);
    CHECK(modelData.orientation() == Orientation::Oriented);

    // Two body values: one frame per body value, named after it.
    CHECK(modelData.frameCount() == 2u);
    REQUIRE(modelData.frame(0u) != nullptr);
    REQUIRE(modelData.frame(1u) != nullptr);
    CHECK(modelData.frame(0u)->name() == "body 0");
    CHECK(modelData.frame(1u)->name() == "body 1");

    // One surface per texture, one skin per skin family.
    CHECK(modelData.surfaceCount() == 1u);
    const auto& surface = modelData.surface(0u);
    CHECK(surface.name() == "brick");
    CHECK(surface.skinCount() == 2u);
    CHECK(surface.frameCount() == 2u);

    // Every frame has its mesh, and the body value selects the rendered variant:
    // variant 0 offsets its first vertex to x = 11, variant 1 keeps x = 2.
    const auto frame0 = surface.framePositions(0u);
    const auto frame1 = surface.framePositions(1u);
    REQUIRE(frame0.size() == 3u);
    REQUIRE(frame1.size() == 3u);
    CHECK(frame0.front() == vm::vec3f{11.0f, 0.0f, 0.0f});
    CHECK(frame1.front() == vm::vec3f{2.0f, 0.0f, 0.0f});
  }

  SECTION("rejects malformed studio models")
  {
    auto truncated = makeStudioModel();
    truncated.resize(32);
    CHECK(loadGoldSrcStudioEntityModel(
            "test", "models/test.mdl", makeReader(truncated), virtualFs, logger)
            .is_error());
  }

  SECTION("renders geometry without texture data")
  {
    // A model whose texture data is unavailable, such as one whose texture header is
    // missing, still renders its geometry on a single fallback surface.
    auto bytes = makeStudioModel();
    writeAt(bytes, 180, int32_t{0}); // numtextures
    writeAt(bytes, 192, int32_t{0}); // numskinref
    writeAt(bytes, 196, int32_t{0}); // numskinfamilies

    auto model = loadGoldSrcStudioEntityModel(
      "test", "models/test.mdl", makeReader(bytes), virtualFs, logger);
    REQUIRE(model.is_success());
    auto modelData = std::move(model).value();

    CHECK(modelData.frameCount() == 2u);
    CHECK(modelData.surfaceCount() == 1u);
    CHECK(modelData.surface(0u).name() == "test");
    CHECK(modelData.surface(0u).skinCount() == 1u);
    CHECK_FALSE(modelData.surface(0u).framePositions(0u).empty());
    CHECK_FALSE(modelData.surface(0u).framePositions(1u).empty());
  }
}

TEST_CASE("LoadGoldSrcStudioEntityModel.fgdSpec")
{
  // The cycler and cycler_sprite class model specs feed the entity's skin and body
  // values into the model specification, which selects the skin family and the body
  // frame the new loader generated.
  const auto file =
    R"(@PointClass size(-16 -16 0, 16 16 72) model({ "path": model, "skin": skin, "frame": body, "scale": scale }) = cycler_sprite : "Sprite Cycler"
[
	model(studio) : "Model"
	skin(integer) : "Skin" : 0
	body(integer) : "Body" : 0
]
)";
  auto parser = FgdParser{file, RgbaF{1.0f, 1.0f, 1.0f, 1.0f}};
  auto status = TestParserStatus{};
  const auto definitions = parser.parseDefinitions(status) | kdl::value();
  REQUIRE(definitions.size() == 1u);
  REQUIRE(definitions.front().pointEntityDefinition.has_value());
  const auto& modelDefinition =
    definitions.front().pointEntityDefinition->modelDefinition;

  const auto entity = Entity{{
    {"classname", "cycler_sprite"},
    {"model", "models/test.mdl"},
    {"skin", "1"},
    {"body", "3"},
  }};
  const auto spec =
    modelDefinition.modelSpecification(EntityPropertiesVariableStore{entity});
  REQUIRE(spec.is_success());
  CHECK(spec.value().path == "models/test.mdl");
  CHECK(spec.value().skinIndex == 1u);
  CHECK(spec.value().frameIndex == 3u);

  // Missing skin and body properties fall back to the first skin family and body value.
  const auto defaults = modelDefinition.modelSpecification(
    EntityPropertiesVariableStore{
      Entity{{{"classname", "cycler_sprite"}, {"model", "models/test.mdl"}}}});
  REQUIRE(defaults.is_success());
  CHECK(defaults.value().skinIndex == 0u);
  CHECK(defaults.value().frameIndex == 0u);
}

TEST_CASE("LoadGoldSrcStudioEntityModel real model")
{
  // Opt-in: the repository ships no GoldSrc game assets. Point TB_GOLDSRC_MODEL at a
  // model from an installed game to validate the loader against real data; a sibling
  // <stem>T.mdl, when the game has one, exercises the external texture header.
  const auto modelPathEnv = std::getenv("TB_GOLDSRC_MODEL");
  if (!modelPathEnv || !*modelPathEnv)
  {
    SKIP("TB_GOLDSRC_MODEL is not set");
  }

  const auto modelPath = std::filesystem::path{modelPathEnv};
  auto stream = std::ifstream{modelPath, std::ios::binary};
  REQUIRE(stream);
  const auto bytes = std::vector<std::uint8_t>{
    std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};

  auto logger = NullLogger{};
  // The loader expects the model path in the form the game filesystem uses, so a
  // sibling <stem>T.mdl resolves relative to the same root.
  auto modelFs = fs::DiskFileSystem{modelPath.parent_path()};
  const auto relativePath = std::filesystem::path{modelPath.filename()};

  auto model = loadGoldSrcStudioEntityModel(
    relativePath.filename().string(), relativePath, makeReader(bytes), modelFs, logger);
  REQUIRE(model.is_success());
  auto modelData = std::move(model).value();

  const auto info = readGoldSrcStudioModelInfo(bytes);
  REQUIRE(info.is_success());
  auto expectedFrames = std::size_t{1};
  for (const auto& bodyPart : info.value().bodyParts)
  {
    expectedFrames *= std::max<std::size_t>(bodyPart.variants.size(), 1);
  }
  expectedFrames = std::min<std::size_t>(expectedFrames, 128);

  CHECK(modelData.frameCount() == expectedFrames);
  CHECK(modelData.surfaceCount() > 0u);
  for (const auto& surface : modelData.surfaces())
  {
    CHECK(surface.skinCount() > 0u);
    // Every surface needs one mesh per frame, or the meshes shift onto wrong frames.
    CHECK(surface.frameMeshCount() == modelData.frameCount());
  }
  for (std::size_t frame = 0; frame < modelData.frameCount(); ++frame)
  {
    const auto* modelFrame = modelData.frame(frame);
    REQUIRE(modelFrame);
    CHECK(modelFrame->bounds().size().x() > 1.0f);

    auto hasPositions = false;
    for (const auto& surface : modelData.surfaces())
    {
      if (!surface.framePositions(frame).empty())
      {
        hasPositions = true;
        break;
      }
    }
    CHECK(hasPositions);
  }
}

} // namespace tb::mdl
