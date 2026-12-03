#pragma once

#ifdef PS2_PLATFORM

#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace Ps2MemoryCardFileSystem
{
    std::recursive_mutex &getMcIoMutex();
    bool handles(const std::string& path);
    bool mkdirs(const std::string& path);
    bool writeFile(const std::string& path, const void* data, std::size_t length);
    bool appendFile(const std::string& path, const void* data, std::size_t length);
    // From erluza 574be913: stream extracted world files through the aligned bounce buffer.
    bool writeStreaming(const std::string& path,
                        const std::function<int(void* buffer, std::size_t maxLen)>& readChunk);
    bool readFile(const std::string& path, std::vector<unsigned char>& out);
    std::int64_t getFileSize(const std::string& path);
    bool readFileRange(const std::string& path, std::size_t offset, void* out, std::size_t length);
    bool exists(const std::string& path);
    bool removeFile(const std::string& path);
    bool listEntries(const std::string& path, std::vector<std::string>& out);
}

#endif // PS2_PLATFORM
