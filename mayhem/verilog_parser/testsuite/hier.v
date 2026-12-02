module sub (x, z);
  input [1:0] x;
  output z;
  XOR u_x (.I0(x[0]), .I1(x[1]), .O(z));
endmodule

module top (d, clk, q);
  input [1:0] d;
  input clk;
  output q;
  wire t;
  sub s0 (.x(d), .z(t));
  FF r0 (.D(t), .CLK(clk), .Q(q));
  GND g0 (.O());
  VCC v0 (.O());
endmodule
