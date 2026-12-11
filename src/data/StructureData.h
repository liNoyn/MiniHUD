// SPDX-License-Identifier: LGPL-3.0-only
// The structure list behind the structure bounding box overlay
// (MiniHUD's DataStorage structure data / StructureStorage).
//
// Java MiniHUD reads the structure starts from the integrated server, or
// gets them from a server side helper mod. On Bedrock 26.60 every chunk
// carries the structures that touch it in its volume data registry (the
// "ChunkBoundingBox" / "StructureType" / "StructureKey" components). The
// integrated server's chunks are read on the server thread in single
// player; otherwise the client's own chunks are used, which only hold what
// the server sent.
//
// The hardcoded spawn areas (Bedrock's structure spawn overrides: witch huts,
// pillager outposts, ocean monuments, nether fortresses) come from the same
// volume data (LevelChunkVolumeData::structureSpawnPos()), an idea from the
// CoralFans "hsa" command.
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "common/ServerData.h"
#include "config/Toggles.h"
#include "util/Geometry.h"

namespace minihud::data {

using StructureBox = common::StructureBox;

struct StructureEntry {
    Structure                 type;
    std::string               id;
    StructureBox              box;        // enclosing box
    std::vector<StructureBox> components; // pieces
};

class StructureData {
public:
    static StructureData& get();

    // Refresh the list around the position (rate limited, async when the
    // integrated server is used).
    void requestUpdate(int dimension, BPos const& center, int chunkRange);
    void clear();

    [[nodiscard]] std::vector<StructureEntry> structures();
    // The hardcoded spawn area spots (the block positions mobs spawn in).
    [[nodiscard]] std::vector<BPos>           spawnAreas();
    [[nodiscard]] std::uint64_t               revision() const { return mRevision; }
    // The structures sent by the MiniHUD server mod for a request.
    void receive(std::vector<common::StructureRecord> const& list, std::vector<BPos> spawnAreas, std::uint64_t generation);

private:
    void setResult(std::vector<StructureEntry> list, std::vector<BPos> spawnAreas, std::uint64_t generation);

    std::mutex                  mMutex;
    std::vector<StructureEntry> mStructures;
    std::vector<BPos>           mSpawnAreas;
    std::atomic<std::uint64_t>  mRevision{0};
    std::uint64_t               mGeneration  = 0;
    std::int64_t                mLastRequest = 0;
    bool                        mPending     = false;
};

} // namespace minihud::data
