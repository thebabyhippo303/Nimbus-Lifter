// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// agb_alpha_probe (DEV-ONLY tool, never packaged; gba #798/#880, approved #882): how a GBA game's real uploads handle transparency at the
// native-layer boundary. Each picture-state file a GBA host wrote with --dump-at (u<console>-<frame>.bin: VRAM 0x18000, palette 0x400,
// OAM 0x400, video IO 0x60) goes through agb_capture_scene with the real pack resolver (nimbus_agb_assets_resolve), exactly as live play
// captures a frame (renderer/base/native/sagas/agb_compositor.cpp:146), with a fresh capture cache per file and the pack tier set the way
// capture sets it for that resolver (:153). Nothing is drawn: the counts are taken at the resolver and on the scene's materials, i.e. the
// HD texels the native layers upload (agb_native_layers.cpp:118-125) after the tier downsample (agb_compositor.cpp:77-82).
// Per file and class (BG 4bpp, BG 8bpp/affine, OBJ 4bpp, OBJ 8bpp; capture resolves each distinct cell key once per frame):
//   keys       distinct cell keys resolved          idx0       keys whose source indices include index 0 (transparent pixels)
//   hits       keys the pack answers                 a0/ap/a255 HD texels uploaded with alpha 0 / 1..254 / 255 (after the tier)
//   src0px     index-0 source pixels of the hit keys (for an identity pack built from the originals, a0 = src0px * (8*tier/8)^2)
// and, apart from tile alpha (the shader blends from registers only, agb_native_layers_shader.h:143-149), the frame's blend state:
//   DISPCNT, BLDCNT, BLDALPHA, BLDY, backdrop colour (palette 0), OAM entries visible with OBJ mode 1 (semi-transparent) / 2 (window).
//   agb_alpha_probe DUMP_DIR --map PACK.nagbmap --images IMAGE_ROOT [--tier N]      exit 0 = every file captured
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "agb_compositor.h"
#include "agb_assets.h"

namespace aurora::webgpu {wgpu::Device g_device;wgpu::Queue g_queue;wgpu::Instance g_instance;}

