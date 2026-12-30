// Muestra qué bytes cambian al tocar una controladora HID de Native Instruments.
// Sirve para documentar su protocolo. Solo lee: nunca escribe en el dispositivo.
//
// Uso: vynl_hid_monitor [segundos]     (30 por defecto)
#include <hidapi.h>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {
constexpr unsigned short kNativeInstruments = 0x17cc;
constexpr unsigned short kS2Mk3 = 0x1710;

struct HidLibrary {
    bool ready = hid_init() == 0;
    ~HidLibrary() { hid_exit(); }
};
struct CloseDevice {
    void operator()(hid_device* d) const { hid_close(d); }
};
}

int main(int argc, char** argv) {
    const int seconds = argc > 1 ? std::atoi(argv[1]) : 30;
    const HidLibrary library;
    if (!library.ready) {
        std::fprintf(stderr, "No se pudo iniciar hidapi\n");
        return 1;
    }

    std::string path;
    auto* list = hid_enumerate(kNativeInstruments, 0);
    for (auto* d = list; d != nullptr; d = d->next) {
        std::printf("%04hx:%04hx interfaz %d uso %04hx:%04hx  %ls%s\n", d->vendor_id, d->product_id,
                    d->interface_number, d->usage_page, d->usage,
                    d->product_string != nullptr ? d->product_string : L"(sin nombre)",
                    d->product_id == kS2Mk3 ? "  <- Traktor S2 MK3" : "");
        if (path.empty() || d->product_id == kS2Mk3) path = d->path;
    }
    hid_free_enumeration(list);
    if (path.empty()) {
        std::printf("No hay ninguna controladora de Native Instruments conectada.\n");
        return 2;
    }

    const std::unique_ptr<hid_device, CloseDevice> device(hid_open_path(path.c_str()));
    if (device == nullptr) {
        std::fprintf(stderr, "No se pudo abrir. Cierra Traktor y vuelve a probar. %ls\n", hid_error(nullptr));
        return 3;
    }

    std::printf("Escuchando %d s. Toca un control cada vez.\n", seconds);
    std::map<int, std::vector<unsigned char>> previous; // por identificador de informe
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    while (elapsed() < seconds) {
        std::array<unsigned char, 256> buffer{};
        const int size = hid_read_timeout(device.get(), buffer.data(), buffer.size(), 100);
        if (size < 0) {
            std::fprintf(stderr, "Lectura interrumpida: %ls\n", hid_error(device.get()));
            return 4;
        }
        if (size == 0) continue;
        const std::vector<unsigned char> report(buffer.begin(), buffer.begin() + size);
        auto& last = previous[report[0]];
        if (last.size() != report.size()) {
            std::printf("%7.3f informe %02x, %d bytes (estado inicial)\n", elapsed(), report[0], size);
        } else if (last != report) {
            std::printf("%7.3f informe %02x:", elapsed(), report[0]);
            for (std::size_t i = 1; i < report.size(); ++i)
                if (report[i] != last[i]) std::printf("  [%zu] %02x->%02x", i, last[i], report[i]);
            std::printf("\n");
        }
        std::fflush(stdout);
        last = report;
    }
    return 0;
}
