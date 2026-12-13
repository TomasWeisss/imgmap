#include "MappedFile.h"
#include <Windows.h>

namespace imgmap {

namespace {

std::string FormatLastError()
{
    const auto code = GetLastError();
    return std::system_category().message(static_cast<int>(code));
}

}

std::expected<MappedFile, std::string> MappedFile::Open(const std::filesystem::path& path)
{
    HANDLE fileHandle = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (fileHandle == INVALID_HANDLE_VALUE)
        return std::unexpected("failed to open file, " + FormatLastError());

    LARGE_INTEGER fileSize;
    if (!GetFileSizeEx(fileHandle, &fileSize))
    {
        auto error = FormatLastError();
        CloseHandle(fileHandle);
        return std::unexpected("failed to get file size, " + error);
    }

    HANDLE mappingHandle = CreateFileMappingW(fileHandle, nullptr, PAGE_READONLY, 0, 0, nullptr);
    auto mappingError = FormatLastError();
    CloseHandle(fileHandle);
    if (!mappingHandle)
        return std::unexpected("Failed to create file mapping, " + mappingError);

    void* dataPtr = MapViewOfFile(mappingHandle, FILE_MAP_READ, 0, 0, 0);
    auto viewError = FormatLastError();
    CloseHandle(mappingHandle);
    if (!dataPtr)
        return std::unexpected("Failed to map file, " + viewError);

    return MappedFile(dataPtr, static_cast<size_t>(fileSize.QuadPart));
}

std::span<const std::byte> MappedFile::Data() const
{
    if (!_dataPtr)
        return {};

    return { static_cast<const std::byte*>(_dataPtr.get()), _size };
}

MappedFile::MappedFile(void* dataPtr, size_t size) : _dataPtr(dataPtr), _size(size) {}

void MappedFile::UnmapDeleter::operator()(const void* view) const noexcept
{
    UnmapViewOfFile(view);
}

}
