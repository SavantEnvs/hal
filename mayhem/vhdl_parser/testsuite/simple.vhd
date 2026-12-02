library IEEE;
use IEEE.STD_LOGIC_1164.ALL;

entity top is
  port (
    a : in STD_LOGIC;
    b : in STD_LOGIC;
    c : in STD_LOGIC;
    y : out STD_LOGIC
  );
end top;

architecture STRUCTURE of top is
  signal n1 : STD_LOGIC;
  signal n2 : STD_LOGIC;
begin
  u_and : AND2
    port map (
      I0 => a,
      I1 => b,
      O => n1
    );
  u_inv : INV
    port map (
      I => c,
      O => n2
    );
  u_or : OR2
    port map (
      I0 => n1,
      I1 => n2,
      O => y
    );
end STRUCTURE;
