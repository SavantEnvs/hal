// Native .hal (JSON) netlist deserializer: netlist_serializer::deserialize_from_string.
#define HAL_FUZZ_EXAMPLE_LIBRARY
#include "fuzz_common.h"
#include "hal_core/netlist/netlist.h"
#include "hal_core/netlist/persistent/netlist_serializer.h"

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    hal_fuzz::silence_logs();
    hal_fuzz::example_gate_library();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string s(reinterpret_cast<const char*>(data), size);
    auto nl = hal::netlist_serializer::deserialize_from_string(s, hal_fuzz::example_gate_library());
    (void)nl;
    return 0;
}
