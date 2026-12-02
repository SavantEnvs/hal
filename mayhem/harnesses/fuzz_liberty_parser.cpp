// Liberty gate-library parser: LibertyParser::parse (cells, pins, buses, Boolean functions).
#include "fuzz_common.h"
#include "liberty_parser/liberty_parser.h"

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    hal_fuzz::silence_logs();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    hal_fuzz::TempFile f(data, size, ".lib");
    hal::LibertyParser parser;
    auto res = parser.parse(f.path());
    (void)res;
    return 0;
}
