#include "picorv32-model.h"
#include "build/picorv32-arc.h"
#include <fstream>
#include <optional>

namespace {
class ArcilatorPicorv32Model : public Picorv32Model {
  picorv32_th model;
  std::ofstream vcd_stream;
  std::unique_ptr<ValueChangeDump<picorv32_thLayout>> model_vcd;
  bool is_first_vcd_dump = true;

public:
  ArcilatorPicorv32Model()
#ifdef ARC_USE_COMPILED_RUNTIME_LIB
      : model(picorv32_th("debug"))
#endif
  {
    name = "arcs";
  }

  void vcd_start(const char *outputFile) override {
    vcd_stream.open(outputFile);
    model_vcd.reset(
        new ValueChangeDump<picorv32_thLayout>(vcd_stream, &model.storage[0]));
    model_vcd->writeHeader();
  }

  void vcd_dump(size_t cycle) override {
    if (model_vcd) {
      vcd_stream << "#" << cycle << "\n";
      model_vcd->writeValues(is_first_vcd_dump);
      is_first_vcd_dump = false;
    }
  }

  void eval(bool advance_clock) override { model.eval(); }

  Ports get_ports() override {
    return {
#define PORT(name) model.view.name,
#include "ports.def"
    };
  }

  void set_clk(bool clk) override { model.view.clk = clk; }

  void set_resetn(bool resetn) override { model.view.resetn = resetn; }

  void get_trap(bool trap) override {trap = model.view.trap; }

  void get_trace_valid(bool trace_valid) override {
    trace_valid = model.view.trace_valid;
  }

  void get_trace_data(uint64_t trace_data) override {
    trace_data = model.view.trace_data;
  }

    void get_mem_req_valid(bool mem_req_valid) override {
    mem_req_valid = model.view.mem_req_valid;
  } 
  void get_mem_req_we (bool mem_req_we) override{
    mem_req_we = model.view.mem_req_we;
  }
  void get_mem_req_addr(uint32_t mem_req_addr) override {
    mem_req_addr = model.view.mem_req_addr;
  }
  void get_mem_req_wdata(uint32_t mem_req_wdata) override {
    mem_req_wdata = model.view.mem_req_wdata;
  }
  void set_mem_resp_valid (bool mem_resp_valid) override {
    model.view.mem_resp_valid = mem_resp_valid;
  }
  void set_mem_resp_rdata (uint32_t mem_resp_rdata) override {
    model.view.mem_resp_rdata = mem_resp_rdata; 
  }

  void set_tests_passed_out(bool tests_passed_out) override {
    model.view.tests_passed_out = tests_passed_out;
  }
};
} // namespace

std::unique_ptr<Picorv32Model> makeArcilatorModel() {
  return std::make_unique<ArcilatorPicorv32Model>();
}