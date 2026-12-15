#pragma once
// BUG-5: the port's own moment between ticks for the frame it is drawing. The port blends the game's
// camera between the last two ticks by an alpha it works out from when the frame will be shown
// (frontend/interpolation.cpp, set_frame_alpha), and keeps it in its pacing state (frontend/state.h,
// Pacing::last_alpha) before the views begin. No interface call gives it, so the mod reads it there:
// the executable keeps its symbol table, and `openrac::frontend::pacing` is a global. Its layout is
// checked by the symbol's size, and views.h uses the value only while it agrees with the alpha it
// measures on the frames drawn (measure_alpha); otherwise the mod's own guess stands.
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#ifdef __linux__
#include <elf.h>
#include <link.h>
#endif

namespace port_pacing {

constexpr const char* kSymbol = "_ZN7openrac8frontend6pacingE";
constexpr std::uint64_t kSize = 0x68;         // sizeof(Pacing) in OpenRAC 1.2.0
constexpr std::uint64_t kLastAlpha = 0x48;    // Pacing::last_alpha (a float)

#ifdef __linux__
inline std::uintptr_t main_base() {
    std::uintptr_t base = 0;
    dl_iterate_phdr([](dl_phdr_info* info, std::size_t, void* out) {
        *static_cast<std::uintptr_t*>(out) = info->dlpi_addr;   // the first is the program itself
        return 1;
    }, &base);
    return base;
}

// The address of the port's last_alpha, or null (no symbol, another layout).
inline const float* find_last_alpha(std::string& why) {
    std::ifstream f("/proc/self/exe", std::ios::binary);
    if (!f) return why = "no /proc/self/exe", nullptr;
    Elf64_Ehdr eh{};
    if (!f.read(reinterpret_cast<char*>(&eh), sizeof eh) || std::memcmp(eh.e_ident, ELFMAG, SELFMAG) ||
        eh.e_ident[EI_CLASS] != ELFCLASS64 || eh.e_shentsize != sizeof(Elf64_Shdr))
        return why = "not a 64-bit ELF", nullptr;
    std::vector<Elf64_Shdr> sh(eh.e_shnum);
    f.seekg(static_cast<std::streamoff>(eh.e_shoff));
    if (!f.read(reinterpret_cast<char*>(sh.data()), static_cast<std::streamsize>(sh.size() * sizeof(Elf64_Shdr))))
        return why = "no section headers", nullptr;
    for (const auto& s : sh) {
        if (s.sh_type != SHT_SYMTAB || s.sh_link >= sh.size() || s.sh_entsize != sizeof(Elf64_Sym)) continue;
        const auto& strs = sh[s.sh_link];
        std::vector<char> names(strs.sh_size);
        f.seekg(static_cast<std::streamoff>(strs.sh_offset));
        if (!f.read(names.data(), static_cast<std::streamsize>(names.size()))) return why = "no string table", nullptr;
        const std::size_t count = s.sh_size / sizeof(Elf64_Sym);
        std::vector<Elf64_Sym> syms(count);
        f.seekg(static_cast<std::streamoff>(s.sh_offset));
        if (!f.read(reinterpret_cast<char*>(syms.data()), static_cast<std::streamsize>(count * sizeof(Elf64_Sym))))
            return why = "no symbol table", nullptr;
        for (const auto& sym : syms) {
            if (sym.st_name >= names.size() || std::strcmp(names.data() + sym.st_name, kSymbol)) continue;
            if (sym.st_size != kSize) return why = "the port's pacing has another size (" + std::to_string(sym.st_size) + ")", nullptr;
            return reinterpret_cast<const float*>(main_base() + sym.st_value + kLastAlpha);
        }
    }
    return why = "no symbol " + std::string(kSymbol), nullptr;
}
#else
inline const float* find_last_alpha(std::string& why) { return why = "not on this system", nullptr; }
#endif

}  // namespace port_pacing
