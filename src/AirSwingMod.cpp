// Air Swing: ayun tangan saat tombol serang dipencet tanpa kena apa pun.
// Khusus Minecraft Bedrock 26.70 arm64. Alamat = RVA, dari aksi.txt.
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <link.h>

#include "pl/Mod.hpp"
#include "pl/memory/Hook.hpp"

namespace {

constexpr uintptr_t kAttackRva = 0x8eb5004;  // aksi button.destroy_or_attack
constexpr uintptr_t kBlockedRva = 0xf5a8b04; // game batal menyerang kalau ini true

// 12 instruksi pertama di kAttackRva (termasuk mov w1, #0x44)
constexpr uint32_t kExpected[] = {
    0xa9bd7bfd, 0xa90157f6, 0xa9024ff4, 0x910003fd, 0xf9400008, 0xaa0003f3,
    0xf9421508, 0xd63f0100, 0x360004e0, 0xf9400268, 0xaa1303e0, 0x52800881};

uintptr_t gBase = 0;
std::string gLogPath;

// Catatan diagnosa: ditulis ke folder mod dan (kalau boleh) ke folder Download.
void note(const char *format, ...) {
  char line[256];
  va_list args;
  va_start(args, format);
  std::vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  const char *paths[] = {gLogPath.c_str(), "/storage/emulated/0/Download/airswing.log"};
  for (const char *path : paths) {
    if (FILE *file = std::fopen(path, "a")) {
      std::fprintf(file, "%s\n", line);
      std::fclose(file);
    }
  }
}

// Empat aksi tombol. Cuma destroy_or_attack yang mengayun; sisanya hanya dicatat.
struct Action {
  const char *name;
  uintptr_t rva;
  void (*original)(void *);
  pl::memory::HookHandle hook;
  int count;
};
Action gActions[] = {
    {"destroy_or_attack", kAttackRva, nullptr, {}, 0},
    {"destroy_or_interact", 0x8eb519c, nullptr, {}, 0},
    {"build_or_attack", 0x8eb5268, nullptr, {}, 0},
    {"build_or_attack_or_block_select", 0x8eb5334, nullptr, {}, 0}};

template <typename R, typename... A> R vcall(void *obj, size_t offset, A... args) {
  auto *vtable = *static_cast<uintptr_t **>(obj);
  auto fn = reinterpret_cast<R (*)(void *, A...)>(vtable[offset / 8]);
  return fn(obj, args...);
}

// Urutan panggilan di bawah meniru 0x8eb5004 dan 0x8eb7234.
void swingIfMiss(void *client, bool log) {
  if (!(vcall<uint32_t>(client, 0x428) & 1)) {
    if (log) note("  stop: cek 0x428 false");
    return;
  }
  void *player = vcall<void *>(client, 0x70);
  void *level = vcall<void *>(client, 0x478);
  if (!player || !level) {
    if (log) note("  stop: player=%p level=%p", player, level);
    return;
  }
  auto blocked = reinterpret_cast<uint32_t (*)(void *)>(gBase + kBlockedRva);
  if (blocked(player) & 1) {
    if (log) note("  stop: blocked true");
    return;
  }
  auto *hit = static_cast<const uint8_t *>(vcall<void *>(level, 0xa80));
  if (!hit) {
    if (log) note("  stop: hit kosong");
    return;
  }
  int type;
  std::memcpy(&type, hit + 0x18, sizeof(type)); // 0 block, 1 entity, 2/3 meleset
  if (log) note("  tipe target = %d", type);
  if (type != 2 && type != 3) return;

  // swing(sumber, 0); sumber 4 = Attack
  vcall<void>(player, 0x370, int{4}, int{0});
  if (log) note("  swing dipanggil");
}

template <int I> void detour(void *client) {
  Action &action = gActions[I];
  const bool log = action.count < 20;
  if (log) note("tombol %s (#%d)", action.name, ++action.count);
  action.original(client);
  if (I == 0) swingIfMiss(client, log);
}

int findGame(dl_phdr_info *info, size_t, void *) {
  if (info->dlpi_name && std::strstr(info->dlpi_name, "libminecraftpe.so")) {
    gBase = info->dlpi_addr;
    return 1;
  }
  return 0;
}

class AirSwingMod {
public:
  bool load() {
    gLogPath = (pl::mod::NativeMod::current()->getModDir() / "airswing.log").string();
    note("== Air Swing diag v2: load");
    return true;
  }

  bool enable() {
    dl_iterate_phdr(findGame, nullptr);
    note("enable: base=0x%lx", static_cast<unsigned long>(gBase));
    if (!gBase) return false;
    void (*detours[])(void *) = {detour<0>, detour<1>, detour<2>, detour<3>};
    for (int i = 0; i < 4; ++i) {
      Action &action = gActions[i];
      auto *target = reinterpret_cast<void *>(gBase + action.rva);
      // tiga aksi lain beda angka tombol, jadi cukup 8 instruksi pertama
      const size_t size = i == 0 ? sizeof(kExpected) : 8 * sizeof(uint32_t);
      if (std::memcmp(target, kExpected, size) != 0) {
        note("%s: byte beda, tidak di-hook", action.name);
        continue;
      }
      action.hook = pl::memory::HookHandle(target, reinterpret_cast<void *>(detours[i]),
                                           reinterpret_cast<void **>(&action.original));
      note("%s: hook %s", action.name, action.hook.installed() ? "OK" : "GAGAL");
    }
    return true;
  }

  bool disable() {
    for (Action &action : gActions) action.hook.reset();
    return true;
  }
};

AirSwingMod gMod;

} // namespace

PL_REGISTER_MOD(AirSwingMod, gMod);