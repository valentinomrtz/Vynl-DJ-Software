#include "SecretStore.h"

#if JUCE_WINDOWS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dpapi.h>

namespace {
juce::MemoryBlock take(DATA_BLOB& blob) {
    juce::MemoryBlock result(blob.pbData, blob.cbData);
    SecureZeroMemory(blob.pbData, blob.cbData);
    LocalFree(blob.pbData);
    return result;
}
}

juce::String secrets::load(const juce::File& file) {
    juce::MemoryBlock data;
    if (!file.existsAsFile() || !file.loadFileAsData(data)) return {};
    DATA_BLOB in{static_cast<DWORD>(data.getSize()), static_cast<BYTE*>(data.getData())}, out{};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return {};
    return take(out).toString();
}

bool secrets::save(const juce::File& file, const juce::String& text) {
    const auto utf8 = text.toStdString();
    DATA_BLOB in{static_cast<DWORD>(utf8.size()),
                 reinterpret_cast<BYTE*>(const_cast<char*>(utf8.data()))}, out{};
    if (!CryptProtectData(&in, L"VYNL", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    const auto block = take(out);
    // Escritura atómica: un refresh token de un solo uso no se puede perder a medias.
    return file.getParentDirectory().createDirectory().wasOk()
        && file.replaceWithData(block.getData(), block.getSize());
}
#else
juce::String secrets::load(const juce::File&) { return {}; }
bool secrets::save(const juce::File&, const juce::String&) { return false; }
#endif
