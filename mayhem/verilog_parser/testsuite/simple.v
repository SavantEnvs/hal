module top (
  a,
  b,
  c,
  y
);
  input a, b, c;
  output y;
  wire n1, n2;

  AND2 u_and (
    .I0(a),
    .I1(b),
    .O(n1)
  );
  INV u_inv (
    .I(c),
    .O(n2)
  );
  OR2 u_or (
    .I0(n1),
    .I1(n2),
    .O(y)
  );
endmodule
