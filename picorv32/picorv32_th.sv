`timescale 1 ns / 1 ps

module picorv32_th #(
	parameter VERBOSE = 0
) (
	input 		  clk,
	input 		  resetn,
	output        trap,
	output 		  trace_valid,
	output [35:0] trace_data,

	//Memory Interface
	output        mem_req_valid,
	output        mem_req_we,
	output [31:0] mem_req_addr,
	output [31:0] mem_req_wdata,
	output [3:0]  mem_req_sel,
	input         mem_resp_valid,
	input  [31:0] mem_resp_rdata,

	output        tests_passed_out
);
	wire tests_passed;
	assign tests_passed_out = tests_passed;

	wire wb_rst;
	assign wb_rst = ~resetn;

	reg [31:0] irq = 0;
	wire mem_instr;


	reg [15:0] count_cycle = 0;
	always @(posedge clk) count_cycle <= !wb_rst ? count_cycle + 1 : 0;

	always @* begin
		irq = 0;
		irq[4] = &count_cycle[12:0];
		irq[5] = &count_cycle[15:0];
	end

	wire [31:0] wb_m2s_adr;
	wire [31:0] wb_m2s_dat;
	wire [3:0]  wb_m2s_sel;
	wire 		wb_m2s_we;
	wire 		wb_m2s_cyc;
	wire 		wb_m2s_stb;
	wire [31:0] wb_s2m_dat;
	wire 		wb_s2m_ack;

	// Wishbone to Request/Valid Bridge
	wb_to_simple_bridge #(
		.VERBOSE(VERBOSE)
	) mem_bridge (
		.wb_clk_i(clk),
		.wb_rst_i(wb_rst),
		.wb_adr_i(wb_m2s_adr),
		.wb_dat_i(wb_m2s_dat),
		.wb_stb_i(wb_m2s_stb),
		.wb_cyc_i(wb_m2s_cyc),
		.wb_dat_o(wb_s2m_dat),
		.wb_ack_o(wb_s2m_ack),
		.wb_sel_i(wb_m2s_sel),
		.wb_we_i (wb_m2s_we),

		// Simple Request/Valid signals exposed to C++
		.mem_req_valid (mem_req_valid),
		.mem_req_we    (mem_req_we),
		.mem_req_addr  (mem_req_addr),
		.mem_req_wdata (mem_req_wdata),
		.mem_req_sel   (mem_req_sel),
		.mem_resp_valid(mem_resp_valid),
		.mem_resp_rdata(mem_resp_rdata),

		.tests_passed(tests_passed)
	);

	picorv32_wb #(
`ifndef SYNTH_TEST
`ifdef SP_TEST
		.ENABLE_REGS_DUALPORT(0),
`endif
`ifdef COMPRESSED_ISA
		.COMPRESSED_ISA(1),
`endif
		.ENABLE_MUL(1),
		.ENABLE_DIV(1),
		.ENABLE_IRQ(1),
		.ENABLE_TRACE(1)
`endif
	) uut (
		.trap (trap),
		.irq  (irq),
		.trace_valid (trace_valid),
		.trace_data  (trace_data),
		.mem_instr   (mem_instr),

		.wb_clk_i(clk),
		.wb_rst_i(wb_rst),

		.wbm_adr_o (wb_m2s_adr),
		.wbm_dat_i (wb_s2m_dat),
		.wbm_stb_o (wb_m2s_stb),
		.wbm_ack_i (wb_s2m_ack),
		.wbm_cyc_o (wb_m2s_cyc),
		.wbm_dat_o (wb_m2s_dat),
		.wbm_we_o  (wb_m2s_we),
		.wbm_sel_o (wb_m2s_sel),
		
		.pcpi_insn (),
		.pcpi_rs1  (),
		.pcpi_rs2  (),
		.pcpi_wr   (),
		.pcpi_rd   (),
		.pcpi_wait (),
		.pcpi_ready(),
		.pcpi_valid(),
		.eoi       ()
	);

	/*integer cycle_counter;
	always @(posedge clk) begin
		cycle_counter <= !wb_rst ? cycle_counter + 1 : 0;
		if (!wb_rst && trap) begin
			$display("TRAP after %1d clock cycles", cycle_counter);
			if (tests_passed) begin
				$display("ALL TESTS PASSED.");
				$finish;
			end else begin
				$display("ERROR!");
				$stop;
			end
		end
	end*/
endmodule

// Wishbone to Simple Request/Valid Protocol Bridge
module wb_to_simple_bridge #(
	parameter VERBOSE = 0
) (
	input wb_clk_i,
	input wb_rst_i,

	input [31:0] wb_adr_i,
	input [31:0] wb_dat_i,
	input [3:0]  wb_sel_i,
	input 		 wb_we_i,
	input 		 wb_cyc_i,
	input 		 wb_stb_i,

	output reg 		  wb_ack_o,
	output reg [31:0] wb_dat_o,

	// Simple Request/Valid Interface
	output reg        mem_req_valid,
	output reg        mem_req_we,
	output reg [31:0] mem_req_addr,
	output reg [31:0] mem_req_wdata,
	output reg [3:0]  mem_req_sel,
	input             mem_resp_valid,
	input [31:0]      mem_resp_rdata,

	output reg        tests_passed
);

	wire valid = wb_cyc_i & wb_stb_i;
	reg pending_req;

	always @(posedge wb_clk_i) begin
		if (wb_rst_i) begin
			wb_ack_o      <= 1'b0;
			mem_req_valid <= 1'b0;
			pending_req   <= 1'b0;
			tests_passed  <= 1'b0;
		end else begin
			wb_ack_o      <= 1'b0;
			mem_req_valid <= 1'b0;

			if (valid && !wb_ack_o && !pending_req) begin
				mem_req_valid <= 1'b1;
				mem_req_we    <= wb_we_i;
				mem_req_addr  <= wb_adr_i;
				mem_req_wdata <= wb_dat_i;
				mem_req_sel   <= wb_sel_i;
				pending_req   <= 1'b1;
			end

			if (pending_req && mem_resp_valid) begin
				wb_ack_o    <= 1'b1;
				wb_dat_o    <= mem_resp_rdata;
				pending_req <= 1'b0;
			end
		end
	end
endmodule