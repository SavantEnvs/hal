// Known-answer functional checks for hal's parsers (run by mayhem/test.sh).
// Usage: selftest <example_library.hgl> <netlist.v> <netlist.vhd> <lib.lib> <netlist.hal>
// Prints one "PASS name"/"FAIL name ..." line per check.
#include "hal_core/netlist/boolean_function.h"
#include "hal_core/netlist/gate.h"
#include "hal_core/netlist/gate_library/gate_library.h"
#include "hal_core/netlist/net.h"
#include "hal_core/netlist/netlist.h"
#include "hal_core/netlist/persistent/netlist_serializer.h"
#include "hal_core/utilities/log.h"
#include "hgl_parser/hgl_parser.h"
#include "liberty_parser/liberty_parser.h"
#include "verilog_parser/verilog_parser.h"
#include "vhdl_parser/vhdl_parser.h"

#include <fstream>
#include <iostream>
#include <sstream>

using namespace hal;

static int failed = 0;
static void check(const std::string& name, const std::string& got, const std::string& want)
{
    if (got == want)
    {
        std::cout << "PASS " << name << std::endl;
    }
    else
    {
        std::cout << "FAIL " << name << " got=[" << got << "] want=[" << want << "]" << std::endl;
        failed++;
    }
}

template<typename T>
static std::string res_str(const Result<T>& r)
{
    return r.is_ok() ? std::string("ok") : std::string("error");
}

int main(int argc, char** argv)
{
    if (argc != 6)
    {
        std::cerr << "usage: selftest <hgl> <v> <vhd> <lib> <hal>" << std::endl;
        return 2;
    }
    LogManager::get_instance()->deactivate_all_channels();

    // Boolean functions
    {
        auto r = BooleanFunction::from_string("(A & B) | !C");
        check("bf_parse", res_str(r), "ok");
        if (r.is_ok())
        {
            auto bf = r.get();
            check("bf_to_string", bf.to_string(), "((A & B) | (! C))");
            auto tt = bf.compute_truth_table({"A", "B", "C"});
            std::string s;
            if (tt.is_ok())
                for (auto v : tt.get().at(0))
                    s += BooleanFunction::to_string(v);
            check("bf_truth_table", s, "11110001");
            check("bf_simplify_local", bf.simplify_local().to_string(), "((A & B) | (! C))");
        }
        check("bf_parse_error", res_str(BooleanFunction::from_string("A & & (")), "error");
        auto c = BooleanFunction::to_string({BooleanFunction::Value::ONE, BooleanFunction::Value::ZERO, BooleanFunction::Value::ONE, BooleanFunction::Value::ONE}, 16);
        check("bf_const_hex", c.is_ok() ? c.get() : "error", "B");
        auto c2 = BooleanFunction::to_string({BooleanFunction::Value::ONE, BooleanFunction::Value::ZERO, BooleanFunction::Value::ONE}, 2);
        check("bf_const_bin", c2.is_ok() ? c2.get() : "error", "101");
    }

    // HGL gate library
    std::unique_ptr<GateLibrary> gl;
    {
        HGLParser p;
        auto r = p.parse(argv[1]);
        check("hgl_parse", res_str(r), "ok");
        if (r.is_error())
        {
            std::cout << "CHECKS failed=" << failed + 1 << std::endl;
            return 1;
        }
        gl = r.get();
        check("hgl_name", gl->get_name(), "EXAMPLE_GATE_LIBRARY");
        auto* and2 = gl->get_gate_type_by_name("AND2");
        check("hgl_and2", and2 ? and2->get_boolean_function("O").to_string() : "missing", "(I0 & I1)");
    }

    // Verilog netlist
    {
        VerilogParser p;
        auto r = p.parse_and_instantiate(argv[2], gl.get());
        check("verilog_parse", res_str(r), "ok");
        if (r.is_ok())
        {
            auto nl = r.get();
            check("verilog_gates", std::to_string(nl->get_gates().size()), "3");
            check("verilog_top_inputs", std::to_string(nl->get_global_input_nets().size()), "3");
            auto gs = nl->get_gates([](const Gate* g) { return g->get_name() == "u_and"; });
            check("verilog_and_type", gs.size() == 1 ? gs[0]->get_type()->get_name() : "missing", "AND2");
        }
    }

    // VHDL netlist
    {
        VHDLParser p;
        auto r = p.parse_and_instantiate(argv[3], gl.get());
        check("vhdl_parse", res_str(r), "ok");
        if (r.is_ok())
        {
            auto nl = r.get();
            check("vhdl_gates", std::to_string(nl->get_gates().size()), "3");
            check("vhdl_top_outputs", std::to_string(nl->get_global_output_nets().size()), "1");
        }
    }

    // Liberty gate library
    {
        LibertyParser p;
        auto r = p.parse(argv[4]);
        check("liberty_parse", res_str(r), "ok");
        if (r.is_ok())
        {
            auto lib = r.get();
            std::stringstream ss;
            ss << lib->get_gate_types().size();
            check("liberty_gate_types", ss.str(), "1");
        }
    }

    // .hal netlist
    {
        std::ifstream in(argv[5]);
        std::stringstream ss;
        ss << in.rdbuf();
        auto nl = netlist_serializer::deserialize_from_string(ss.str(), gl.get());
        check("hal_deserialize", nl ? "ok" : "error", "ok");
        if (nl)
        {
            check("hal_design", nl->get_design_name(), "FSM");
            check("hal_gates", std::to_string(nl->get_gates().size()), "21");
        }
    }

    std::cout << "CHECKS failed=" << failed << std::endl;
    return failed == 0 ? 0 : 1;
}
