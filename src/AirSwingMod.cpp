// Air Swing: ayun tangan saat tombol serang dipencet tanpa kena apa pun.
// Khusus Minecraft Bedrock 26.70 arm64. Alamat = RVA, dari aksi.txt.
#include <cstdint>
#include <cstring>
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
void (*gOriginal)(void *) = nullptr;
pl::memory::HookHandle gHook;

template <typename R, typename... A> R vcall(void *obj, size_t offset, A... args) {
  auto *vtable = *static_cast<uintptr_t **>(obj);
  auto fn = reinterpret_cast<R (*)(void *, A...)>(vtable[offset / 8]);
  return fn(obj, args...);
}

// Urutan panggilan di bawah meniru 0x8eb5004 dan 0x8eb7234.
void attackDetour(void *client) {
  gOriginal(client);

  if (!(vcall<uint32_t>(client, 0x428) & 1)) return;
  void *player = vcall<void *>(client, 0x70);
  void *level = vcall<void *>(client, 0x478);
  if (!player || !level) return;
  auto blocked = reinterpret_cast<uint32_t (*)(void *)>(gBase + kBlockedRva);
  if (blocked(player) & 1) return;

  auto *hit = static_cast<const uint8_t *>(vcall<void *>(level, 0xa80));
  if (!hit) return;
  int type;
  std::memcpy(&type, hit + 0x18, sizeof(type)); // 0 block, 1 entity, 2/3 meleset
  if (type != 2 && type != 3) return;

  // swing(sumber, 0); sumber 4 = Attack
  vcall<void>(player, 0x370, int{4}, int{0});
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
  bool load() { return true; }

  bool enable() {
    auto &log = pl::mod::NativeMod::current()->getLogger();
    dl_iterate_phdr(findGame, nullptr);
    if (!gBase) {
      log.error("libminecraftpe.so tidak ketemu");
      return false;
    }
    auto *target = reinterpret_cast<void *>(gBase + kAttackRva);
    if (std::memcmp(target, kExpected, sizeof(kExpected)) != 0) {
      log.error("byte di 0x{:x} beda (versi game lain?), hook dibatalkan", kAttackRva);
      return false;
    }
    gHook = pl::memory::HookHandle(target, reinterpret_cast<void *>(&attackDetour),
                                   reinterpret_cast<void **>(&gOriginal));
    if (!gHook.installed()) {
      log.error("gagal memasang hook");
      return false;
    }
    log.info("Air Swing aktif");
    return true;
  }

  bool disable() {
    gHook.reset();
    return true;
  }
};

AirSwingMod gMod;

} // namespace

PL_REGISTER_MOD(AirSwingMod, gMod);