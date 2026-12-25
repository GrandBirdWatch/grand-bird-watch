#include "stream_index.hpp"
#include "vfs_index.hpp"
#include "pool_io.hpp"
#include "planner.hpp"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>
#include <iostream>

// Use the same indexers as vise-vfs.asi without a game process.
int main(int argc, char** argv) {
    if (argc != 3) return 2;
    namespace fs = std::filesystem;
    using namespace vise_vfs;
    const fs::path mods(argv[1]);
    VfsIndex loose;
    loose.scan(mods);
    for (const auto* path : {
        "common:/data/ai/discoverablecollections.meta",
        "story000:/data/metadata/progression/stats_story000.zmt",
        "platform:/packs/base/data/metapeds.zmt", "platform:/packs/base/data/kitped_definitions.zmt",
        "platform:/packs/base/models/metapeds_c.zmt", "platform:/packs/base/models/metaped_textures_c.zmt"
    }) {
        if (!loose.has_override(path)) {
            std::cerr << "Missing mount " << path << "\n";
            return 3;
        }
    }
    if (loose.has_override("platform:/data/ai/ambientpedmodelsets.zmt")) return 11;
    // TTDB is opened by the native file loader, outside the VISE mount table.
    const auto store = fs::path("data/ttdb/peds/ttdb_peds_2_3.ttpf");
    if (fs::exists(mods/"rpf"/store) || fs::exists(mods/"g"/store)) {
        std::cerr << "Found obsolete full texture store\n";
        return 7;
    }
    // Run the release plugin's actual parser and planner against the local
    // game directory. This exercises all mip splits and the append-only index.
    using namespace vise_textures;
    std::vector<NamedDgtex> files;
    for (auto& entry : fs::directory_iterator(mods/"textures"/"Kingfisher")) {
        if (entry.path().extension() != ".dgtex") continue;
        std::ifstream in(entry.path(), std::ios::binary);
        std::vector<uint8_t> bytes(std::istreambuf_iterator<char>{in}, {});
        auto& file = files.emplace_back();
        file.file = entry.path().filename().string();
        auto error = parse_dgtex(bytes, file.file, file.item);
        if (!error.empty()) { std::cerr << error << "\n"; return 8; }
    }
    std::vector<PoolPlan> plans;
    std::vector<std::string> log;
    StockPool original;
    auto reader = [&](const std::string& rel, StockPool& out) {
        auto error = read_stock_pool_file(argv[2], rel, out);
        original = out;
        return error;
    };
    const auto error = plan_all(files, reader, plans, log);
    for (auto& line : log) std::cout << line << "\n";
    if (!error.empty() || files.size() != 12 || plans.size() != 1) return 9;
    const auto& plan = plans.front();
    if (plan.added != 12 || plan.replaced || plan.spans.size() != 12 ||
        plan.keys.size() != original.keys.size() + 12 ||
        !std::equal(original.keys.begin(), original.keys.end(), plan.keys.begin()) ||
        !std::equal(original.records.begin(), original.records.end(), plan.records.begin()) ||
        !std::equal(original.chunks.begin(), original.chunks.end()-1, plan.new_chunks.begin())) return 10;
    StreamIndex stream;
    const auto stats = stream.scan(mods / "stream");
    if (stats.skipped_stem_collisions != 0) return 4;
    std::set<std::string> expected;
    for (const auto* species : {"kingfisher","nightheron","blackbird","nightjar"}) {
        const auto bird = std::string("crb_") + species + "_m_00";
        expected.insert(bird + ".zkit");
        expected.insert(std::string("crb_") + species + "_rig_00.zft");
        for (const auto* part : {"body", "feather", "teeth"})
            for (const auto* lod : {"", "+hi", "+lo"})
                expected.insert(bird + "_" + part + "_00" + lod + ".zdd");
    }
    for (const auto& item : stream.snapshot_entries()) {
        if (!item.stem.starts_with("crb_")) continue;
        if (expected.erase(item.stem + "." + item.ext) != 1 ||
            !is_early_addon_path(item.local_utf8_path) || item.file_size <= 16) return 5;
    }
    if (!expected.empty()) return 6;
    std::cout << "PASS: 6 VISE paths, 44 early add-ons and no full TTDB redirect.\n";
}
