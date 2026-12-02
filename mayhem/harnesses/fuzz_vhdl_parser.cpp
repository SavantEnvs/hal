// VHDL netlist parser: VHDLParser::parse + instantiate against the example gate library.
#define HAL_FUZZ_EXAMPLE_LIBRARY
#include "fuzz_common.h"
#include "vhdl_parser/vhdl_parser.h"

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    hal_fuzz::silence_logs();
    hal_fuzz::example_gate_library();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    hal_fuzz::TempFile f(data, size, ".vhd");
    hal::VHDLParser parser;
    if (parser.parse(f.path()).is_ok())
    {
        auto nl = parser.instantiate(hal_fuzz::example_gate_library());
        (void)nl;
    }
    return 0;
}
