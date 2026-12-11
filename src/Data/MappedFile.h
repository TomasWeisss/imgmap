#pragma once

namespace imgmap {

class MappedFile
{
public:
    [[nodiscard]] static std::expected<MappedFile, std::string> Open(const std::filesystem::path& path);

    template<typename T>
    const T* Get(size_t offset) const noexcept;

    std::span<const std::byte> Data() const;

private:
    MappedFile(void* dataPtr, size_t size);

    struct UnmapDeleter
    {
        void operator()(const void* view) const noexcept;
    };

    std::unique_ptr<void, UnmapDeleter> _dataPtr;
    size_t _size;
};
