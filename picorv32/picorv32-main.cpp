#include <cstdint>

#include "elfio/elfio.hpp"
#include "picorv32-model.h"
#include <cassert>
#include <chrono>
#include <functional>
#include <iostream>
#include <map>

#define BOOTROM_BASE 0x10000

double sc_time_stamp() { return 0; }

static bool finished = false;

Picorv32Model::~Picorv32Model() {}

class ComparingPicorv32Model : public Picorv32Model {
public:
  std::vector<std::unique_ptr<Picorv32Model>> models;
  size_t cycle = 0;
  size_t num_mismatches = 0;

  virtual ~ComparingPicorv32Model() {
    std::cerr << "----------------------------------------\n";
    std::cerr << cycle << " cycles total\n";
    for (auto &model : models) {
      auto seconds = std::chrono::duration_cast<std::chrono::duration<double>>(
                         model->duration)
                         .count();
      std::cerr << model->name << ": " << (cycle / seconds) << " Hz\n";
      seconds = std::chrono::duration_cast<std::chrono::duration<double>>(
                    model->clock_time)
                    .count();
      std::cerr << model->name << ": time in clock eval " << seconds << " sec ("
                << (cycle / seconds) << " Hz)\n";
      seconds = std::chrono::duration_cast<std::chrono::duration<double>>(
                    model->passthrough_time)
                    .count();
      std::cerr << model->name << ": time in passthrough eval " << seconds
                << " sec (" << (cycle / seconds) << " Hz)\n";
    }
  }

  void vcd_start(const char *outputFile) override {
    for (auto &model : models) {
      std::string extendedFile{outputFile};
      auto pos = extendedFile.rfind('.');
      extendedFile.insert(pos, model->name);
      extendedFile.insert(pos, "-");
      model->vcd_start(extendedFile.data());
    }
  }

  void vcd_dump(size_t cycle) override {
    for (auto &model : models)
      model->vcd_dump(cycle);
  }

  void clock() {
    eval();
    for (unsigned i = 0; i < 2; ++i) {
      compare_ports();
      vcd_dump(cycle);
      ++cycle;
      set_clk(i == 1);
      eval(i == 1);
    }
  }

  void eval(bool advance_clock = false) override {
    for (auto &model : models) {
      auto t_before = std::chrono::high_resolution_clock::now();
      model->eval();
      auto t_after = std::chrono::high_resolution_clock::now();
      model->duration += t_after - t_before;
      if (advance_clock)
        model->clock_time += t_after - t_before;
      else
        model->passthrough_time += t_after - t_before;
    }
  }
  
  void set_clk(bool clk) override {
    for (auto &model : models)
      model->set_clk(clk);
  }

  void set_resetn(bool resetn) override {
    for (auto &model : models)
      model->set_resetn(resetn);
  }

  void get_trap(bool trap) override {
    for (auto &model : models)
      model->get_trap(trap);
  }

  void get_trace_valid(bool trace_valid) override {
    for (auto &model : models)
      model->get_trace_valid(trace_valid);
  }

  void get_trace_data(uint64_t trace_data) override {
    if (!models.empty())
      models[0]->get_trace_data(trace_data);
  }

  void get_mem_req_valid(bool mem_req_valid) override {
    for (auto &model : models)
      model->get_mem_req_valid(mem_req_valid);
  }

  void get_mem_req_we(bool mem_req_we) override {
    for (auto &model : models)
      model->get_mem_req_we(mem_req_we);
  }

  void get_mem_req_addr(uint32_t mem_req_addr) override {
    for (auto &model : models)
      model->get_mem_req_addr(mem_req_addr); 
  }

  void get_mem_req_wdata(uint32_t mem_req_wdata) override {
    for (auto &model : models)
      model->get_mem_req_wdata(mem_req_wdata);
  }

  void set_mem_resp_valid(bool mem_resp_valid) override {
    for (auto &model : models)
      model->set_mem_resp_valid(mem_resp_valid);
  }

  void set_mem_resp_rdata(uint32_t mem_resp_rdata) override {
    for (auto &model : models)
      model->set_mem_resp_rdata(mem_resp_rdata);
  }

  void set_tests_passed_out(bool tests_passed_out) override {
    if (!models.empty())
      models[0]->set_tests_passed_out(tests_passed_out);
  }

  // Getter interface methods for main loop
  bool get_mem_req_valid_val() const {
    bool val = false; 
    if (!models.empty())
      models[0]->get_mem_req_valid(val); 
    return val; 
  }
  bool get_mem_req_we_val() const { 
    bool val = false; 
    if (!models.empty())
      models[0]->get_mem_req_we(val);
    return val;  
  }
  uint32_t get_mem_req_addr_val() const { 
    uint32_t val = 0; 
    if (!models.empty())
      models[0]->get_mem_req_addr(val);
    return val;  
  }
  uint32_t get_mem_req_wdata_val() const { 
    uint32_t val = 0; 
    if (!models.empty())
      models[0]->get_mem_req_wdata(val);
    return val;  
  }

  void compare_ports() {
    if (models.size() < 2)
      return;
    auto portsA = models[0]->get_ports();
    for (unsigned modelIdx = 1; modelIdx < models.size(); ++modelIdx) {
      auto portsB = models[modelIdx]->get_ports();
      for (unsigned portIdx = 0; portIdx < portsA.size(); ++portIdx) {
        if (portsA[portIdx] == portsB[portIdx])
          continue;
        ++num_mismatches;
        std::cerr << "cycle " << cycle << ": mismatching " << std::hex
                  << PORT_NAMES[portIdx] << ": " << portsA[portIdx] << " ("
                  << models[0]->name << ") != " << portsB[portIdx] << " ("
                  << models[modelIdx]->name << ")\n"
                  << std::dec;
      }
    }
  }
};

