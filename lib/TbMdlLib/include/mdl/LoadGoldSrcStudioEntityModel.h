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

#include "base/Result.h"
#include "fs/Reader.h"
#include "mdl/EntityModel.h"

#include <filesystem>
#include <string>

namespace tb
{
class Logger;

namespace fs
{
class FileSystem;
}

namespace mdl
{

/**
 * Detects a GoldSrc studio model (.mdl, "IDST" version 10), the format used by
 * Half-Life point entities such as cycler and cycler_sprite with model paths.
 */
bool canLoadGoldSrcStudioEntityModel(
  const std::filesystem::path& path, fs::Reader reader);

/**
 * Loads a GoldSrc studio model for the map view.
 *
 * The model's skin families become the surface skins, so a model specification with a
 * skin index selects the matching family, which is what the engine's studio renderer
 * shows for the entity's skin value. Body variants become model frames: the engine
 * picks each body part's variant from the entity's body value with modular arithmetic,
 * and this loader applies the same arithmetic when generating the frames, so a
 * specification whose frame index is the entity's body value shows the combination the
 * game renders.
 */
Result<EntityModelData> loadGoldSrcStudioEntityModel(
  const std::string& name,
  const std::filesystem::path& path,
  fs::Reader reader,
  const fs::FileSystem& fs,
  Logger& logger);

} // namespace mdl
} // namespace tb
