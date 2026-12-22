#include "tools/design/config/Config.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size)
{
    const std::string input(reinterpret_cast<const char*>(data), size);
    try
    {
        (void)tools::design::config::createLocalFromString(input);
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
