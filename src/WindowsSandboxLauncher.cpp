#include "WindowsSandboxLauncher.h"

#include <Windows.h>
#include <shellapi.h>
#include <objbase.h>

#include <fstream>
#include <algorithm>
#include <cwctype>
#include <iterator>
#include <string>
#include <system_error>

namespace {
std::wstring XmlEscape(const std::wstring& input) {
    std::wstring output;
    output.reserve(input.size());
    for (wchar_t ch : input) {
        switch (ch) {
        case L'&': output += L"&amp;"; break;
        case L'<': output += L"&lt;"; break;
        case L'>': output += L"&gt;"; break;
        case L'\"': output += L"&quot;"; break;
        case L'\'': output += L"&apos;"; break;
        default: output += ch; break;
        }
    }
    return output;
}

std::wstring PowerShellLiteral(const std::wstring& input) {
    std::wstring output = L"'";
    for (wchar_t ch : input) {
        output += ch;
        if (ch == L'\'') output += ch;
    }
    output += L"'";
    return output;
}

std::wstring GuidSuffix() {
    GUID id{};
    if (FAILED(CoCreateGuid(&id))) return std::to_wstring(GetTickCount64());
    wchar_t text[40]{};
    if (StringFromGUID2(id, text, static_cast<int>(std::size(text))) == 0)
        return std::to_wstring(GetTickCount64());
    std::wstring result(text);
    result.erase(std::remove(result.begin(), result.end(), L'{'), result.end());
    result.erase(std::remove(result.begin(), result.end(), L'}'), result.end());
    return result;
}

bool WriteUtf8File(const std::filesystem::path& path, const std::wstring& text) {
    const int required = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                             nullptr, 0, nullptr, nullptr);
    if (required < 0) return false;
    std::string bytes(static_cast<size_t>(required), '\0');
    if (required && WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                       bytes.data(), required, nullptr, nullptr) != required)
        return false;
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return false;
    constexpr char bom[] = { static_cast<char>(0xEF), static_cast<char>(0xBB), static_cast<char>(0xBF) };
    file.write(bom, sizeof(bom));
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return file.good();
}

std::wstring PowerShellScript(const std::wstring& fileName, const std::wstring& extension) {
    const auto guestSource = L"C:\\CeitoInput\\" + fileName;
    std::wstring script =
        L"$ErrorActionPreference = 'Stop'\r\n"
        L"$source = " + PowerShellLiteral(guestSource) + L"\r\n"
        L"$deadline = (Get-Date).AddSeconds(60)\r\n"
        L"while (-not (Test-Path -LiteralPath $source) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }\r\n"
        L"if (-not (Test-Path -LiteralPath $source)) { throw ('No se encontró el archivo compartido: ' + $source) }\r\n"
        L"$root = Join-Path $env:TEMP 'CeitoSandbox'\r\n"
        L"New-Item -ItemType Directory -Path $root -Force | Out-Null\r\n"
        L"$target = Join-Path $root " + PowerShellLiteral(fileName) + L"\r\n"
        L"Copy-Item -LiteralPath $source -Destination $target -Force\r\n";

    if (extension == L".EXE") {
        script += L"Start-Process -FilePath $target\r\n";
    } else if (extension == L".MSI") {
        script += L"Start-Process -FilePath 'msiexec.exe' -ArgumentList @('/i', ('\"{0}\"' -f $target))\r\n";
    } else if (extension == L".BAT" || extension == L".CMD") {
        script += L"Start-Process -FilePath $env:ComSpec -ArgumentList ('/c \"{0}\"' -f $target)\r\n";
    } else if (extension == L".PS1") {
        script += L"Start-Process -FilePath 'powershell.exe' -ArgumentList ('-NoProfile -ExecutionPolicy Bypass -File \"{0}\"' -f $target)\r\n";
    } else if (extension == L".ZIP") {
        script += L"$out = Join-Path $root " + PowerShellLiteral(std::filesystem::path(fileName).stem().wstring()) + L"\r\n"
                  L"Expand-Archive -LiteralPath $target -DestinationPath $out -Force\r\n"
                  L"Start-Process -FilePath 'explorer.exe' -ArgumentList ('\"{0}\"' -f $out)\r\n";
    }
    return script;
}
}

