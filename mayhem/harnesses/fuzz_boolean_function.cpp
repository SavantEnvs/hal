// BooleanFunction expression language: from_string, then printing, local simplification, truth
// tables; plus BooleanFunction::to_string(vector<Value>, base) on fuzzer-chosen constants.
// Input layout: byte 0 selects the base, the next bytes up to the first NUL are a constant's
// values (2 bits each: 0/1/X/Z), the rest is the expression.
#include "fuzz_common.h"
#include "hal_core/netlist/boolean_function.h"

#include <vector>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    hal_fuzz::silence_logs();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 1)
    {
        return -1;
    }
    static const u8 bases[] = {2, 8, 10, 16};
    u8 base                 = bases[data[0] & 3];
    size_t i                     = 1;
    std::vector<hal::BooleanFunction::Value> values;
    static const hal::BooleanFunction::Value vals[] = {
        hal::BooleanFunction::Value::ZERO, hal::BooleanFunction::Value::ONE, hal::BooleanFunction::Value::X, hal::BooleanFunction::Value::Z};
    for (; i < size && data[i] != 0; i++)
    {
        for (int k = 0; k < 8; k += 2)
        {
            values.push_back(vals[(data[i] >> k) & 3]);
        }
    }
    if (!values.empty())
    {
        auto s = hal::BooleanFunction::to_string(values, base);
        (void)s;
    }
    if (i < size)
    {
        i++;    // skip the NUL separator
    }
    std::string expr(reinterpret_cast<const char*>(data) + i, size - i);
    auto res = hal::BooleanFunction::from_string(expr);
    if (res.is_error())
    {
        return 0;
    }
    hal::BooleanFunction bf = res.get();
    (void)bf.to_string();
    hal::BooleanFunction simp = bf.simplify_local();
    (void)simp.to_string();
    if (bf.get_variable_names().size() <= 8)
    {
        auto tt = bf.get_truth_table_as_string();
        (void)tt;
    }
    return 0;
}
