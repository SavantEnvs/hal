// HGL (JSON) gate-library parser: HGLParser::parse.
#include "fuzz_common.h"

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    hal_fuzz::silence_logs();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    hal_fuzz::TempFile f(data, size, ".hgl");
    hal::HGLParser parser;
    auto res = parser.parse(f.path());
    (void)res;
    return 0;
}