namespace {
enum Cls { BG4, BG8, OBJ4, OBJ8, NCLS };
const char* kName[NCLS] = {"bg4", "bg8", "obj4", "obj8"};
struct Count { uint64_t keys = 0, idx0 = 0, hits = 0, src0px = 0, a0 = 0, ap = 0, a255 = 0; };
struct Probe {
  NimbusAgbAssetMap* map = nullptr;
  nimbus::sagas::AgbSceneCaptureCache* cache = nullptr;
  Count c[NCLS];
  std::unordered_map<uint64_t, int> material_class;      // material identity -> class (agb_compositor.cpp:76)
};
unsigned zeros(const uint8_t* p, bool c256) {
  unsigned n = 0;
  if (c256) { for (int i = 0; i < 64; i++) n += p[i] == 0; }
  else { for (int i = 0; i < 32; i++) { n += (p[i] & 15) == 0; n += (p[i] >> 4) == 0; } }
  return n;
}
int resolve(void* user, const NimbusAgbTileKey* key, NimbusAgbHdTile* out) {
  auto* pr = static_cast<Probe*>(user);
  const int cls = (key->object ? OBJ4 : BG4) + (key->colors256 ? 1 : 0);
  Count& c = pr->c[cls];
  const unsigned z = zeros(key->indices, key->colors256);
  c.keys++; if (z) c.idx0++;
  const int hit = nimbus_agb_assets_resolve(pr->map, key, out);
  if (hit) {
    c.hits++; c.src0px += z;
    uint64_t k[5] = {key->tile_hash, key->context_hash, key->display_flips, pr->cache->asset_epoch(), pr->cache->tier()};
    pr->material_class[nimbus_agb_context_hash(k) | UINT64_C(0x8000000000000000)] = cls;
  }
  return hit;
}
uint16_t r16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) { std::fprintf(stderr, "usage: agb_alpha_probe DUMP_DIR --map PACK.nagbmap --images IMAGE_ROOT [--tier N]\n"); return 1; }
  const std::string dir = argv[1]; std::string map_path, images; unsigned tier = 0;
  for (int i = 2; i + 1 < argc; i += 2) {
    if (!std::strcmp(argv[i], "--map")) map_path = argv[i + 1];
    else if (!std::strcmp(argv[i], "--images")) images = argv[i + 1];
    else if (!std::strcmp(argv[i], "--tier")) tier = unsigned(std::atoi(argv[i + 1]));
    else { std::fprintf(stderr, "unknown option %s\n", argv[i]); return 1; }
  }
  Probe pr;
  pr.map = nimbus_agb_assets_open(map_path.c_str(), images.c_str(), size_t(256) << 20);
  const char* err = nimbus_agb_assets_error(pr.map);                             // "" when the map opened (agb_assets.cpp:137)
  if (!pr.map || (err && *err)) { std::fprintf(stderr, "pack: %s\n", err ? err : "open failed"); return 1; }
  std::vector<std::filesystem::path> files;
  for (const auto& e : std::filesystem::directory_iterator(dir))
    if (e.path().extension() == ".bin" && e.path().filename().string().rfind("u", 0) == 0) files.push_back(e.path());
  std::sort(files.begin(), files.end());
  std::printf("# file\tclass\tkeys\tidx0\thits\tsrc0px\ta0\tap\ta255\n");
  std::printf("# file\tblend\tDISPCNT\tBLDCNT\tBLDALPHA\tBLDY\tbackdrop\tobj_semi\tobj_window\n");
  Count total[NCLS]; int bad = 0; unsigned done = 0, frame_semi = 0, frame_blend = 0;
  for (const auto& f : files) {
    std::ifstream in(f, std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), {});
    if (b.size() != 0x18000 + 0x400 + 0x400 + 0x60) { std::printf("%s\tBAD-SIZE\t%zu\n", f.filename().c_str(), b.size()); bad++; continue; }
    const uint8_t *vram = b.data(), *pal = b.data() + 0x18000, *oam = b.data() + 0x18400, *io = b.data() + 0x18800;
    const NimbusAgbGraphicsSnapshot s{vram, pal, oam, io, 0x18000, 0x400, 0x400, 0x60, uint64_t(done + 1), 0, 160};
    nimbus::sagas::AgbSceneCaptureCache cache; cache.tier(tier);
    nimbus_agb_assets_set_tier(pr.map, cache.tier()); cache.asset_epoch(nimbus_agb_assets_epoch(pr.map));   // as capture does (:153)
    pr.cache = &cache; for (auto& c : pr.c) c = Count{}; pr.material_class.clear();
    auto scene = nimbus::sagas::agb_capture_scene(s, resolve, &pr, &cache, 0, nullptr);
    if (!scene) { std::printf("%s\tNOT-CAPTURED\n", f.filename().c_str()); bad++; continue; }
    std::unordered_map<uint64_t, bool> counted;                                   // a material shared by several cells counts once
    for (const auto& m : scene->materials) {
      if (!m || !counted.emplace(m->identity, true).second) continue;
      auto it = pr.material_class.find(m->identity); if (it == pr.material_class.end()) continue;
      Count& c = pr.c[it->second];
      for (uint32_t px : m->pixels) { const uint32_t a = px >> 24; if (!a) c.a0++; else if (a == 255) c.a255++; else c.ap++; }
    }
    for (int k = 0; k < NCLS; k++) {
      const Count& c = pr.c[k];
      if (c.keys) std::printf("%s\t%s\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n", f.filename().c_str(), kName[k], (unsigned long long)c.keys,
                              (unsigned long long)c.idx0, (unsigned long long)c.hits, (unsigned long long)c.src0px, (unsigned long long)c.a0,
                              (unsigned long long)c.ap, (unsigned long long)c.a255);
      total[k].keys += c.keys; total[k].idx0 += c.idx0; total[k].hits += c.hits; total[k].src0px += c.src0px;
      total[k].a0 += c.a0; total[k].ap += c.ap; total[k].a255 += c.a255;
    }
    unsigned semi = 0, win = 0;
    if (r16(io) & 0x1000) for (int i = 0; i < 128; i++) {
      const uint16_t a0 = r16(oam + 8 * i); const unsigned mode = (a0 >> 10) & 3;
      if ((a0 & 0x300) == 0x200) continue;                                        // disabled (not affine, double-size bit set)
      if (mode == 1) semi++; else if (mode == 2) win++;
    }
    const uint16_t bldcnt = r16(io + 0x50);
    if ((bldcnt >> 6) & 3) frame_blend++;
    if (semi) frame_semi++;
    std::printf("%s\tblend\t%04x\t%04x\t%04x\t%04x\t%04x\t%u\t%u\n", f.filename().c_str(), r16(io), bldcnt, r16(io + 0x52), r16(io + 0x54),
                r16(pal), semi, win);
    done++;
  }
  std::printf("# TOTAL over %u files (tier %u, pack scale %u)\n", done, tier, nimbus_agb_assets_scale(pr.map));
  for (int k = 0; k < NCLS; k++) {
    const Count& c = total[k];
    std::printf("TOTAL\t%s\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n", kName[k], (unsigned long long)c.keys, (unsigned long long)c.idx0,
                (unsigned long long)c.hits, (unsigned long long)c.src0px, (unsigned long long)c.a0, (unsigned long long)c.ap, (unsigned long long)c.a255);
  }
  std::printf("TOTAL\tframes with a BLDCNT effect\t%u\tframes with semi-transparent OBJ\t%u\n", frame_blend, frame_semi);
  nimbus_agb_assets_close(pr.map);
  return bad ? 1 : 0;
}