int main(int argc, char **argv) {
  //===--------------------------------------------------------------------===//
  // Process CLI arguments
  //===--------------------------------------------------------------------===//

  bool optRunAll = true;
  bool optRunArcs = false;
  bool optRunVtor = false;
  bool optRunVtorCirct = false;
  char *optVcdOutputFile = nullptr;

  char **argOut = argv + 1;
  for (char **arg = argv + 1, **argEnd = argv + argc; arg != argEnd; ++arg) {
    if (strcmp(*arg, "--arcs") == 0) {
      optRunAll = false;
      optRunArcs = true;
      continue;
    }
    if (strcmp(*arg, "--vtor") == 0) {
      optRunAll = false;
      optRunVtor = true;
      continue;
    }
    if (strcmp(*arg, "--vtor-circt") == 0) {
      optRunAll = false;
      optRunVtorCirct = true;
      continue;
    }
    if (strcmp(*arg, "--trace") == 0) {
      ++arg;
      if (arg == argEnd) {
        std::cerr << "missing trace output file name after `--trace`\n";
        return 1;
      }
      optVcdOutputFile = *arg;
      continue;
    }
    *argOut++ = *arg;
  }

  argc = argOut - argv;

  if (argc != 2) {
    std::cerr << "usage: " << argv[0] << " [options] <binary>\n";
    std::cerr << "options:\n";
    std::cerr << "  --arcs         run arcilator simulation\n";
    std::cerr << "  --vtor         run verilator simulation\n";
    std::cerr << "  --vtor-circt   run verilator round-trip simulation\n";
    std::cerr << "  --trace <VCD>  write trace to <VCD> file\n";
    return 1;
  }

  //===--------------------------------------------------------------------===//
  // Read ELF into memory
  //===--------------------------------------------------------------------===//

  std::map<uint32_t, uint32_t> memory;
  {
    ELFIO::elfio elf;
    if (!elf.load(argv[1])) {
      std::cerr << "unable to open file " << argv[1] << std::endl;
      return 1;
    }
    std::cerr << std::hex;
    for (const auto &segment : elf.segments) {
      if (segment->get_type() != ELFIO::PT_LOAD ||
          segment->get_memory_size() == 0)
        continue;
      std::cerr << "loading segment at " << segment->get_physical_address()
                << " (virtual address " << segment->get_virtual_address()
                << ")\n";
      for (unsigned i = 0; i < segment->get_memory_size(); ++i) {
        uint32_t addr = segment->get_physical_address() + i;
        uint8_t data = 0;
        if (i < segment->get_file_size())
          data = segment->get_data()[i];
        constexpr unsigned bpw = sizeof(memory[0]);
        auto &slot = memory[addr / bpw * bpw];
        slot &= ~((uint32_t)0xFF << ((addr % bpw) * 8));
        slot |= (uint32_t)data << ((addr % bpw) * 8);
      }
    }
    std::cerr << "entry " << elf.get_entry() << "\n";
    std::cerr << std::dec;
    std::cerr << "loaded " << memory.size() * sizeof(memory[0])
              << " program bytes\n";
  }

  // Place bootrom.
  memory[BOOTROM_BASE + 0] = 0;
  memory[BOOTROM_BASE + 0] |= 0x80000537UL;       // lui a0, 0x80000
  memory[BOOTROM_BASE + 0] |= 0x00050067UL << 32; // jr a0  # 0x80000000

  // Allocate the simulation models.
  ComparingPicorv32Model model;
  if (optRunAll || optRunVtor)
    model.models.push_back(makeVerilatorModel());
  if (optRunAll || optRunVtorCirct)
    model.models.push_back(makeVerilatorCirctModel());
  if (optRunAll || optRunArcs)
    model.models.push_back(makeArcilatorModel());
  if (optVcdOutputFile)
    model.vcd_start(optVcdOutputFile);

  //===--------------------------------------------------------------------===//
  // Model initialization and reset
  //===--------------------------------------------------------------------===//

  for (unsigned i = 0; i < 1000; ++i) {
    model.set_resetn(i < 100);
    model.clock();
  }

  //===--------------------------------------------------------------------===//
  // Main Simulation Loop
  //===--------------------------------------------------------------------===//
  bool mem_resp_valid = false;
  uint32_t mem_resp_rdata = 0;
  size_t max_cycles = 10000000;

  for (unsigned i = 0; i < max_cycles; ++i) {
    model.set_mem_resp_valid(mem_resp_valid);
    model.set_mem_resp_rdata(mem_resp_rdata);

    model.clock();

    mem_resp_valid = false;
    if (model.get_mem_req_valid_val()) {
      uint32_t addr = model.get_mem_req_addr_val();
      bool write_en = model.get_mem_req_we_val();
      uint32_t wdata = model.get_mem_req_wdata_val();

      uint32_t aligned_addr = addr & ~3;

      if (write_en) {
        // Handle memory write
        memory[aligned_addr] = wdata;
      } else {
        // Handle memory read
        auto mem_item = memory.find(aligned_addr);
        if (mem_item != memory.end()) {
          mem_resp_rdata = mem_item->second;
        } else {
          mem_resp_rdata = 0;
        }
        mem_resp_valid = true;
      }
    }

    if (model.num_mismatches > 100) {
      std::cerr << "Too many mismatches encountered. Aborting simulation.\n";
      return 1;
    }
  }

  return 0;
}