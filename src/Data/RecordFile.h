#pragma once
#include "Formats.h"
#include "MappedFile.h"

namespace imgmap {

template<format::Record T>
class RecordFile
{
public:
    [[nodiscard]] static std::expected<RecordFile, std::string> Open(const std::filesystem::path& path);

    std::span<const T> Records() const;

    std::string_view StringAt(size_t offset) const;

private:
    RecordFile(MappedFile file, format::Header header);

    MappedFile _mappedFile;
    format::Header _header;
    std::span<const T> _records;
    std::span<const char> _strings;
};

template<format::Record T>
std::expected<RecordFile<T>, std::string> RecordFile<T>::Open(const std::filesystem::path& path)
{
    auto expectedFile = MappedFile::Open(path);
    if (!expectedFile.has_value())
        return std::unexpected(expectedFile.error());

    const auto& file = expectedFile.value();
    auto fileSize = file.Data().size();
    if (fileSize < sizeof(format::Header))
        return std::unexpected("file is too small");

    auto header = file.Get<format::Header>(0);
    if (header->Magic != T::Magic)
        return std::unexpected("file has incorrect magic number");
    if (header->Version != T::Version)
        return std::unexpected("record file has incorrect version");
    if (header->HeaderSize != sizeof(format::Header))
        return std::unexpected("record file has incorrect header size");
    if (header->RecordSize != sizeof(T))
        return std::unexpected("record file has incorrect record size");

    if (header->StringsSize > fileSize - sizeof(format::Header) ||
        header->RecordCount > (fileSize - sizeof(format::Header) - header->StringsSize) / sizeof(T) ||
        sizeof(format::Header) + header->RecordCount * header->RecordSize + header->StringsSize != fileSize)
        return std::unexpected("record file has unexpected size");

    if (header->StringsSize > 0)
    {
        if (file.Data()[header->HeaderSize + header->RecordCount * header->RecordSize] != std::byte{ 0 } ||
            file.Data()[header->HeaderSize + header->RecordCount * header->RecordSize + header->StringsSize - 1] != std::byte{ 0 })
            return std::unexpected("record file has invalid strings section");
    }

    return RecordFile(std::move(expectedFile.value()), *header);
}

template<format::Record T>
std::span<const T> RecordFile<T>::Records() const
{
    return _records;
}

template<format::Record T>
std::string_view RecordFile<T>::StringAt(size_t offset) const
{
    if (offset >= _header.StringsSize)
        return std::string_view{};

    auto subs = _strings.subspan(offset);
    auto length = std::ranges::find(subs, '\0') - subs.begin();

    return std::string_view(subs.data(), length);
}

template<format::Record T>
RecordFile<T>::RecordFile(MappedFile file, format::Header header) : _mappedFile(std::move(file)), _header(header)
{
    auto r = _mappedFile.Data().subspan(_header.HeaderSize, _header.RecordCount * _header.RecordSize);
    _records = std::span(std::start_lifetime_as_array<T>(r.data(), _header.RecordCount), _header.RecordCount);

    _strings = std::span(reinterpret_cast<const char*>(_mappedFile.Data().data() + _header.HeaderSize + _header.RecordCount * _header.RecordSize), _header.StringsSize);
}

}
