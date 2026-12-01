// header-only Verilator testbench utils

#pragma once

#include <cstdint>
#include <format>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "verilated.h"
#include "verilated_cov.h"
#include "verilated_fst_c.h"


// Set by main(): each DutFixture writes its coverage to
// "<coverage_prefix>_<n>.dat", and passes the saved arguments to its context.
inline std::filesystem::path coverage_prefix;
inline int saved_argc = 0;
inline char** saved_argv = nullptr;


template<typename Dut>
class Clock;

template <typename Dut>
class Sim {
public:
    Sim(Dut* dut, VerilatedFstC* trace)
        : dut_{dut}
        , trace_{nullptr}
        , clk{*this}
        , event_number_{0}
    {
        if (dut == nullptr) {
            throw std::invalid_argument("dut cannot be nullptr");
        }
    }

    friend class Clock<Dut>;

    void eval() {
        // no clock edge occurs
        dut_->eval();
    }

    void set_trace(VerilatedFstC* trace) {
        trace_ = trace;
    }

    void dump() {
        if (trace_) {
            trace_->dump(event_number_++);
        }
    }

    void eval_dump() {
        eval();
        dump();
    }

    Clock<Dut> clk;
    
private:
    // Sim owns neither dut nor trace
    Dut* dut_;
    VerilatedFstC* trace_;
    uint64_t event_number_;  // not the same as physical time
};


template <typename Dut>
class Clock {
// the user needn't ever manually manipulate dut->clk
public:
    Clock(Sim<Dut>& sim) : sim_(sim) {}

    void posedge() {
        sim_.dut_->clk = 1;
        sim_.eval_dump();
    }
    
    void negedge() {
        sim_.dut_->clk = 0;
        sim_.eval_dump();
    }
    
    void cycle() {
        posedge();
        negedge();
    }

    void cycles(unsigned int n) {
        for (unsigned int i = 0; i < n; ++i) {
            cycle();
        }
    }

private:
    Sim<Dut>& sim_;
};


template<typename Dut>
struct DutFixture {
    // DutFixture owns context, dut and trace.
    // Each fixture gets its own context, so its coverage database only holds
    // pointers into this fixture's dut. ctx is declared before dut so that it
    // is constructed before, and destroyed after, the dut.
    std::unique_ptr<VerilatedContext> ctx;
    std::unique_ptr<Dut> dut;
    Sim<Dut> sim;

    DutFixture()
        : ctx{make_context()}
        , dut{std::make_unique<Dut>(ctx.get())}
        , sim{dut.get(), trace_.get()}
    {}

    // no copying allowed
    DutFixture(const DutFixture&) = delete;
    DutFixture& operator=(const DutFixture&) = delete;

    ~DutFixture() {
        if (trace_open_) {
            trace_->close();
        }
        write_coverage();
    }

    void open_trace(std::string_view wave_dir, std::string_view wave_name) {
        if (trace_open_) {
            throw std::logic_error("trace already open");
        }

        trace_ = std::make_unique<VerilatedFstC>();
        dut->trace(trace_.get(), 99);
        sim.set_trace(trace_.get());

        const auto trace_path =
            std::filesystem::path(wave_dir) / (std::string(wave_name) + ".fst");
        std::filesystem::create_directories(trace_path.parent_path());
        trace_->open(trace_path.c_str());
        
        if (!trace_->isOpen()) {
            throw std::runtime_error(
                std::format("failed to open waveform trace '{}'", trace_path.string())
            );
        }
        trace_open_ = true;
    }

    void dut_reset();

private:
    static std::unique_ptr<VerilatedContext> make_context() {
        auto ctx = std::make_unique<VerilatedContext>();
        ctx->traceEverOn(true);
        if (saved_argv != nullptr) {
            ctx->commandArgs(saved_argc, saved_argv);
        }
        return ctx;
    }

    void write_coverage() {
        // the dut's coverage counters live inside the dut, so this must run
        // while the dut is still alive (i.e. before members are destroyed)
        if (coverage_prefix.empty()) {
            return;
        }
        static int fixture_number = 0;
        const auto path = std::format(
            "{}_{}.dat", coverage_prefix.string(), fixture_number++
        );
        ctx->coveragep()->write(path.c_str());
    }

    std::unique_ptr<VerilatedFstC> trace_ = nullptr;
    bool trace_open_ = false;
};