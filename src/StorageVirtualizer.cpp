#include "StorageVirtualizer.h"

#include <Windows.h>
#include <shlobj.h>

#include <system_error>
#include <iterator>

StorageVirtualizer::StorageVirtualizer() = default;
StorageVirtualizer::~StorageVirtualizer() { DestroySession(); }

bool StorageVirtualizer::CreateSession(std::wstring& error) {
    DestroySession();

    PWSTR tempPath = nullptr;
    const HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &tempPath);
    if (FAILED(hr) || !tempPath) {
        error = L"No se pudo obtener la carpeta local de datos.";
        return false;
    }

    GUID id{};
    CoCreateGuid(&id);
    wchar_t guidText[40]{};
    if (StringFromGUID2(id, guidText, static_cast<int>(std::size(guidText))) == 0) {
        CoTaskMemFree(tempPath);
        error = L"No se pudo crear un identificador de instancia.";
        return false;
    }

    root_ = std::filesystem::path(tempPath) / L"CeitoSandbox" / (L"Session_" + std::wstring(guidText));
    CoTaskMemFree(tempPath);

    std::error_code ec;
    std::filesystem::create_directories(root_ / L"Desktop", ec);
    if (ec) {
        error = L"No se pudo crear la carpeta temporal de esta sesión.";
        root_.clear();
        return false;
    }
    files_.clear();
    return true;
}

bool StorageVirtualizer::StageFile(const std::filesystem::path& source,
                                   std::filesystem::path& stagedPath,
                                   std::wstring& error) {
    if (root_.empty()) {
        error = L"Crea una sesión antes de agregar archivos.";
        return false;
    }
    std::error_code ec;
    if (!std::filesystem::is_regular_file(source, ec) || ec) {
        error = L"Solo se pueden agregar archivos normales.";
        return false;
    }

    auto destination = root_ / L"Desktop" / source.filename();
    for (unsigned int suffix = 1; std::filesystem::exists(destination, ec); ++suffix) {
        destination = root_ / L"Desktop" /
            (source.stem().wstring() + L" (" + std::to_wstring(suffix) + L")" + source.extension().wstring());
        ec.clear();
    }
    std::filesystem::copy_file(source, destination, std::filesystem::copy_options::none, ec);
    if (ec) {
        error = L"No se pudo copiar el archivo a la carpeta de preparación.";
        return false;
    }
    stagedPath = destination;
    files_.push_back(destination);
    return true;
}

void StorageVirtualizer::DestroySession() noexcept {
    if (root_.empty()) return;
    std::error_code ec;
    std::filesystem::remove_all(root_, ec);
    root_.clear();
    files_.clear();
}
