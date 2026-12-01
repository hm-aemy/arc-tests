#include "picorv32-model.h"
#include "picorv32-vtor-circt.h"
#include <iostream>
#include <verilated_vcd_c.h>

namespace {
class VerilatorPicorv32Model : public Picorv32Model {
  Vpicorv32Circt model;
  std::unique_ptr<VerilatedVcdC> model_vcd;

public:
  VerilatorPicorv32Model() { name = "vtor-circt"; }
  ~VerilatorPicorv32Model() {
    if (model_vcd)
      model_vcd->close();
  }

  void vcd_start(const char *outputFile) override {
    Verilated::traceEverOn(true);
    model_vcd = std::make_unique<VerilatedVcdC>();
#ifdef TRACE
    model.trace(model_vcd.get(), 10000);
#endif
    model_vcd->open(outputFile);
  }

  void vcd_dump(size_t cycle) override {
    if (model_vcd)
      model_vcd->dump(static_cast<uint64_t>(cycle));
  }

  void eval(bool advance_clock) override { model.eval(); }

  Ports get_ports() override {
    return {
#define PORT(name) model.name,
#include "ports.def"
    };
  }

  void set_clk(bool clk) override { model.clk = clk; }

  void set_resetn(bool resetn) override { model.resetn = resetn; }

  void get_trap(bool trap) override {trap = model.trap; }

  void get_trace_valid(bool trace_valid) override {
    trace_valid = model.trace_valid;
  }

  void get_trace_data(uint64_t trace_data) override {
    trace_data = model.trace_data;
  }
    void get_mem_req_valid(bool mem_req_valid) override {
    mem_req_valid = model.mem_req_valid;
  } 
  void get_mem_req_we (bool mem_req_we) override{
    mem_req_we = model.mem_req_we;
  }
  void get_mem_req_addr(uint32_t mem_req_addr) override {
    mem_req_addr = model.mem_req_addr;
  }
  void get_mem_req_wdata(uint32_t mem_req_wdata) override {
    mem_req_wdata = model.mem_req_wdata;
  }
  void set_mem_resp_valid (bool mem_resp_valid) override {
    model.mem_resp_valid = mem_resp_valid;
  }
  void set_mem_resp_rdata (uint32_t mem_resp_rdata) override {
    model.mem_resp_rdata = mem_resp_rdata; 
  }

  void set_tests_passed_out(bool tests_passed_out) override {
    model.tests_passed_out = tests_passed_out;
  }
};
} // namespace

std::unique_ptr<Picorv32Model> makeVerilatorCirctModel() {
  return std::make_unique<VerilatorPicorv32Model>();
}