bool WindowsSandboxLauncher::IsAvailable() noexcept {
    wchar_t windowsPath[MAX_PATH]{};
    const UINT length = GetWindowsDirectoryW(windowsPath, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return false;
    const std::filesystem::path executable = std::filesystem::path(windowsPath) / L"System32" / L"WindowsSandbox.exe";
    const DWORD attributes = GetFileAttributesW(executable.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool WindowsSandboxLauncher::Launch(const std::filesystem::path& stagedFile,
                                    const std::filesystem::path& sessionRoot,
                                    std::wstring& error) {
    if (FindWindowW(nullptr, L"Windows Sandbox") != nullptr) {
        error = L"Ya hay una instancia de Windows Sandbox abierta. Ciérrala antes de iniciar esta sesión; Windows solo permite una a la vez.";
        return false;
    }
    if (!IsAvailable()) {
        error = L"Windows Sandbox no está disponible en este equipo. No se ejecutó el archivo.";
        return false;
    }
    std::wstring extension = stagedFile.extension().wstring();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](wchar_t ch) { return static_cast<wchar_t>(std::towupper(ch)); });
    if (extension != L".EXE" && extension != L".MSI" && extension != L".BAT" &&
        extension != L".CMD" && extension != L".PS1" && extension != L".ZIP") {
        error = L"Tipo no admitido. Elige un archivo EXE, MSI, BAT, CMD, PS1 o ZIP.";
        return false;
    }

    const std::wstring suffix = GuidSuffix();
    const std::filesystem::path desktop = stagedFile.parent_path();
    const std::filesystem::path script = desktop / (L"CeitoLaunch_" + suffix + L".ps1");
    const std::filesystem::path configuration = sessionRoot / (L"WindowsSandbox_" + suffix + L".wsb");
    if (!WriteUtf8File(script, PowerShellScript(stagedFile.filename().wstring(), extension))) {
        error = L"No se pudo preparar el comando de inicio para Windows Sandbox.";
        return false;
    }

    const std::wstring hostFolder = XmlEscape(std::filesystem::absolute(desktop).wstring());
    const std::wstring guestScript = L"C:\\CeitoInput\\" + script.filename().wstring();
    // The sandbox may finish mounting its read-only folder just after logon. Start
    // PowerShell from the guest first, then invoke the mapped script after a short delay.
    const std::wstring command = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"Start-Sleep -Seconds 3; & '" +
        guestScript + L"'\"";
    const std::wstring xml =
        L"<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        L"<Configuration>\r\n"
        L"  <vGPU>Disable</vGPU>\r\n"
        L"  <Networking>Disable</Networking>\r\n"
        L"  <ClipboardRedirection>Disable</ClipboardRedirection>\r\n"
        L"  <AudioInput>Disable</AudioInput>\r\n"
        L"  <VideoInput>Disable</VideoInput>\r\n"
        L"  <PrinterRedirection>Disable</PrinterRedirection>\r\n"
        L"  <MappedFolders>\r\n"
        L"    <MappedFolder>\r\n"
        L"      <HostFolder>" + hostFolder + L"</HostFolder>\r\n"
        L"      <SandboxFolder>C:\\CeitoInput</SandboxFolder>\r\n"
        L"      <ReadOnly>true</ReadOnly>\r\n"
        L"    </MappedFolder>\r\n"
        L"  </MappedFolders>\r\n"
        L"  <LogonCommand>\r\n"
        L"    <Command>" + XmlEscape(command) + L"</Command>\r\n"
        L"  </LogonCommand>\r\n"
        L"</Configuration>\r\n";
    if (!WriteUtf8File(configuration, xml)) {
        error = L"No se pudo crear la configuración temporal de Windows Sandbox.";
        return false;
    }

    wchar_t windowsPath[MAX_PATH]{};
    const UINT length = GetWindowsDirectoryW(windowsPath, MAX_PATH);
    const std::filesystem::path sandboxExe = std::filesystem::path(windowsPath) / L"System32" / L"WindowsSandbox.exe";
    const std::wstring parameters = L"\"" + configuration.wstring() + L"\"";
    const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", sandboxExe.c_str(),
                                                                 parameters.c_str(), nullptr, SW_SHOWNORMAL));
    if (result <= 32) {
        error = L"Windows Sandbox no pudo iniciar la instancia (código " + std::to_wstring(result) + L").";
        return false;
    }
    return true;
}
