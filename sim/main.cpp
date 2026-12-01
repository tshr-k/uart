#include <filesystem>
#include <catch2/catch_session.hpp>

#include "verilated.h"
#include "tb_utils.hpp"


int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);
    saved_argc = argc;
    saved_argv = argv;

    // each test fixture writes its own coverage file, e.g. build/cov/test_uart_3.dat,
    // before its dut is destroyed
    const auto executable_path = std::filesystem::absolute(argv[0]);
    const auto coverage_dir = executable_path.parent_path() / "cov";
    std::filesystem::create_directories(coverage_dir);
    coverage_prefix = coverage_dir / executable_path.filename();

    return Catch::Session().run(argc, argv);
}
